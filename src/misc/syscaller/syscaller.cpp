#include "syscaller.hpp"

#include "../xor/xor.h"
#include "../lazy_importer/lazy_importer.h"

uintptr_t syscaller::get_function(const char* syscall_name)
{
	if (!m_ntdll)
		m_ntdll = (uintptr_t)IMPORT(GetModuleHandleA)(_("ntdll.dll"));

	return (uintptr_t)IMPORT(GetProcAddress)((HMODULE)m_ntdll, syscall_name);
}