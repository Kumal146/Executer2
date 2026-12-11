#include "../misc/memory/pattern.h"
#include "../misc/xor/xor.h"

struct fiFindData
{
	char fileName[256];
	uint64_t fileSize;
	FILETIME lastWriteTime;
	DWORD fileAttributes;
};

struct ResourceFlags
{
	// TODO: figure out which is physical and which is virtual
	uint32_t flag1;
	uint32_t flag2;
};


class fwEntity2
{
public:
	virtual ~fwEntity2() = 0;

	virtual bool IsOfType(uint32_t hash) = 0;
};

class fwEvent2
{
public:
	virtual ~fwEvent2() = 0;

	virtual void m_8() = 0;

	virtual bool Equals(fwEvent2* other) = 0;

	virtual int32_t GetId() = 0;

	virtual int m_20() = 0;

	virtual int m_28() = 0;

	virtual bool GetArguments(void* buffer, size_t len) = 0;

	virtual bool m_38() = 0;

	virtual bool m_40(fwEvent2* other) = 0;

	virtual bool m_0x9() = 0;
	virtual bool m_0xA() = 0;
	virtual bool m_0xB() = 0;
	virtual bool m_0xC() = 0;
	virtual bool m_0xD() = 0;
	virtual bool m_0xE() = 0;
	virtual void m_0xF() = 0;
	virtual bool m_0x10() = 0;
	virtual bool m_0x11() = 0;
	virtual bool m_0x12() = 0;
	virtual bool m_0x13() = 0;
	virtual bool m_0x14() = 0;
	virtual uint32_t m_0x15() = 0;
	virtual uint32_t m_0x16() = 0;
	virtual uint32_t m_0x17() = 0;
	virtual bool m_0x18(void*, void*) = 0;

	// vtable[25]: retrieve the entity associated with this event object
	virtual fwEntity2* GetEntity() = 0;
};

#include "../invoker/invoker.h"

class sysUseAllocator2
{
public:
	void* operator new(size_t size);

	inline void* operator new[](size_t size)
	{
		return sysUseAllocator2::operator new(size);
	}

	void operator delete(void* memory);

	inline void operator delete[](void* memory)
	{
		return sysUseAllocator2::operator delete(memory);
	}
};

// since Payne, RAGE devices are thread-safe (might not apply to V?)
// in V, RAGE devices use UTF-8
class  __declspec(novtable) fiDevice : public sysUseAllocator2
{
public:
	static fiDevice* GetDevice(const char* path, bool allowRoot);

	static bool MountGlobal(const char* mountPoint, fiDevice* device, bool allowRoot);

	static void Unmount(const char* rootPath);

	static void Unmount(fiDevice const& device);

	static fwEvent2* OnInitialMount;

public:
	virtual ~fiDevice() = 0;

	virtual uint64_t Open(const char* fileName, bool readOnly) = 0;

	virtual uint64_t OpenBulk(const char* fileName, uint64_t* ptr) = 0;

	virtual uint64_t OpenBulkWrap(const char* fileName, uint64_t* ptr, void*) = 0;

	virtual uint64_t CreateLocal(const char* fileName) = 0;

	virtual uint64_t Create(const char* fileName) = 0;

	virtual uint32_t Read(uint64_t handle, void* buffer, uint32_t toRead) = 0;

	virtual uint32_t ReadBulk(uint64_t handle, uint64_t ptr, void* buffer, uint32_t toRead) = 0;

	virtual uint32_t WriteBulk(uint64_t, int, int, int, int) = 0;

	virtual uint32_t Write(uint64_t, void*, int) = 0;

	virtual uint32_t Seek(uint64_t handle, int32_t distance, uint32_t method) = 0;

	virtual uint64_t SeekLong(uint64_t handle, int64_t distance, uint32_t method) = 0;

	virtual int32_t Close(uint64_t handle) = 0;

	virtual int32_t CloseBulk(uint64_t handle) = 0;

	virtual int GetFileLength(uint64_t handle) = 0;

	virtual uint64_t GetFileLengthUInt64(uint64_t handle) = 0;

	// dummy!
	virtual int m_40(int) = 0;

