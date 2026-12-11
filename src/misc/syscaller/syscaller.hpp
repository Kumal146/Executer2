#pragma once
#include <iostream>
#include <windows.h>
#include <string_view>

extern "C" void* syscall_stub();

class syscaller 
{
public:
    template<typename type, typename ...args>
    type call(const char* syscall_name, args... argz) 
    {
        auto func = get_function(syscall_name);
        auto index_for_syscall = *(std::uint32_t*)(func + 4);

        return this->syscall_internal<type>(index_for_syscall, std::forward<args>(argz)...);
    }

private:

    uintptr_t get_function(const char* syscall_name);

    template<typename type, typename First = void*, typename Second = void*, typename Third = void*, typename Fourth = void*>
    type syscall_internal(std::uint32_t idx, First first = 0, Second second = 0, Third third = 0, Fourth fourth = 0)
    {
        return reinterpret_cast<type(*)(First, Second, Third, Fourth, std::uint32_t)>(&syscall_stub)(first, second, third, fourth, idx);
    }

    template<typename type, typename First, typename Second, typename Third, typename Fourth, typename... Args>
    type syscall_internal(std::uint32_t idx, First first, Second second, Third third, Fourth fourth, Args... args)
    {
        return reinterpret_cast<type(*)(First, Second, Third, Fourth, std::uint32_t, Args...)>(&syscall_stub)(first, second, third, fourth, idx, args...);
    }

private:
    uintptr_t m_ntdll;
};