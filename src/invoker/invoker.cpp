#include "invoker.h"
#include "rage_types.h"

#include <iostream>
#include <Windows.h>
#include <unordered_map>
#include <vector>
#include <array>
#include <atomic>

#include "../misc/memory/pattern.h"
#include "../misc/xor/xor.h"
#include "../misc/memory/memory.h"
#include "../misc/syscaller/syscaller.hpp"
#include "../misc/lazy_importer/lazy_importer.h"
#include "../core/threading/threading.h"

#ifndef _NTDEF_
typedef LONG NTSTATUS;
#endif

static syscaller g_syscaller;

// --- Insert-Hook Pattern ---
// UPDATE THIS if FiveM changes scrCommandHash::Insert
#define HOOK_INSERT_PATTERN "89 05 ? ? ? ? 89 42 ? 8D 42 ? 33 05 ? ? ? ? 89 42 ? 48 89 13 8B 05 ? ? ? ? 4C 8D 42 ?"
#define HOOK_INSERT_OFFSET -0xA0

// --- Native Handler Storage ---
static std::unordered_map<uint64_t, NativeHandler> g_nativeHandlers;
static std::unordered_map<uint64_t, std::vector<NativeHandler>> g_nativeHooks;
static std::atomic<bool> g_insertHookInstalled{false};
bool hooking_enabled = false;

// --- Inline Hook ---
struct InlineHookInfo
{
    uintptr_t target;
    std::vector<uint8_t> originalBytes;
};
static InlineHookInfo g_insertHook{};

static bool InstallInlineHook(uintptr_t target, uintptr_t detour)
{
    constexpr size_t HOOK_SIZE = 12; // mov rax, addr(10) + jmp rax(2)
    constexpr auto HOOK_TEMPLATE = std::array<uint8_t, HOOK_SIZE>{
        0x48, 0xB8,
        0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
        0xFF, 0xE0
    };

    // NtProtectVirtualMemory(ProcessHandle, BaseAddress, RegionSize, NewProtect, OldProtect)
    PVOID baseAddr = reinterpret_cast<PVOID>(target);
    SIZE_T regionSize = HOOK_SIZE;
    ULONG oldProtect = 0;

    NTSTATUS status = g_syscaller.call<NTSTATUS>(
        _("NtProtectVirtualMemory"),
        GetCurrentProcess(),
        &baseAddr,
        &regionSize,
        (ULONG)PAGE_EXECUTE_READWRITE,
        &oldProtect
    );

    if (status != 0)
        return false;

    g_insertHook.target = target;
    g_insertHook.originalBytes.resize(HOOK_SIZE);
    memcpy(g_insertHook.originalBytes.data(), reinterpret_cast<void*>(target), HOOK_SIZE);

    auto hookBytes = HOOK_TEMPLATE;
    *reinterpret_cast<uintptr_t*>(&hookBytes[2]) = detour;
    memcpy(reinterpret_cast<void*>(target), hookBytes.data(), HOOK_SIZE);

    // Restore original protection
    baseAddr = reinterpret_cast<PVOID>(target);
    regionSize = HOOK_SIZE;
    ULONG dummy = 0;
    g_syscaller.call<NTSTATUS>(
        _("NtProtectVirtualMemory"),
        GetCurrentProcess(),
        &baseAddr,
        &regionSize,
        oldProtect,
        &dummy
    );

    return true;
}

// --- Native Stub Creation ---
// Each stub: mov rax, <DispatchNative>; mov rdx, <hash>; jmp rax
static void DispatchNative(scrNativeCallContext* context, uint64_t nativeHash);

static void* CreateNativeStub(uint64_t nativeHash)
{
    constexpr size_t STUB_SIZE = 22; // mov rax(10) + mov rdx(10) + jmp rax(2)
    constexpr auto STUB_TEMPLATE = std::array<uint8_t, STUB_SIZE>{
        0x48, 0xB8,
        0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, // mov rax, <dispatcher>
        0x48, 0xBA,
        0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, // mov rdx, <hash>
        0xFF, 0xE0                                        // jmp rax
    };

    // NtAllocateVirtualMemory(ProcessHandle, BaseAddress, ZeroBits, RegionSize, AllocationType, Protect)
    PVOID stub = nullptr;
    SIZE_T allocSize = STUB_SIZE;
    NTSTATUS allocStatus = g_syscaller.call<NTSTATUS>(
        _("NtAllocateVirtualMemory"),
        GetCurrentProcess(),
        &stub,
        (ULONG_PTR)0,
        &allocSize,
        (ULONG)(MEM_COMMIT | MEM_RESERVE),
        (ULONG)PAGE_EXECUTE_READWRITE
    );
    if (allocStatus != 0 || !stub)
        return nullptr;

    auto stubBytes = STUB_TEMPLATE;
    auto dispatchAddr = reinterpret_cast<uintptr_t>(&DispatchNative);
    memcpy(&stubBytes[2], &dispatchAddr, sizeof(uintptr_t));
    memcpy(&stubBytes[12], &nativeHash, sizeof(uint64_t));

    memcpy(stub, stubBytes.data(), STUB_SIZE);
    return stub;
}

