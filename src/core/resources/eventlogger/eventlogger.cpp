#include "eventlogger.h"

#include "../../../invoker/invoker.h"
#include "../../executor/executor.h"
#include "../../../misc/xor/xor.h"
#include "../../../misc/memory/memory.h"

#include <msgpack.hpp>
#include <sstream>

namespace event_logger
{
    bool m_is_hooked;
}

bool event_logger::is_hooked()
{
    return m_is_hooked;
}

NativeHandler g_TriggerClientEventInternal_o;
NativeHandler g_TriggerServerEventInternal_o;

bool g_log_client_events = false;
bool g_log_server_events = false;

std::vector<std::string> g_blocked_server_events;
std::vector<std::string> g_blocked_client_events;

namespace event_logger
{
    std::vector<event_t> m_server_events;
    std::vector<event_t> m_client_events;
}

std::vector<event_t> event_logger::get_client_events()
{
    return m_client_events;
}
std::vector<event_t> event_logger::get_server_events()
{
    return m_server_events;
}

void event_logger::clear_client_events()
{
    m_client_events.clear();
}

void event_logger::clear_server_events()
{
    m_server_events.clear();
}

void event_logger::log_client_event(event_t event)
{
    m_client_events.push_back(event);
}

void event_logger::log_server_event(event_t event)
{
    m_server_events.push_back(event);
}

void event_logger::set_log_client_events(bool value)
{
    g_log_client_events = value;
}

void event_logger::set_log_server_events(bool value)
{
    g_log_server_events = value;
}

void event_logger::block_server_event(std::string event_name)
{
    bool found = false;

    for (auto blocked_event : g_blocked_server_events)
    {
        if ((blocked_event == event_name))
            found = true;
    }

    if (!found)
        g_blocked_server_events.push_back(event_name);
}

void event_logger::block_client_event(std::string event_name)
{
    bool found = false;

    for (auto blocked_event : g_blocked_client_events)
    {
        if ((blocked_event == event_name))
            found = true;
    }

    if (!found)
        g_blocked_client_events.push_back(event_name);
}

void event_logger::unblock_server_event(std::string event_name)
{
    int i = 0;

    for (auto blocked_event : g_blocked_server_events)
    {
        if ((blocked_event == event_name))
            g_blocked_server_events.erase(g_blocked_server_events.begin() + i);

        i++;
    }
}

void event_logger::unblock_client_event(std::string event_name)
{
    int i = 0;

    for (auto blocked_event : g_blocked_client_events)
    {
        if ((blocked_event == event_name))
            g_blocked_client_events.erase(g_blocked_client_events.begin() + i);

        i++;
    }
}

std::vector<std::string> event_logger::get_client_blocked_events()
{
    return g_blocked_client_events;
}

std::vector<std::string> event_logger::get_server_blocked_events()
{
    return g_blocked_server_events;
}

bool should_run_server_event(std::string eventName)
{
    for (auto blocked_event : g_blocked_server_events)
        if (blocked_event == eventName)
            return false;

    return true;
}

bool should_run_client_event(std::string eventName)
{
    for (auto blocked_event : g_blocked_client_events)
        if (blocked_event == eventName)
            return false;

    return true;
}

void try_log_client(scrNativeCallContext* cxt)
{
    std::string eventName = cxt->GetArgument<const char*>(0);

    size_t payloadSize = cxt->GetArgument<uint32_t>(2);
    std::string eventPayload = "";

    if (payloadSize > 0)
    {
        eventPayload = std::string(cxt->GetArgument<const char*>(1), payloadSize);

        executor::event_handler(eventName, eventPayload);

        //msgpack::unpacked msg;

        msgpack::object_handle msg = msgpack::unpack(eventPayload.c_str(), eventPayload.size());

        msgpack::object obj = msg.get();

        std::stringstream ss;

        ss << obj;

        std::string deserialized_payload = ss.str();

        event_logger::log_client_event({ eventName, deserialized_payload, (std::string)invoker::Invoke<char*>(0xE5E9EBBB) });
    }
    else
        event_logger::log_client_event({ eventName, _(""), (std::string)invoker::Invoke<char*>(0xE5E9EBBB) });
}

