#include <iostream>
#include <Windows.h>
#include <functional>
#include <vector>
#include <atomic>

#include "threading.h"
#include "../../misc/xor/xor.h"
#include "../../misc/memory/pattern.h"
#include "../../misc/memory/memory.h"
#include "../../invoker/invoker.h"

// --- ResourceManager Pattern ---
// UPDATE THIS if FiveM changes citizen-resources-gta.dll layout
#define RESOURCE_MANAGER_PATTERN "48 8B 0D ? ? ? ? 48 85 C9 74 06 48 8B 01 FF"
#define RESOURCE_MANAGER_MODULE  "citizen-resources-gta.dll"

// --- Module Export Resolution ---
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

// --- CfxThread via rage-scripting-five.dll exports ---
struct scrThreadContext_cfx
{
    unsigned int ThreadId;
    unsigned int ThreadHash;
};

using GtaThreadPtr = void*;
using CfxCtor_t = void(*)(void*);
using AttachScript_t = void(*)(void*);
using DetachScript_t = void(*)(void*);
using GetContext_t = scrThreadContext_cfx*(*)(GtaThreadPtr);
using SetScriptName_t = void(*)(GtaThreadPtr, const char*);
using GetActiveThread_t = GtaThreadPtr(*)();
using SetActiveThread_t = void(*)(GtaThreadPtr);

static CfxCtor_t g_CfxCtor = nullptr;
static AttachScript_t g_AttachScript = nullptr;
static DetachScript_t g_DetachScript = nullptr;
static GetContext_t g_GetContext = nullptr;
static SetScriptName_t g_SetScriptName = nullptr;
static GetActiveThread_t g_GetActiveThread = nullptr;
static SetActiveThread_t g_SetActiveThread = nullptr;

static bool ResolveCfxExports()
{
    const char* dll = _("rage-scripting-five.dll");

    g_CfxCtor = (CfxCtor_t)ResolveExport(dll, _("??0CfxThread@@QEAA@XZ"));
    g_AttachScript = (AttachScript_t)ResolveExport(dll, _("?AttachScriptHandler@CfxThread@@QEAAXXZ"));
    g_DetachScript = (DetachScript_t)ResolveExport(dll, _("?DetachScriptHandler@CfxThread@@QEAAXXZ"));
    g_GetContext = (GetContext_t)ResolveExport(dll, _("?GetContext@scrThread@rage@@QEAAPEAUscrThreadContext@2@XZ"));
    g_SetScriptName = (SetScriptName_t)ResolveExport(dll, _("?SetScriptName@GtaThread@@QEAAXPEBD@Z"));
    g_GetActiveThread = (GetActiveThread_t)ResolveExport(dll, _("?GetActiveThread@scrEngine@rage@@SAPEAVscrThread@2@XZ"));
    g_SetActiveThread = (SetActiveThread_t)ResolveExport(dll, _("?SetActiveThread@scrEngine@rage@@SAXPEAVscrThread@2@@Z"));

    return g_CfxCtor && g_AttachScript && g_GetContext && g_GetActiveThread && g_SetActiveThread;
}

// --- CfxThread wrapper ---
// Minimum size to hold CfxThread + vtable + game data (conservative)
static constexpr size_t CFX_THREAD_SIZE = 0x400;

struct FxnThread
{
    uint8_t data[CFX_THREAD_SIZE];
    GtaThreadPtr gtaThread;
    bool initialized;

    FxnThread() : initialized(false), gtaThread(nullptr)
    {
        memset(data, 0, sizeof(data));
    }

    bool Create()
    {
        if (!g_CfxCtor) return false;

        g_CfxCtor(this);
        gtaThread = (GtaThreadPtr)this; // this == &data[0], which is now a valid CfxThread*

        if (g_GetContext)
        {
            auto ctx = g_GetContext(gtaThread);
            if (ctx)
            {
                ctx->ThreadId = HashString("OVThread");
                ctx->ThreadHash = HashString("OVThread");
            }
        }

        if (g_SetScriptName)
            g_SetScriptName(gtaThread, _("OVThread"));

        if (g_AttachScript)
            g_AttachScript(this);

        initialized = true;
        return true;
    }

    void Destroy()
    {
        if (initialized && g_DetachScript)
            g_DetachScript(this);
        initialized = false;
    }

    static constexpr unsigned int HashString(const char* str)
    {
        uint32_t hash = 0;
        while (*str)
        {
            char c = *str++;
            if (c >= 'A' && c <= 'Z') c = c - 'A' + 'a';
            hash += c;
            hash += (hash << 10);
            hash ^= (hash >> 6);
        }
        hash += (hash << 3);
        hash ^= (hash >> 11);
        hash += (hash << 15);
        return hash;
    }
};