// --- Hooked Insert ---
// Intercepts every native registration, stores original handler, inserts stub
static void HookedInsert(rage::scrCommandHash<NativeHandler>* table, uint64_t hashcode, NativeHandler cmd)
{
    auto stub = CreateNativeStub(hashcode);

    if (!stub)
    {
        table->Insert(hashcode, cmd);
    }
    else
    {
        table->Insert(hashcode, reinterpret_cast<NativeHandler>(stub));
        g_nativeHandlers[hashcode] = cmd;
    }
}

// --- Spoof Call ---
__int64 codecave;
#include "spoofer/spoofer.h"

// --- DispatchNative ---
// Called by stubs when game invokes a native
static void DispatchNative(scrNativeCallContext* context, uint64_t nativeHash)
{
    auto it = g_nativeHandlers.find(nativeHash);
    if (it == g_nativeHandlers.end())
        return;

    NativeHandler fn = it->second;

    if (codecave)
        spoof_call((void*)codecave, fn, context);
    else
        fn(context);

    context->SetVectorResults();
}

// --- Broken Natives ---
struct NativeBroken
{
    NativeHandler handler;
    uint64_t hash;
};
static std::vector<NativeBroken> breaked_natives;

static void broken_function(scrNativeCallContext* cxt)
{
    cxt->SetResult<int>(0, 0);
    cxt->SetResult<int>(1, 0);
    cxt->SetResult<int>(2, 0);
    cxt->SetResult<int>(3, 0);
    cxt->SetResult<int>(4, 0);
    cxt->SetResult<int>(5, 0);
}

// --- Module Export Resolution (avoids GetProcAddress) ---
static void* ResolveExport(const char* moduleName, const char* exportName)
{
    HMODULE hMod = (HMODULE)memory::get_module_a(moduleName);
    if (!hMod) return nullptr;

    auto dos = (PIMAGE_DOS_HEADER)hMod;
    auto nt = (PIMAGE_NT_HEADERS)((uint8_t*)hMod + dos->e_lfanew);
    auto& exportDir = nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_EXPORT];
    if (!exportDir.VirtualAddress) return nullptr;

    auto exports = (PIMAGE_EXPORT_DIRECTORY)((uint8_t*)hMod + exportDir.VirtualAddress);
    auto names = (DWORD*)((uint8_t*)hMod + exports->AddressOfNames);
    auto ordinals = (WORD*)((uint8_t*)hMod + exports->AddressOfNameOrdinals);
    auto functions = (DWORD*)((uint8_t*)hMod + exports->AddressOfFunctions);

    for (DWORD i = 0; i < exports->NumberOfNames; i++)
    {
        const char* name = (const char*)((uint8_t*)hMod + names[i]);
        if (strcmp(name, exportName) == 0)
            return (void*)((uint8_t*)hMod + functions[ordinals[i]]);
    }
    return nullptr;
}

// --- Public API ---

void invoker::install_insert_hook()
{
    auto game = (__int64)memory::get_process_base();
    if (!game) return;

    codecave = memory::pattern_scan(game, _("FF 23"));

    // Scan for scrCommandHash::Insert in main module
    char* match = Utility::pattern(_(HOOK_INSERT_PATTERN)).count(1).get(0).get<char>(0);
    if (!match) return;

    auto insertAddr = reinterpret_cast<uintptr_t>(match + HOOK_INSERT_OFFSET);
    InstallInlineHook(insertAddr, reinterpret_cast<uintptr_t>(&HookedInsert));
    g_insertHookInstalled.store(true);
}

bool invoker::init()
{
    if (!g_insertHookInstalled.load())
        install_insert_hook();

    return g_insertHookInstalled.load();
}

NativeHandler invoker::get_native_handler(uint64_t hash)
{
    auto it = g_nativeHandlers.find(hash);
    if (it != g_nativeHandlers.end())
        return it->second;
    return nullptr;
}

NativeHandler invoker::break_native(uint64_t hash)
{
    if (!hooking_enabled) return nullptr;

    auto it = g_nativeHandlers.find(hash);
    if (it == g_nativeHandlers.end()) return nullptr;

    for (auto& broken : breaked_natives)
        if (broken.hash == hash) return nullptr;

    breaked_natives.push_back({ it->second, hash });
    g_nativeHandlers[hash] = broken_function;
    return it->second;
}