void try_log_server(scrNativeCallContext* cxt)
{
    std::string eventName = cxt->GetArgument<const char*>(0);

    size_t payloadSize = cxt->GetArgument<uint32_t>(2);
    std::string eventPayload = "";

    if (payloadSize > 0)
    {
        eventPayload = std::string(cxt->GetArgument<const char*>(1), payloadSize);

        executor::server_event_handler(eventName, eventPayload);

        msgpack::object_handle msg = msgpack::unpack(eventPayload.c_str(), eventPayload.size());

        msgpack::object obj = msg.get();

        std::stringstream ss;

        ss << obj;

        std::string deserialized_payload = ss.str();

        event_logger::log_server_event({ eventName, deserialized_payload, (std::string)invoker::Invoke<char*>(0xE5E9EBBB) });
    }
    else
        event_logger::log_server_event({ eventName, _(""), (std::string)invoker::Invoke<char*>(0xE5E9EBBB) });
}

char trigger_shellcode[] = { 0x48, 0xB8, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0xFF, 0xE0 };
#include <tlhelp32.h>

void TriggerClientEventInternal_hk(scrNativeCallContext* cxt)
{
    /*
    printf("------------------\n");

    void* stack_buffer[63];
    auto stack_size = RtlCaptureStackBackTrace(0, 63, stack_buffer, 0);

    for (int i = 0; i < stack_size; ++i)
    {
        MODULEENTRY32 module32;
        module32.dwSize = sizeof(MODULEENTRY32);

        HANDLE snapShot = CreateToolhelp32Snapshot(TH32CS_SNAPMODULE, 0);
        if (snapShot != INVALID_HANDLE_VALUE)
        {
            if (Module32First(snapShot, &module32))
            {
                do
                {
                    (DWORD)module32.modBaseAddr;
                    module32.modBaseSize;

                    if ((__int64)stack_buffer[i] > (__int64)module32.modBaseAddr && (__int64)stack_buffer[i] < (__int64)module32.modBaseAddr + (__int64)module32.modBaseSize)
                    {
                        printf("[%ls]: 0x%llX \n", module32.szModule, (__int64)stack_buffer[i] - (__int64)module32.modBaseAddr);
                    }

                } while (Module32Next(snapShot, &module32));
            }
            CloseHandle(snapShot);
        }
    }

    printf("------------------\n");
    */
    if (g_log_client_events)
        try_log_client(cxt);

    std::string eventName = cxt->GetArgument<const char*>(0);

    if (should_run_client_event(eventName))
        return g_TriggerClientEventInternal_o(cxt);
}

void TriggerServerEventInternal_hk(scrNativeCallContext* cxt)
{
    if (g_log_server_events)
        try_log_server(cxt);

    std::string eventName = cxt->GetArgument<const char*>(0);

    if (should_run_server_event(eventName))
        return g_TriggerServerEventInternal_o(cxt);
}

std::pair<__int64, __int64> event_logger::get_original()
{
    return { (__int64)g_TriggerServerEventInternal_o, (__int64)g_TriggerClientEventInternal_o };
}

std::vector<std::string> yoinked_events;

void event_logger::yoink_client_event(std::string event)
{
    yoinked_events.push_back(event);
}

#include "../../console/console.h"

__int64 __declspec(noinline) arg_changer2(scrNativeCallContext* cxt)
{
    std::string eventName = cxt->GetArgument<const char*>(0);

    //console::log(eventName, 255, 255, 0);

    if (!yoinked_events.empty())
    {
        std::string yoinked = yoinked_events.at(0);

        yoinked_events.erase(yoinked_events.begin());

        char* yoinked_char = (char*)malloc(yoinked.length());

        memory::_memcpy((uint8_t*)(yoinked_char), (uint8_t*)yoinked.c_str(), yoinked.length() + 1);

        console::log(eventName + " yoinked to " + yoinked, 0, 255, 255);

        cxt->SetArgument<const char*>(0, yoinked_char);
        cxt->SetArgument<char*>(1, yoinked_char);
        cxt->SetArgument<uint32_t>(2, 0);
    }

    return 1;
}

