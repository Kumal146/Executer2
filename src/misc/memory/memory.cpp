#include "memory.h"
#include "../../misc/lazy_importer/lazy_importer.h"

wchar_t* memory::get_file_from_name_path(wchar_t* Path)
{
	wchar_t* LastSlash = NULL;
	for (DWORD i = 0; Path[i] != NULL; i++)
	{
		if (Path[i] == '\\')
			LastSlash = &Path[i + 1];
	}
	return LastSlash;
}
wchar_t* memory::remove_file_extension(wchar_t* FullFileName, wchar_t* OutputBuffer, DWORD OutputBufferSize)
{
	wchar_t* LastDot = NULL;
	for (DWORD i = 0; FullFileName[i] != NULL; i++)
		if (FullFileName[i] == '.')
			LastDot = &FullFileName[i];

	for (DWORD j = 0; j < OutputBufferSize; j++)
	{
		OutputBuffer[j] = FullFileName[j];
		if (&FullFileName[j] == LastDot)
		{
			OutputBuffer[j] = NULL;
			break;
		}
	}
	OutputBuffer[OutputBufferSize - 1] = NULL;
	return OutputBuffer;
}

HMODULE WINAPI memory::get_module_w(_In_opt_ LPCWSTR lpModuleName)
{
	PEB* ProcessEnvironmentBlock = ((PEB*)((TEB*)((TEB*)NtCurrentTeb())->ProcessEnvironmentBlock));
	if (lpModuleName == nullptr)
		return (HMODULE)(ProcessEnvironmentBlock->ImageBaseAddress);

	PEB_LDR_DATA* Ldr = ProcessEnvironmentBlock->Ldr;

	LIST_ENTRY* ModuleLists[3] = { 0,0,0 };
	ModuleLists[0] = &Ldr->InLoadOrderModuleList;
	ModuleLists[1] = &Ldr->InMemoryOrderModuleList;
	ModuleLists[2] = &Ldr->InInitializationOrderModuleList;
	for (int j = 0; j < 3; j++)
	{
		for (LIST_ENTRY* pListEntry = ModuleLists[j]->Flink;
			pListEntry != ModuleLists[j];
			pListEntry = pListEntry->Flink)
		{
			LDR_DATA_TABLE_ENTRY* pEntry = (LDR_DATA_TABLE_ENTRY*)((BYTE*)pListEntry - sizeof(LIST_ENTRY) * j); //= CONTAINING_RECORD( pListEntry, LDR_DATA_TABLE_ENTRY, InLoadOrderLinks );

			if (_wcsicmp(pEntry->BaseDllName.Buffer, lpModuleName) == 0)
				return (HMODULE)pEntry->DllBase;

			wchar_t* FileName = get_file_from_name_path(pEntry->FullDllName.Buffer);

			if (!FileName)
				continue;

			if (_wcsicmp(FileName, lpModuleName) == 0)
				return (HMODULE)pEntry->DllBase;

			wchar_t FileNameWithoutExtension[256];

			remove_file_extension(FileName, FileNameWithoutExtension, 256);

			if (_wcsicmp(FileNameWithoutExtension, lpModuleName) == 0)
				return (HMODULE)pEntry->DllBase;
		}
	}
	return nullptr;
}


HMODULE WINAPI memory::get_process_base()
{
	PEB* ProcessEnvironmentBlock = ((PEB*)((TEB*)((TEB*)NtCurrentTeb())->ProcessEnvironmentBlock));

	PEB_LDR_DATA* Ldr = ProcessEnvironmentBlock->Ldr;

	LIST_ENTRY* ModuleLists[3] = { 0,0,0 };

	ModuleLists[0] = &Ldr->InLoadOrderModuleList;
	ModuleLists[1] = &Ldr->InMemoryOrderModuleList;
	ModuleLists[2] = &Ldr->InInitializationOrderModuleList;

	for (int j = 0; j < 3; j++)
	{
		for (LIST_ENTRY* pListEntry = ModuleLists[j]->Flink;
			pListEntry != ModuleLists[j];
			pListEntry = pListEntry->Flink)
		{
			LDR_DATA_TABLE_ENTRY* pEntry = (LDR_DATA_TABLE_ENTRY*)((BYTE*)pListEntry - sizeof(LIST_ENTRY) * j);

			return (HMODULE)pEntry->DllBase;
		}
	}
	return nullptr;
}

DWORD64 WINAPI memory::get_module_a(_In_opt_ LPCSTR lpModuleName) {
	DWORD ModuleNameLength = (DWORD)strlen(lpModuleName) + 1;

	DWORD NewBufferSize = sizeof(wchar_t) * ModuleNameLength;
	wchar_t* W_ModuleName = (wchar_t*)alloca(NewBufferSize);
	for (DWORD i = 0; i < ModuleNameLength; i++)
		W_ModuleName[i] = lpModuleName[i];

	HMODULE hReturnModule = get_module_w(W_ModuleName);

	RtlSecureZeroMemory(W_ModuleName, NewBufferSize);

	return (DWORD64)hReturnModule;
}