// --- NativeScope (RAII thread context switch) ---
struct NativeScope
{
    GtaThreadPtr m_previous;

    NativeScope(FxnThread* thread)
    {
        m_previous = g_GetActiveThread ? g_GetActiveThread() : nullptr;
        if (g_SetActiveThread && thread->gtaThread)
            g_SetActiveThread(thread->gtaThread);
    }

    ~NativeScope()
    {
        if (g_SetActiveThread && m_previous)
            g_SetActiveThread(m_previous);
    }
};

// --- Global State ---
static FxnThread* g_fxnThread = nullptr;
static SpinLock g_taskLock;
static std::vector<std::function<void()>> g_tasks;
static std::function<void()> g_tickCallback;
static size_t g_eventCookie = (size_t)-1;
static std::atomic<bool> g_ready{false};
static bool g_threadCreated = false;

// --- OnTick Event ---
static fx::fwEvent<>* GetOnTickEvent()
{
    uintptr_t moduleBase = (uintptr_t)memory::get_module_a(_(RESOURCE_MANAGER_MODULE));
    if (!moduleBase) return nullptr;

    // Scan citizen-resources-gta.dll specifically (not main module)
    uintptr_t matchAddr = memory::pattern_scan(moduleBase, _(RESOURCE_MANAGER_PATTERN));
    if (!matchAddr) return nullptr;

    // Pattern starts at "48 8B 0D ? ? ? ?", the RIP-relative offset is at +3
    char* match = (char*)(matchAddr + 3);

    // Resolve RIP-relative address
    int32_t offset = *(int32_t*)match;
    void** resourceManagerPtr = (void**)(match + 4 + offset);
    void* resourceManager = *resourceManagerPtr;
    if (!resourceManager) return nullptr;

    // OnTick event is at offset +0x20 from ResourceManager
    // UPDATE THIS if FiveM changes ResourceManager layout
    return reinterpret_cast<fx::fwEvent<>*>(
        reinterpret_cast<uintptr_t>(resourceManager) + 0x20
    );
}

static void SafeCallTask(const std::function<void()>& task)
{
    __try { task(); }
    __except (EXCEPTION_EXECUTE_HANDLER) {}
}

static void SafeCallTickCallback()
{
    __try { if (g_tickCallback) g_tickCallback(); }
    __except (EXCEPTION_EXECUTE_HANDLER) {}
}

static void OnGameTick()
{
    // Create CfxThread on first tick
    if (!g_threadCreated && g_fxnThread)
    {
        g_fxnThread->Create();
        g_threadCreated = true;

        // Init native (SET_PLAYERS_LAST_VEHICLE pattern used by FiveM scripts)
        NativeHandler initHandler = invoker::get_native_handler(0xDB2434E51017FFCC);
        if (initHandler)
        {
            NativeContext initCtx;
            initCtx.Push<int>(32);
            initCtx.Push<bool>(false);
            initCtx.Push<int>(-1);
            initHandler((scrNativeCallContext*)&initCtx);
        }
    }

    // Execute queued tasks under NativeScope
    std::vector<std::function<void()>> tasksCopy;
    {
        g_taskLock.lock();
        tasksCopy.swap(g_tasks);
        g_taskLock.unlock();
    }

    if (g_fxnThread && g_fxnThread->initialized)
    {
        NativeScope scope(g_fxnThread);

        for (const auto& task : tasksCopy)
            SafeCallTask(task);

        SafeCallTickCallback();
    }
}

// --- Public API ---

bool threading::init()
{
    if (!ResolveCfxExports())
        return false;

    g_fxnThread = new FxnThread();

    auto* tickEvent = GetOnTickEvent();
    if (!tickEvent)
        return false;

    g_eventCookie = tickEvent->Connect([]() -> bool {
        OnGameTick();
        return true;
    });

    g_ready.store(true);
    return true;
}

void threading::shutdown()
{
    g_ready.store(false);

    if (g_eventCookie != (size_t)-1)
    {
        auto* tickEvent = GetOnTickEvent();
        if (tickEvent)
            tickEvent->Disconnect(g_eventCookie);
        g_eventCookie = (size_t)-1;
    }

    if (g_fxnThread)
    {
        g_fxnThread->Destroy();
        delete g_fxnThread;
        g_fxnThread = nullptr;
    }
    g_threadCreated = false;
}

void threading::queue_task(std::function<void()> task)
{
    g_taskLock.lock();
    g_tasks.push_back(std::move(task));
    g_taskLock.unlock();
}

void threading::set_tick_callback(std::function<void()> callback)
{
    g_tickCallback = std::move(callback);
}

bool threading::is_ready()
{
    return g_ready.load() && g_threadCreated;
}