	virtual bool RemoveFile(const char* file) = 0;
	virtual int RenameFile(const char* from, const char* to) = 0;
	virtual int CreateDirectory(const char* dir) = 0;

	virtual int RemoveDirectory(const char* dir) = 0;

	virtual void m_xx() = 0;

	virtual uint64_t GetFileLengthLong(const char* fileName) = 0;

	virtual uint64_t GetFileTime(const char* file) = 0;
	virtual bool SetFileTime(const char* file, FILETIME fileTime) = 0;

	virtual uint64_t FindFirst(const char* path, fiFindData* findData) = 0;
	virtual bool FindNext(uint64_t handle, fiFindData* findData) = 0;
	virtual int FindClose(uint64_t handle) = 0;

	virtual fiDevice* GetUnkDevice() = 0;

	virtual void* m_xy(void*, int, void*) = 0;

	virtual bool Truncate(uint64_t handle) = 0;

	virtual uint32_t GetFileAttributes(const char* path) = 0;

	virtual bool m_xz() = 0;

	virtual bool SetFileAttributes(const char* file, uint32_t FileAttributes) = 0;

	virtual int m_yx() = 0;

	// read even if read() returns less than length
	virtual bool ReadFull(uint64_t handle, void* buffer, uint32_t length) = 0;

	virtual bool WriteFull(uint64_t handle, void* buffer, uint32_t length) = 0;

	virtual int32_t GetResourceVersion(const char* fileName, ResourceFlags* flags) = 0;

	virtual int32_t m_yy() = 0;

	virtual int32_t m_yz(void*) = 0;

	virtual int32_t m_zx(void*) = 0; // return 0x40000000

	virtual bool IsCollection() = 0;

	virtual bool m_addedIn1290() = 0;

	virtual fiDevice* GetCollection() = 0; // return this

	virtual bool m_ax() = 0;

	virtual int32_t GetCollectionId() = 0;

	virtual const char* GetName() = 0;

	/*virtual uint64_t m_84(int a1) = 0;
	virtual uint32_t m_88(int a1) = 0;
	virtual bool m_8C() = 0;
	virtual int m_90() = 0;
	virtual const char* getName() = 0;
	virtual rage::fiDevice* getUnkDevice() = 0;
	virtual int m_9C(int, int, int) = 0;
	virtual void acquireLock() = 0;
	virtual void releaseLock() = 0;*/
};

class  __declspec(novtable) fiDeviceImplemented : public fiDevice
{
protected:
	fiDeviceImplemented();

public:
	virtual ~fiDeviceImplemented();

	virtual uint64_t Open(const char* fileName, bool readOnly);

	virtual uint64_t OpenBulk(const char* fileName, uint64_t* ptr);

	virtual uint64_t OpenBulkWrap(const char* fileName, uint64_t* ptr, void*);

	virtual uint64_t CreateLocal(const char* fileName);

	virtual uint64_t Create(const char* fileName);

	virtual uint32_t Read(uint64_t handle, void* buffer, uint32_t toRead);

	virtual uint32_t ReadBulk(uint64_t handle, uint64_t ptr, void* buffer, uint32_t toRead);

	virtual uint32_t WriteBulk(uint64_t, int, int, int, int);

	virtual uint32_t Write(uint64_t, void*, int);

	virtual uint32_t Seek(uint64_t handle, int32_t distance, uint32_t method);

	virtual uint64_t SeekLong(uint64_t handle, int64_t distance, uint32_t method);

	virtual int32_t Close(uint64_t handle);

	virtual int32_t CloseBulk(uint64_t handle);

	virtual int GetFileLength(uint64_t handle);

	virtual uint64_t GetFileLengthUInt64(uint64_t handle);

	// dummy!
	virtual int m_40(int);

	virtual bool RemoveFile(const char* file);
	virtual int RenameFile(const char* from, const char* to);
	virtual int CreateDirectory(const char* dir);

	virtual int RemoveDirectory(const char* dir);

	virtual void m_xx();

	virtual uint64_t GetFileLengthLong(const char* fileName);

	virtual uint64_t GetFileTime(const char* file);
	virtual bool SetFileTime(const char* file, FILETIME fileTime);