NativeHandler invoker::fix_native(uint64_t hash)
{
    if (!hooking_enabled) return nullptr;

    for (size_t i = 0; i < breaked_natives.size(); i++)
    {
        if (breaked_natives[i].hash == hash)
        {
            g_nativeHandlers[hash] = breaked_natives[i].handler;
            breaked_natives.erase(breaked_natives.begin() + i);
            return nullptr;
        }
    }
    return nullptr;
}

NativeHandler invoker::hook_native(uint64_t hash, NativeHandler cb)
{
    if (!hooking_enabled) return nullptr;

    auto it = g_nativeHandlers.find(hash);
    if (it == g_nativeHandlers.end()) return nullptr;

    NativeHandler original = it->second;
    g_nativeHandlers[hash] = cb;
    return original;
}

void invoker::set_hook_enabled(bool value)
{
    hooking_enabled = value;
}

bool invoker::get_hook_enabled()
{
    return hooking_enabled;
}

__int64 invoker::get_shellcode()
{
    return codecave;
}

void invoker::schedule_on_game_thread(std::function<void()> task)
{
    threading::queue_task(std::move(task));
}

bool invoker::is_game_thread_ready()
{
    return threading::is_ready();
}

// --- invoke_native ---
#include "../menu/drawing/drawing.h"
#include "../core/resources/resources/resources.h"
#include "../core/executor/executor.h"
#include "../core/resources/eventlogger/eventlogger.h"

struct text_buffer
{
    std::string text;
    float x, y;
    int r, g, b, a;
    bool centered;
    bool outline;
    float scale;
};
static text_buffer text_buff;

void DECLSPEC_NOINLINE invoker::invoke_native(scrNativeCallContext* cxt, __int64 hash)
{
    NativeHandler fn = get_native_handler(hash);

    if (!cxt || !fn)
    {
        cxt->SetResult(0, 0);
        return;
    }

    bool should_invoke = true;

    if (drawing::get_streamproof())
    {
        if (hash == 0xAAE7CE1D63167423)
        {
            should_invoke = false;
            drawing::draw_cursor(1);
            cxt->SetResult<bool>(0, true);
        }
        if (hash == 0x3A618A217E5154F0)
        {
            should_invoke = false;
            drawing::draw_rect(cxt->GetArgument<float>(0), cxt->GetArgument<float>(1), cxt->GetArgument<float>(2), cxt->GetArgument<float>(3), cxt->GetArgument<int>(4), cxt->GetArgument<int>(5), cxt->GetArgument<int>(6), cxt->GetArgument<int>(7), false, 0, 0, false, 15);
            cxt->SetResult<bool>(0, true);
        }
        if (hash == 0x6C188BE134E074AA)
        {
            should_invoke = false;
            text_buff.text = cxt->GetArgument<char*>(0);
            cxt->SetResult<bool>(0, true);
        }
        if (hash == 0x07C837F9A01C34C9)
        {
            should_invoke = false;
            text_buff.scale = cxt->GetArgument<float>(0);
            cxt->SetResult<bool>(0, true);
        }
        if (hash == 0xCD015E5BB0D96A57)
        {
            should_invoke = false;
            drawing::draw_text(text_buff.text, cxt->GetArgument<float>(0), cxt->GetArgument<float>(1), text_buff.scale, text_buff.r, text_buff.g, text_buff.b, text_buff.a, text_buff.centered, text_buff.outline, false, false, 0);
            text_buff.outline = false;
            text_buff.centered = false;
            text_buff.r = 255; text_buff.g = 255; text_buff.b = 255; text_buff.a = 255;
            cxt->SetResult<bool>(0, true);
        }
        if (hash == 0xBE6B23FFA53FB442)
        {
            should_invoke = false;
            text_buff.r = cxt->GetArgument<int>(0);
            text_buff.g = cxt->GetArgument<int>(1);
            text_buff.b = cxt->GetArgument<int>(2);
            text_buff.a = cxt->GetArgument<int>(3);
            cxt->SetResult<bool>(0, true);
        }
        if (hash == 0x2513DFB0FB8400FE)
        {
            should_invoke = false;
            text_buff.outline = true;
        }
        if (hash == 0xC02F4DBFB51D988B)
        {
            should_invoke = false;
            text_buff.centered = cxt->GetArgument<bool>(0);
            cxt->SetResult<bool>(0, true);
        }
    }

    if (codecave && should_invoke)
    {
        auto hooks = executor::get_native_hooks();
        for (auto hook : hooks)
            if (hook.hash == hash)
                fn = (NativeHandler)hook.original;

        if (hash == 0x91310870 || hash == 0x7FDD1128)
            if (event_logger::is_hooked())
            {
                std::pair<__int64, __int64> original = event_logger::get_original();
                if (hash == 0x7FDD1128) fn = (NativeHandler)original.first;
                if (hash == 0x91310870) fn = (NativeHandler)original.second;
            }

        spoof_call((void*)codecave, fn, cxt);
    }

    cxt->SetVectorResults();
}