uintptr_t memory::pattern_scan(uintptr_t moduleAdress, const char* signature)
{
	static auto patternToByte = [](const char* pattern)
	{
		auto       bytes = std::vector<int>{};
		const auto start = const_cast<char*>(pattern);
		const auto end = const_cast<char*>(pattern) + strlen(pattern);

		for (auto current = start; current < end; ++current)
		{
			if (*current == '?')
			{
				++current;

				if (*current == '?')
					++current;

				bytes.push_back(-1);
			}
			else { bytes.push_back(strtoul(current, &current, 16)); }
		}
		return bytes;
	};

	const auto dosHeader = (PIMAGE_DOS_HEADER)moduleAdress;
	const auto ntHeaders = (PIMAGE_NT_HEADERS)((std::uint8_t*)moduleAdress + dosHeader->e_lfanew);

	const auto sizeOfImage = ntHeaders->OptionalHeader.SizeOfImage;
	auto       patternBytes = patternToByte(signature);
	const auto scanBytes = reinterpret_cast<std::uint8_t*>(moduleAdress);

	const auto s = patternBytes.size();
	const auto d = patternBytes.data();

	__int64 current_page = 0;
	__int64 current_page_size = 0;

	for (auto i = 0ul; i < sizeOfImage - s; ++i)
	{
		__int64 addr = i + moduleAdress;

		if (addr >= current_page + current_page_size)
		{
			MEMORY_BASIC_INFORMATION info;

			IMPORT(VirtualQuery)((void*)addr, &info, sizeof(MEMORY_BASIC_INFORMATION));

			if (info.Protect == 0x140)
			{
				i += info.RegionSize;

				continue;
			}
			else
			{
				current_page = (__int64)info.BaseAddress;
				current_page_size = (__int64)info.RegionSize;
			}
		}

		bool found = true;
		for (auto j = 0ul; j < s; ++j)
		{
			if (scanBytes[i + j] != d[j] && d[j] != -1)
			{
				found = false;
				break;
			}
		}
		if (found) { return reinterpret_cast<uintptr_t>(&scanBytes[i]); }
	}
	return NULL;
}

BOOL memory::check_mask(PCHAR base, PCHAR pattern, PCHAR mask)
{
	for (; *mask; ++base, ++pattern, ++mask) {
		if ('x' == *mask && *base != *pattern) {
			return FALSE;
		}
	}

	return TRUE;
}

PVOID memory::find_pattern(PCHAR base, DWORD length, PCHAR pattern, PCHAR mask)
{
	__int64 current_page = 0;
	__int64 current_page_size = 0;

	length -= (DWORD)strlen(mask);

	for (DWORD i = 0; i <= length; ++i)
	{
		PVOID addr = &base[i];

		if ((__int64)addr >= current_page + current_page_size)
		{
			MEMORY_BASIC_INFORMATION info;

			IMPORT(VirtualQuery)(addr, &info, sizeof(MEMORY_BASIC_INFORMATION));

			if (info.Protect == 0x140)
			{
				i += info.RegionSize;

				continue;
			}
			else
			{
				current_page = (__int64)info.BaseAddress;
				current_page_size = (__int64)info.RegionSize;
			}
		}

		if (check_mask((PCHAR)addr, pattern, mask))
			return addr;
	}

	return 0;
}

PVOID memory::find_pattern_image(PCHAR base, PCHAR pattern, PCHAR mask)
{
	PVOID match = 0;

	PIMAGE_NT_HEADERS headers = (PIMAGE_NT_HEADERS)(base + ((PIMAGE_DOS_HEADER)base)->e_lfanew);
	PIMAGE_SECTION_HEADER sections = IMAGE_FIRST_SECTION(headers);
	for (DWORD i = 0; i < headers->FileHeader.NumberOfSections; ++i)
	{
		PIMAGE_SECTION_HEADER section = &sections[i];
		if ('EGAP' == *(PINT)section->Name || memcmp(section->Name, ".text", 5) == 0)
		{
			match = find_pattern(base + section->VirtualAddress, section->Misc.VirtualSize, pattern, mask);
			if (match)
				break;
		}
	}

	return match;
}

auto memory::get_function_size(__int64 address) -> __int64
{
	const auto scan = (std::uint8_t*)address;
	int i = 0;

	while (true)
	{
		if (scan[i] == 0xC3)
			return i;
		else
			i++;
	}
}

auto memory::delete_function(void* v_address) -> __int64
{
	return -1;

	__int64 address = (__int64)v_address;

	__int64 function_size = get_function_size(address);

	const auto function = (std::uint8_t*)address;

	for (int i = 0; i < function_size; i++)
		function[i] = 0;

	return 0;
}

void memory::_memcpy(uint8_t* address, uint8_t* src, uint32_t len)
{
	for (uint32_t i = 0UL; i < len; ++i)
		address[i] = src[i];
}

int memory::_memcmp(const void* s1, const void* s2, size_t n)
{
	if (n != 0) {
		const unsigned char* p1 = (const unsigned char*)s1;
		const unsigned char* p2 = (const unsigned char*)s2;

		do {
			if (*p1++ != *p2++)
				return (*--p1 - *--p2);
		} while (--n != 0);
	}
	return (0);
}

int memory::_strncmp(const char* s1, const char* s2, size_t n)
{
	if (n == 0) return 0;

	do
	{
		if (*s1 != *s2++) return *s1 - *--s2;
		if (*s1++ == 0) break;
	} while (--n != 0);

	return 0;
}

void memory::_memset(uint8_t* address, char value, uint32_t len)
{
	for (uint32_t i = 0UL; i < len; ++i)
		address[i] = value;
}

auto memory::encrypt_function(void* address) -> __int64
{
	return 0;
}

auto memory::decrypt_function(void* address) -> __int64
{
	return 0;
}