	virtual uint64_t FindFirst(const char* path, fiFindData* findData);
	virtual bool FindNext(uint64_t handle, fiFindData* findData);
	virtual int FindClose(uint64_t handle);

	virtual fiDevice* GetUnkDevice();

	virtual void* m_xy(void*, int, void*);

	virtual bool Truncate(uint64_t handle);

	virtual uint32_t GetFileAttributes(const char* path);

	virtual bool m_xz();

	virtual bool SetFileAttributes(const char* file, uint32_t FileAttributes);

	virtual int m_yx();

	// read even if read() returns less than length
	virtual bool ReadFull(uint64_t handle, void* buffer, uint32_t length);

	virtual bool WriteFull(uint64_t handle, void* buffer, uint32_t length);

	virtual int32_t GetResourceVersion(const char* fileName, ResourceFlags* version);

	virtual int32_t m_yy();

	virtual int32_t m_yz(void*);

	virtual int32_t m_zx(void*); // return 0x40000000

	virtual bool IsCollection();

	virtual bool m_addedIn1290();

	virtual fiDevice* GetCollection(); // return this

	virtual bool m_ax();

	virtual int32_t GetCollectionId();

	virtual const char* GetName();
};

class  __declspec(novtable) fiDeviceRelative : public fiDeviceImplemented
{
private:
	char m_pad[272];
public:
	fiDeviceRelative();

	// any RAGE path can be used; including root-relative paths
	void SetPath(const char* relativeTo, fiDevice* baseDevice, bool allowRoot);

	// compatibility wrapper for NY code
	inline void SetPath(const char* relativeTo, bool allowRoot)
	{
		SetPath(relativeTo, nullptr, allowRoot);
	}

	// mounts the device in the device stack
	void Mount(const char* mountPoint);
};

class  __declspec(novtable) fiEncryptingDevice : public fiDeviceImplemented
{
private:
	void* m_keyState;
	void* m_0010;
	char m_buffer[4096];
	bool m_1018;
	alignas(int) char m_pad[64]; // unsure

private:
	void* AllocKeyState(const uint8_t* key);

public:
	fiEncryptingDevice(const std::array<uint8_t, 32>& key);

	void FreeKeyState();
};

class  __declspec(novtable) fiPackfile : public fiDeviceImplemented
{
private:
	char m_pad[368 + (0x650 - 0x590)];
public:
	fiPackfile();

	// any RAGE path can be used; including root-relative paths
	bool OpenPackfile(const char* archive, bool bTrue, int type, intptr_t veryFalse);

	// compatibility wrappers
	inline void OpenPackfile(const char* archive, bool bTrue, bool bFalse, int type, intptr_t veryFalse)
	{
		OpenPackfile(archive, bTrue, type, veryFalse);
	}

	inline void OpenPackfile(const char* archive, bool bTrue, bool bFalse, intptr_t veryFalse)
	{
		OpenPackfile(archive, bTrue, 3, veryFalse);
	}

	// mounts the device in the device stack
	void Mount(const char* mountPoint);

	// closes the package file
	void ClosePackfile();
};

#include "../invoker/spoofer/spoofer.h"

fiDevice* GetDevice(const char* a1, bool a2)
{
	typedef fiDevice* (__thiscall* GetDevice_t)(const char*, bool);
	//static GetDevice_t killScriptThread = (GetDevice_t)Utility::pattern(_("41 B8 07 00 00 00 48 8B F1 E8")).count(1).get(0).get<void>(-0x1F);

	__int64 killScriptThread = (__int64)Utility::pattern(_("41 B8 07 00 00 00 48 8B F1 E8")).count(1).get(0).get<void>(-0x1F);

	__int32 size = memory::get_function_size(killScriptThread);

	char* charytas = (char*)killScriptThread;

	std::string str;

	for (int i = 0; i < size + 1; i++)
	{
		char addressString[2];

		sprintf_s(addressString, _("%02hhX"), charytas[i]);

		str += addressString;
		str += " ";
	}
	return nullptr;
}

#ifndef FILE_ATTRIBUTE_DIRECTORY
#define FILE_ATTRIBUTE_DIRECTORY 0x10
#endif