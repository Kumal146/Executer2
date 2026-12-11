#ifndef MEMORY_H
#define MEMORY_H

#include <Windows.h>
#include <stdio.h>
#include <cstdint>
#include <functional>
#include <iostream>

struct CLIENT_ID
{
	HANDLE UniqueProcess;
	HANDLE UniqueThread;
};

//https://processhacker.sourceforge.io/doc/ntpebteb_8h_source.html#l00166
struct TEB
{
	NT_TIB NtTib;
	PVOID EnvironmentPointer;
	CLIENT_ID ClientId;
	PVOID ActiveRpcHandle;
	PVOID ThreadLocalStoragePointer;
	struct PEB* ProcessEnvironmentBlock;
	//...
};

//https://processhacker.sourceforge.io/doc/ntpsapi_8h_source.html#l00063
struct PEB_LDR_DATA
{
	ULONG Length;
	BOOLEAN Initialized;
	HANDLE SsHandle;
	LIST_ENTRY InLoadOrderModuleList;
	LIST_ENTRY InMemoryOrderModuleList;
	LIST_ENTRY InInitializationOrderModuleList;
	PVOID EntryInProgress;
	BOOLEAN ShutdownInProgress;
	HANDLE ShutdownThreadId;
};
//https://processhacker.sourceforge.io/doc/ntpebteb_8h_source.html#l00008
struct PEB
{
	BOOLEAN InheritedAddressSpace;
	BOOLEAN ReadImageFileExecOptions;
	BOOLEAN BeingDebugged;
	union
	{
		BOOLEAN BitField;
		struct
		{
			BOOLEAN ImageUsesLargePages : 1;
			BOOLEAN IsProtectedProcess : 1;
			BOOLEAN IsImageDynamicallyRelocated : 1;
			BOOLEAN SkipPatchingUser32Forwarders : 1;
			BOOLEAN IsPackagedProcess : 1;
			BOOLEAN IsAppContainer : 1;
			BOOLEAN IsProtectedProcessLight : 1;
			BOOLEAN SpareBits : 1;
		};
	};
	HANDLE Mutant;
	PVOID ImageBaseAddress;
	PEB_LDR_DATA* Ldr;
	//...
};
struct UNICODE_STRING
{
	USHORT Length;
	USHORT MaximumLength;
	PWCH Buffer;
};
//https://processhacker.sourceforge.io/doc/ntldr_8h_source.html#l00102
struct LDR_DATA_TABLE_ENTRY
{
	LIST_ENTRY InLoadOrderLinks;
	LIST_ENTRY InMemoryOrderLinks;
	union
	{
		LIST_ENTRY InInitializationOrderLinks;
		LIST_ENTRY InProgressLinks;
	};
	PVOID DllBase;
	PVOID EntryPoint;
	ULONG SizeOfImage;
	UNICODE_STRING FullDllName;
	UNICODE_STRING BaseDllName;
	//...
};

namespace memory
{
	wchar_t* get_file_from_name_path(wchar_t* Path);
	wchar_t* remove_file_extension(wchar_t* FullFileName, wchar_t* OutputBuffer, DWORD OutputBufferSize);

	HMODULE WINAPI get_module_w(_In_opt_ LPCWSTR lpModuleName);
	DWORD64 WINAPI get_module_a(_In_opt_ LPCSTR lpModuleName);


	HMODULE WINAPI get_process_base();

	BOOL check_mask(PCHAR base, PCHAR pattern, PCHAR mask);
	PVOID find_pattern(PCHAR base, DWORD length, PCHAR pattern, PCHAR mask);
	PVOID find_pattern_image(PCHAR base, PCHAR pattern, PCHAR mask);
	uintptr_t pattern_scan(uintptr_t moduleAdress, const char* signature);

	auto get_function_size(__int64 address) -> __int64;
	auto delete_function(void* address) -> __int64;
	auto encrypt_function(void* address) -> __int64;
	auto decrypt_function(void* address) -> __int64;

	void _memset(uint8_t* address, char value, uint32_t len);
	void _memcpy(uint8_t* address, uint8_t* src, uint32_t len);
	int _memcmp(const void* s1, const void* s2, size_t n);
	int _strncmp(const char* s1, const char* s2, size_t n);
};

#endif