/*
__int64 __declspec(noinline) trigger_event_hk(__int64 a1, __int64 a2, scrNativeCallContext* cxt)
{
    ((NativeHandler)(a1))(cxt);
    ((NativeHandler)(a2))(cxt);

    return 0;
}
*/

//char trigger_event_shellcode2[] = { 0x49, 0x89, 0xCB, 0x48, 0xB8, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0xFF, 0xE0, 0x48, 0xB8, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x4C, 0x89, 0xD9, 0xFF, 0xE0 };
char trigger_shellcode3[] = { 0x48 , 0x89 , 0x5C , 0x24 , 0x08 , 0x57 , 0x48 , 0x83 , 0xEC , 0x20 , 0x48 , 0x8B , 0xC1 , 0x49 , 0x8B , 0xD8 , 0x49 , 0x8B , 0xC8 , 0x48 , 0x8B , 0xFA , 0xFF , 0xD0 , 0x48 , 0x8B , 0xCB , 0xFF , 0xD7 , 0x48 , 0x8B , 0x5C , 0x24 , 0x30 , 0x33 , 0xC0 , 0x48 , 0x83 , 0xC4 , 0x20 , 0x5F , 0xC3 };
char trigger_shellcode4[] = { 0x49, 0x89, 0xC8, 0x48, 0xB9, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x48, 0xBA, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x48, 0xB8, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0xFF, 0xE0 };

bool event_logger::init()
{
    __int64 game = (__int64)memory::get_process_base();
    __int64 codecave = memory::pattern_scan(game, _("4E 4F 46 52 49 45 4E 44 53 5F 54 49 54 4C 45 00 46 52 49 45 4E 44 5F 53 59 4E 43 5F 45 52 52 4F 52"));

    /*
    invoker::set_hook_enabled(true);

    memory::_memcpy((uint8_t*)(codecave), (uint8_t*)trigger_shellcode3, sizeof trigger_shellcode3);

    UINT64 target = (UINT64)invoker::get_native_handler(0x91310870);

    *(UINT64*)&trigger_shellcode4[5] = (UINT64)arg_changer2;
    *(UINT64*)&trigger_shellcode4[15] = (UINT64)target;
    *(UINT64*)&trigger_shellcode4[25] = (UINT64)codecave;

    memory::_memcpy((uint8_t*)(codecave + sizeof trigger_shellcode3), (uint8_t*)trigger_shellcode4, sizeof trigger_shellcode4);

    auto o = invoker::hook_native(0x91310870, (NativeHandler)(codecave + sizeof trigger_shellcode3));

    invoker::set_hook_enabled(false);

    */
    
    /*
    memory::_memcpy((uint8_t*)(codecave + 4 * 8 + 0x5), (uint8_t*)trigger_event_shellcode2, sizeof(trigger_event_shellcode2));

    g_TriggerClientEventInternal_o = invoker::hook_native(0x91310870, (NativeHandler)(codecave + 4 * 8 + 0x5));
    */
    /*
    *(UINT64*)&trigger_shellcode[2] = (UINT64)TriggerClientEventInternal_hk;
    memory::_memcpy((uint8_t*)(codecave + 4 * 8 + 0x5), (uint8_t*)trigger_shellcode, sizeof(trigger_shellcode));

    g_TriggerClientEventInternal_o = invoker::hook_native(0x91310870, TriggerClientEventInternal_hk);
    g_TriggerClientEventInternal_o = invoker::hook_native(0x91310870, (NativeHandler)(codecave + 4 * 8 + 0x5));

    *(UINT64*)&trigger_shellcode[2] = (UINT64)TriggerServerEventInternal_hk;
    memory::_memcpy((uint8_t*)(codecave + 4 * 8 + 0x5 + 0x25), (uint8_t*)trigger_shellcode, sizeof(trigger_shellcode));

    g_TriggerServerEventInternal_o = invoker::hook_native(0x7FDD1128, TriggerServerEventInternal_hk);
    g_TriggerServerEventInternal_o = invoker::hook_native(0x7FDD1128, (NativeHandler)(codecave + 4 * 8 + 0x5 + 0x25));

    if (g_TriggerClientEventInternal_o && g_TriggerServerEventInternal_o)
        m_is_hooked = true;
        */

    return true;
}