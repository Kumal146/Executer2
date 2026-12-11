#include "net.h"


#include <WS2tcpip.h>
#include <iostream>
#include <tuple>
#include <mutex>
#include <functional>
#include <queue>
#include <concurrent_queue.h>
#include <ppltasks.h>

#include <msgpack.hpp>

#include "../../../misc/memory/pattern.h"
#include "../../../misc/memory/memory.h"

namespace net
{
	enum class AddressFamily
	{
		None,
		IPv4 = AF_INET,
		IPv6 = AF_INET6
	};

	class
		PeerAddress
	{
	public:
		union AddressData
		{
			sockaddr_storage addr;
			sockaddr_in in4;
			sockaddr_in6 in6;
		};

		AddressData m_addr;
	};
}

enum NetAddressType
{
	NA_NONE,
	NA_INET4,
	NA_INET6
};

class
	NetAddress
{
public:
	NetAddressType m_type;

	union
	{
		sockaddr_in m_in4;
		sockaddr_in6 m_in6;
	};
};
class INetMetricSink {};

struct RoutingPacket
{
	uint16_t netID;
	std::string payload;
	uint32_t genTime;

	RoutingPacket();
};

class INetLibrary
{
public:
	virtual uint16_t GetServerNetID() = 0;

	virtual uint16_t GetServerSlotID() = 0;
	static void PostGameLoad(HMODULE module, bool* continueLoad);

	static void SetNetLibrary(INetLibrary* netLibrary);
};


class INetLibraryInherit
{
public:
	virtual NetAddress GetCurrentServer() = 0;

	virtual void ProcessOOB(const NetAddress& from, const char* oob, size_t length) = 0;

	virtual int GetConnectionState() = 0;

	virtual void SetConnectionState(int state) = 0;

	virtual int GetServerProtocol() = 0;

	virtual INetMetricSink* GetMetricSink() = 0;

	virtual void HandleReliableCommand(uint32_t msgType, const char* buf, size_t length) = 0;

	virtual void HandleConnected(int serverNetID, int hostNetID, int hostBase, int slotID, uint64_t serverTime) = 0;

	virtual void EnqueueRoutedPacket(uint16_t netID, const std::string& packet) = 0;

	virtual bool GetOutgoingPacket(RoutingPacket& packet) = 0;

	virtual void SendOutOfBand(const NetAddress& address, const char* format, ...) = 0;

	virtual void AddReceiveTick() = 0;

	virtual void AddSendTick() = 0;

	virtual net::PeerAddress GetCurrentPeer() = 0;

	virtual const std::string& GetCurrentServerUrl() = 0;
};

template<class T>
class fwRefContainer
{
private:
	T* m_ref;

public:
	fwRefContainer()
		: m_ref(nullptr)
	{

	}

	fwRefContainer(T* ref)
		: m_ref(ref)
	{
		if (m_ref)
		{
			m_ref->AddRef();
		}
	}

	~fwRefContainer()
	{
		if (m_ref)
		{
			if (m_ref->Release())
			{
				m_ref = nullptr;
			}
		}
	}

	fwRefContainer(const fwRefContainer& rc)
	{
		m_ref = rc.m_ref;

		if (m_ref)
		{
			m_ref->AddRef();
		}
	}

	template<typename TOther>
	fwRefContainer(const fwRefContainer<TOther>& rc)
	{
		m_ref = static_cast<T*>(rc.GetRef());

		if (m_ref)
		{
			m_ref->AddRef();
		}
	}

	uint32_t GetRefCount() const
	{
		return m_ref->GetRefCount();
	}

	T* GetRef() const
	{
		return m_ref;
	}

	T* operator->() const
	{
		return m_ref;
	}

	fwRefContainer& operator=(const fwRefContainer& other)
	{
		if (m_ref)
		{
			m_ref->Release();
		}

		m_ref = other.GetRef();

		if (m_ref)
		{
			m_ref->AddRef();
		}

		return *this;
	}

	template<class TOther>
	fwRefContainer& operator=(const fwRefContainer<TOther>& other)
	{
		if (m_ref)
		{
			m_ref->Release();
		}

		m_ref = other.GetRef();

		if (m_ref)
		{
			m_ref->AddRef();
		}

		return *this;
	}

	fwRefContainer& operator=(T* ref)
	{
		if (m_ref)
		{
			m_ref->Release();
		}

		m_ref = ref;

		if (m_ref)
		{
			m_ref->AddRef();
		}

		return *this;
	}
};


class NetLibraryImplBase
{
public:
	virtual ~NetLibraryImplBase() = default;

	//
	// Creates resources.
	//
	virtual void CreateResources() = 0;

	//
	// Runs a single network frame.
	//
	virtual void RunFrame() = 0;

	virtual void Reset() = 0;

	virtual void SendData(const NetAddress& netAddress, const char* data, size_t length) = 0;

	virtual void SendReliableCommand(uint32_t type, const char* buffer, size_t length) = 0;

	virtual void SendUnreliableCommand(uint32_t type, const char* buffer, size_t length)
	{
		return SendReliableCommand(type, buffer, length);
	}

	virtual void SendConnect(const std::string& token, const std::string& connectData) = 0;

	virtual bool HasTimedOut() = 0;

	virtual bool IsDisconnected() { return false; }

	virtual void Flush() = 0;

	virtual int32_t GetPing() = 0;

	virtual int32_t GetVariance() = 0;
};

class HttpClient {};
class HttpRequestPtr {};

template<typename THolder>
class IAttached
{
public:
	virtual void AttachToObject(THolder* object) = 0;
};

template<typename THolder>
class ComponentHolder
{
private:
	
	virtual const void GetInstanceRegistry() = 0;
};
class RefInstanceRegistry;

template<typename TBase>
class ComponentHolderImpl : public ComponentHolder<TBase>
{
	struct RefInstanceRegistryHolder
	{
		fwRefContainer<RefInstanceRegistry> registry;

		RefInstanceRegistryHolder()
		{
		}
	};

	RefInstanceRegistryHolder m_instanceRegistry;

	virtual const void GetInstanceRegistry();

};
#include <shared_mutex>
class NetLibrary: public INetLibrary, public INetLibraryInherit, public ComponentHolderImpl<NetLibrary>
{
public:
	enum ConnectionState
	{
		CS_IDLE,
		CS_INITING,
		CS_INITRECEIVED,
		CS_DOWNLOADING,
		CS_DOWNLOADCOMPLETE,
		CS_FETCHING,
		CS_CONNECTING,
		CS_CONNECTED,
		CS_ACTIVE
	};

public:
	inline std::shared_ptr<NetLibraryImplBase> GetImpl()
	{
		std::shared_lock _(m_implMutex);
		return 0;
	}

	std::unique_ptr<NetLibraryImplBase> m_impl;
	std::shared_mutex m_implMutex;

	uint16_t m_serverNetID;

	uint16_t m_serverSlotID;

	uint16_t m_hostNetID;

	uint32_t m_serverBase;

	uint32_t m_hostBase;

	uint64_t m_serverTime;

	volatile ConnectionState m_connectionState;

	ConnectionState m_lastConnectionState;

	NetAddress m_currentServer;

	net::PeerAddress m_currentServerPeer;

	std::string m_currentServerUrl;

	std::string m_token;

	uint32_t m_lastConnect;

	uint32_t m_connectAttempts;

	uint32_t m_lastReconnect;

	uint32_t m_reconnectAttempts;

	HttpClient* m_httpClient;

	HttpRequestPtr m_handshakeRequest;

	uint32_t m_outSequence;

	uint32_t m_serverProtocol;

	std::string m_playerName;

	fwRefContainer<INetMetricSink> m_metricSink;

	std::string m_infoString;

	std::string m_targetContext;

	std::string m_richError;

	HANDLE m_receiveEvent;

	concurrency::concurrent_queue<std::function<void()>> m_mainFrameQueue;

	std::function<void(const std::string&, const std::string&)> m_cardResponseHandler;

public:
	typedef std::function<void(const char* buf, size_t len)> ReliableHandlerType;

	std::unordered_multimap<uint32_t, std::tuple<ReliableHandlerType, bool>> m_reliableHandlers;

public:
	std::mutex m_incomingPacketMutex;
	std::queue<RoutingPacket> m_incomingPackets;
	concurrency::concurrent_queue<RoutingPacket> m_outgoingPackets;

public:
	void HandleReliableCommand(uint32_t msgType, const char* buf, size_t length) override;


public:
	inline bool AreDownloadsComplete()
	{
		return m_connectionState >= CS_DOWNLOADCOMPLETE;
	}

	virtual void ProcessOOB(const NetAddress& from, const char* oob, size_t length) override;

	virtual uint16_t GetServerNetID() = 0;

	virtual uint16_t GetHostNetID() = 0;

	virtual uint16_t GetServerSlotID() = 0;

	virtual uint32_t GetHostBase() = 0;

	virtual const char* GetPlayerName() = 0;

	virtual void SetPlayerName(const char* name) = 0;

	virtual void SetBase(uint32_t base) = 0;

	virtual void RunFrame() = 0;

	virtual concurrency::task<void> ConnectToServer(const std::string& rootUrl) = 0;

	virtual void Disconnect(const char* reason = "[not set]") = 0;

	virtual bool DequeueRoutedPacket(char* buffer, size_t* length, uint16_t* netID) = 0;

	virtual void RoutePacket(const char* buffer, size_t length, uint16_t netID) = 0;

	virtual void SendReliableCommand(const char* type, const char* buffer, size_t length) = 0;

	void SendUnreliableCommand(const char* type, const char* buffer, size_t length);

	void RunMainFrame();

	void HandleConnected(int serverNetID, int hostNetID, int hostBase, int slotID, uint64_t serverTime) override;

	bool GetOutgoingPacket(RoutingPacket& packet) override;

	bool WaitForRoutedPacket(uint32_t timeout);

	void EnqueueRoutedPacket(uint16_t netID, const std::string& packet) override;

	void SendOutOfBand(const NetAddress& address, const char* format, ...) override;

	void SendData(const NetAddress& address, const char* data, size_t length);

	void CreateResources();

	void SetHost(uint16_t netID, uint32_t base);

	void DownloadsComplete();

	bool IsPendingInGameReconnect();

	// waits for connection during the pre-game loading sequence
	bool ProcessPreGameTick();

	void AddReliableHandler(const char* type, const ReliableHandlerType& function, bool runOnMainThreadOnly = false);

	void Death();

	void Resurrection();

	void CancelDeferredConnection();

	void SubmitCardResponse(const std::string& dataJson, const std::string& token);

	uint64_t GetGUID();

	void SendNetEvent(const std::string& eventName, const std::string& argsSerialized, int target);

	void SetRichError(const std::string& data = "{}");

	inline uint32_t GetServerBase() { return m_serverBase; }

	inline bool IsDisconnected() { return m_connectionState == CS_IDLE; }

	inline INetMetricSink* GetMetricSink() override
	{
		return m_metricSink.GetRef();
	}

	inline virtual NetAddress GetCurrentServer() override
	{
		return m_currentServer;
	}

	inline virtual net::PeerAddress GetCurrentPeer()
	{
		return m_currentServerPeer;
	}

	inline net::PeerAddress GetCurrentPeer2()
	{
		return m_currentServerPeer;
	}

	inline virtual const std::string& GetCurrentServerUrl() override
	{
		return m_currentServerUrl;
	}

	inline int GetServerProtocol() override
	{
		return m_serverProtocol;
	}

	inline int GetConnectionState() override
	{
		return m_connectionState;
	}

	inline void SetConnectionState(int state) override
	{
		m_connectionState = (ConnectionState)state;
	}

	inline uint64_t GetServerInitTime()
	{
		return m_serverTime;
	}

	inline const std::string& GetTargetContext()
	{
		return m_targetContext;
	}

	int32_t GetPing();

	int32_t GetVariance();

	void SetMetricSink(fwRefContainer<INetMetricSink>& sink);

	virtual void AddReceiveTick() = 0;

	virtual void AddSendTick() = 0;

public:

};

namespace net
{
	class Buffer
	{
	private:
		std::shared_ptr<std::vector<uint8_t>> m_bytes;
		size_t m_curOff;

		bool m_end;

	private:
		void Initialize();

		void EnsureWritableSize(size_t length);

	public:
		inline std::shared_ptr<std::vector<uint8_t>> GetBytes()
		{
			return m_bytes;
		}

		inline const std::shared_ptr<std::vector<uint8_t>> GetBytes() const
		{
			return m_bytes;
		}

		Buffer();
		Buffer(const uint8_t* bytes, size_t length);
		Buffer(const std::vector<uint8_t>& origBytes);
		Buffer(size_t length);

		Buffer(const Buffer& other);
		Buffer(Buffer&& other);

		Buffer& operator=(const Buffer& other);
		Buffer& operator=(Buffer&& other);

		Buffer Clone() const;

		bool IsAtEnd() const;

		bool Read(void* buffer, size_t length);
		void Write(const void* buffer, size_t length);

		template<typename T>
		T Read()
		{
			T tempValue;
			Read(&tempValue, sizeof(T));

			return tempValue;
		}

		template<typename T>
		void Write(T value)
		{
			Write(&value, sizeof(T));
		}

		bool ReadTo(Buffer& other, size_t length);

		inline void Reset()
		{
			m_curOff = 0;
		}

		inline const uint8_t* GetBuffer() const { return &(*m_bytes)[0]; }
		inline size_t GetLength() const { return m_bytes->size(); }
		inline size_t GetCurOffset() const { return m_curOff; }
		inline size_t GetRemainingBytes() const { return GetLength() - GetCurOffset(); }
		inline void Seek(size_t position) { if (position <= GetLength()) { m_curOff = position; } }

		inline const std::vector<uint8_t>& GetData() const { return *m_bytes; }
	};
}

namespace net
{
	Buffer::Buffer()
	{
		Initialize();

		m_bytes = std::make_shared<std::vector<uint8_t>>();
	}

	Buffer::Buffer(const uint8_t* bytes, size_t length)
	{
		Initialize();

		m_bytes = std::make_shared<std::vector<uint8_t>>(length);

		memcpy(&(*m_bytes)[0], bytes, m_bytes->size());
	}

	Buffer::Buffer(const std::vector<uint8_t>& origBytes)
	{
		Initialize();

		m_bytes = std::make_shared<std::vector<uint8_t>>(origBytes);
	}

	Buffer::Buffer(size_t length)
	{
		Initialize();

		m_bytes = std::make_shared<std::vector<uint8_t>>(length);
	}

	Buffer::Buffer(const Buffer& other)
	{
		m_curOff = other.m_curOff;
		m_end = other.m_end;

		m_bytes = other.m_bytes;
	}

	Buffer::Buffer(Buffer&& other)
	{
		m_curOff = std::move(other.m_curOff);
		m_end = std::move(other.m_end);

		m_bytes = std::move(other.m_bytes);
	}

	Buffer& Buffer::operator=(const Buffer& other)
	{
		m_curOff = other.m_curOff;
		m_end = other.m_end;

		m_bytes = other.m_bytes;

		return *this;
	}

	Buffer& Buffer::operator=(Buffer&& other)
	{
		m_curOff = std::move(other.m_curOff);
		m_end = std::move(other.m_end);

		m_bytes = std::move(other.m_bytes);

		return *this;
	}

	Buffer Buffer::Clone() const
	{
		Buffer otherBuf(*GetBytes());
		otherBuf.m_end = m_end;
		otherBuf.m_curOff = m_curOff;

		return otherBuf;
	}

	void Buffer::Initialize()
	{
		m_curOff = 0;
		m_end = false;
	}

	bool Buffer::Read(void* buffer, size_t length)
	{
		if ((m_curOff + length) >= m_bytes->size())
		{
			m_end = true;

			// and if it really doesn't fit out of our buffer
			if ((m_curOff + length) > m_bytes->size())
			{
				memset(buffer, 0xCE, sizeof(length));
				return false;
			}
		}

		memcpy(buffer, &(*m_bytes)[m_curOff], length);
		m_curOff += length;

		return true;
	}

	void Buffer::EnsureWritableSize(size_t length)
	{
		if ((m_curOff + length) >= m_bytes->size())
		{
			m_bytes->resize(m_curOff + length);
		}
	}

	void Buffer::Write(const void* buffer, size_t length)
	{
		EnsureWritableSize(length);

		memcpy(&(*m_bytes)[m_curOff], buffer, length);
		m_curOff += length;
	}

	bool Buffer::ReadTo(Buffer& other, size_t length)
	{
		other.EnsureWritableSize(length);

		if ((m_curOff + length) > m_bytes->size())
		{
			return false;
		}

		auto bytes = GetBytes();
		auto otherBytes = other.GetBytes();

		memcpy(&(*otherBytes)[other.GetCurOffset()], &(*bytes)[GetCurOffset()], length);

		m_curOff += length;
		other.m_curOff += length; // ugly :(

		return true;
	}

	bool Buffer::IsAtEnd() const
	{
		return (m_end || m_curOff == m_bytes->size());
	}
}

#include <shared_mutex>

class ICoreGameInit
{
public:
	virtual bool GetGameLoaded() = 0;

	virtual void KillNetwork(const wchar_t* errorString) = 0;

	virtual bool TryDisconnect() = 0;

	virtual void SetPreventSavePointer(bool* preventSaveValue) = 0;

	virtual void LoadGameFirstLaunch(bool(*callBeforeLoad)()) = 0;

	virtual void ReloadGame() = 0;

	virtual bool TriggerError(const char* errorString) = 0;

	bool ShAllowed = false;

	bool EnhancedHostSupport = false;

	bool OneSyncEnabled = false;

	bool OneSyncBigIdEnabled = false;

	bool SyncIsARQ = false;

	uint64_t NetProtoVersion = 0;

private:
	std::set<std::string, std::less<>> VariableList;

	std::shared_mutex DataMutex;

	std::map<std::string, std::string, std::less<>> DataList;

public:
	template<typename T>
	inline bool HasVariable(const T& variable)
	{
		return (VariableList.find(variable) != VariableList.end());
	}

	inline void SetVariable(const std::string& variable)
	{
		if (VariableList.find(variable) == VariableList.end())
		{
			VariableList.insert(variable);
		}
	}

	inline void ClearVariable(const std::string& variable)
	{
		if (VariableList.find(variable) != VariableList.end())
		{
			VariableList.erase(variable);
		}
	}

	inline bool GetData(const std::string& key, std::string* value)
	{
		std::shared_lock<std::shared_mutex> lock(DataMutex);

		auto it = DataList.find(key);

		if (it != DataList.end())
		{
			*value = it->second;
			return true;
		}

		return false;
	}

	inline void SetData(const std::string& key, const std::string& value)
	{
		std::unique_lock<std::shared_mutex> lock(DataMutex);

		DataList[key] = value;
	}
};

#include "../../../misc/xor/xor.h"

NetLibrary* m_net;
__int64 net_dll;
__int64 net_instance;

ICoreGameInit* m_core;

struct ip_struct
{
	char ip[16];
};

ip_struct* ip;

bool __declspec(noinline) net::init(std::string a1, std::string a2, std::string a3, std::string a4, std::string a5, std::string a6)
{
	auto gta_net_five = memory::get_module_a(_("gta-net-five.dll"));
	net_dll = memory::get_module_a(_("net.dll"));

	auto pattern = (__int64)memory::find_pattern_image((PCHAR)gta_net_five, a1.data(), a2.data()); // (PCHAR)_("\x48\x89\x05\x00\x00\x00\x00\xE8\x00\x00\x00\x00\x48\x8B\x50\x10\x48\x8B\x0D\x00\x00\x00\x00"), (PCHAR)_("xxx????x????xxxxxxx????")

	a1.clear();
	a2.clear();

	m_net = *(NetLibrary**)(pattern + *reinterpret_cast<int*>(pattern + 0x3) + 0x7);

	__int64 icgi = (__int64)memory::find_pattern_image((PCHAR)gta_net_five, a3.data(), a4.data()); //  (PCHAR)_("\x48\x8B\x05\x00\x00\x00\x00\x4C\x8B\x70\x18"), (PCHAR)_("xxx????xxxx")

	a3.clear();
	a4.clear();

	m_core = *(ICoreGameInit**)(icgi + *reinterpret_cast<int*>(icgi + 0x3) + 0x7);

	__int64 ip_scan = (__int64)memory::find_pattern_image((PCHAR)net_dll, a5.data(), a6.data()); //  (PCHAR)_("\x48\x8D\x3D\x00\x00\x00\x00\x4C\x8B\xC7\xE8\x00\x00\x00\x00\x0F\x57\xC0\x0F\x11\x03"), (PCHAR)_("xxx????xxxx????xxxxxx")

	a5.clear();
	a6.clear();

	ip = (ip_struct*)(ip_scan + *reinterpret_cast<int*>(ip_scan + 0x3) + 0x7);

	return true;
}

typedef net::PeerAddress(__fastcall* get_peer_t)(NetLibrary*, char*);

#pragma section(".text")
__declspec(allocate(".text")) const unsigned char get_peer_stub[] = { 0x0F, 0x10, 0x41, 0x60, 0x48, 0x8B, 0xC2, 0x0F, 0x10, 0x49, 0x70, 0x0F, 0x11, 0x02, 0x0F, 0x10, 0x81, 0x80, 0x00, 0x00, 0x00, 0x0F, 0x11, 0x4A, 0x10, 0x0F, 0x10, 0x89, 0x90, 0x00, 0x00, 0x00, 0x0F, 0x11, 0x42, 0x20, 0x0F, 0x10, 0x81, 0xA0, 0x00, 0x00, 0x00, 0x0F, 0x11, 0x4A, 0x30, 0x0F, 0x10, 0x89, 0xB0, 0x00, 0x00, 0x00, 0x0F, 0x11, 0x42, 0x40, 0x0F, 0x10, 0x81, 0xC0, 0x00, 0x00, 0x00, 0x0F, 0x11, 0x4A, 0x50, 0x0F, 0x10, 0x89, 0xD0, 0x00, 0x00, 0x00, 0x0F, 0x11, 0x42, 0x60, 0x0F, 0x11, 0x4A, 0x70, 0xC3 };
__declspec(allocate(".text")) const unsigned char get_peer_stub2[] ={ 0x0f,0x10,0x41,0x60,0x48,0x8b,0xc2,0x0f,0x10,0x49,0x70,0x0f,0x11,0x02,0x0f,0x10,0x81,0x80,0x00,0x00,0x00,0x0f,0x11,0x4a,0x10,0x0f,0x10,0x89,0x90,0x00,0x00,0x00,0x0f,0x11,0x42,0x20,0x0f,0x10,0x81,0xa0,0x00,0x00,0x00,0x0f,0x11,0x4a,0x30,0x0f,0x10,0x89,0xb0,0x00,0x00,0x00,0x0f,0x11,0x42,0x40,0x0f,0x10,0x81,0xc0,0x00, 0x00,0x00,0x0f,0x11,0x4a,0x50,0x0f,0x10,0x89,0xd0,0x00,0x00,0x00,0x0f,0x11,0x42,0x60,0x0f,0x11,0x4a,0x70, 0xC3 };

get_peer_t get_peer = (get_peer_t)(&get_peer_stub2);

std::string net::get_ip()
{
	return std::string(ip->ip);
}
#include <sstream>

std::string net::get_ip_with_port()
{
	std::stringstream port_ss;

	port_ss << ntohs(m_net->GetCurrentPeer().m_addr.in4.sin_port);

	return std::string(ip->ip) + _(":") + port_ss.str();
}

std::string net::get_player_name()
{
	return m_net->GetPlayerName();
}

void net::set_player_name(std::string name)
{
	return m_net->SetPlayerName(name.c_str());
}

using SendNetEvent_t = const char* (__stdcall*)(__int64 a1, const std::string& eventName, const std::string& jsonString, int i);
using SendReliableCommand_t = void(__stdcall*)(__int64 a1, const char* type, const char* buffer, size_t length);

#include "../../../utils/Untils.h"

template<int Build>
struct rlSessionInfo
{
	uint8_t sessionId[16];
	net::PeerAddress addr;
};

template<int Build>
struct rlSessionDetail
{
	net::PeerAddress lanAddr; // ???
	uint64_t pad;
	rlSessionInfo<Build> addr;
	uint32_t unkVal;
	char pad2[284]; // seriously this struct is weird - even in 1032
	char systemKey[16];
};

struct netIpAddress
{
	union
	{
		uint32_t addr;
		uint8_t bytes[4];
	};
};

struct netSocketAddress
{
	netIpAddress ip;
	uint16_t port;
};

struct netPeerId
{
	uint64_t val;
};

struct rlGamerHandle
{
	uint8_t handle[16];
};

struct netPeerAddress
{
public:
	struct Impl505
	{
		uint64_t unkKey1;
		uint64_t unkKey2;
		uint32_t secKeyTime; // added in 393
		netSocketAddress relayAddr;
		netSocketAddress publicAddr;
		netSocketAddress localAddr;
		uint32_t newVal; // added in 372
		uint64_t rockstarAccountId; // 463/505
	};

	struct Impl2060
	{
		uint64_t unkKey1;
		uint64_t unkKey2;
		uint32_t secKeyTime;
		netSocketAddress relayAddr;
		netSocketAddress publicAddr;
		netSocketAddress localAddr;
		netSocketAddress unkAddr; // added in 2060
		uint32_t newVal;
		uint64_t rockstarAccountId;
	};

	// unions used here are to retain accessors for external usage
#pragma pack(push, 4)
	struct Impl2372
	{
		netPeerId peerId;

		// gamer handle + pad
		union
		{
			rlGamerHandle gamerHandle;

			// compat
			struct
			{
				uint64_t rockstarAccountId;
				char pad22[8];
			};
		};

		// peer key
		union
		{
			// compat
			struct
			{
				uint64_t unkKey1;
				uint64_t unkKey2;
				char pad3[16];
				uint32_t secKeyTime;
			};

			// real
			struct
			{
				uint8_t peerKey[32];
				uint8_t hasPeerKey;
			};
		};

		netSocketAddress relayAddr;
		netSocketAddress unkAddr;
		netSocketAddress publicAddr;
		netSocketAddress localAddr;

		uint32_t newVal;
	};
#pragma pack(pop)

	union Impls
	{
		Impl505 m1604;
		Impl2060 m2060;
		Impl2372 m2372;
	};

};

void net::crasher()
{
	/*
	std::unique_ptr<net::Buffer> msgBuffer(new net::Buffer(64));

	msgBuffer->Write<uint32_t>(m_net->GetServerNetID());
	msgBuffer->Write<uint32_t>(UINT32_MAX - 1);

	//m_net->m_impl->SendReliableCommand(HashString("msgHeHost"), (const char*)msgBuffer->GetBuffer(), msgBuffer->GetCurOffset());
	((SendReliableCommand_t)(net_dll + 0x47110))((__int64)m_net, "msgHeHost", (const char*)msgBuffer->GetBuffer(), msgBuffer->GetCurOffset());*/
	//net::Buffer buffer;

	//buffer.Write<uint16_t>(rand() % INT16_MAX);

	//((SendReliableCommand_t)(net_dll + 0x469E0))((__int64)m_net, "ccack", (const char*)buffer.GetData().data(), buffer.GetCurOffset());
	/*
	std::unique_ptr<net::Buffer> msgBuffer(new net::Buffer(64));

	msgBuffer->Write<uint32_t>(m_net->GetServerNetID());
	msgBuffer->Write<uint32_t>(UINT32_MAX - 1);

	//m_net->m_impl->SendReliableCommand(HashString("msgHeHost"), (const char*)msgBuffer->GetBuffer(), msgBuffer->GetCurOffset());
	((SendReliableCommand_t)(net_dll + 0x469E0))((__int64)m_net, _("msgHeHost"), (const char*)msgBuffer->GetBuffer(), msgBuffer->GetCurOffset());
	*/
	/*
	auto Build = 1645;

	static rlSessionInfo<1645> netAddr;
	memset(&netAddr, 0, sizeof(netAddr));
	
	if (Build < 2245)
	{
		netAddr.addr.secKeyTime() = m_net->GetHostBase() ^ 0xABCD;

		netAddr.addr.unkKey1() = m_net->GetHostBase();
		netAddr.addr.unkKey2() = m_net->GetHostBase();

		netAddr.addr.localAddr().ip.addr = (m_net->GetHostNetID() ^ 0xFEED) | 0xc0a80000;
		netAddr.addr.localAddr().port = 6672;

		netAddr.addr.relayAddr().ip.addr = (m_net->GetHostNetID() ^ 0xFEED) | 0xc0a80000;
		netAddr.addr.relayAddr().port = 6672;

		netAddr.addr.publicAddr().ip.addr = (m_net->GetHostNetID() ^ 0xFEED) | 0xc0a80000;
		netAddr.addr.publicAddr().port = 6672;
	}
	else
	{
		auto out = (netPeerAddress::Impl2372*)&netAddr.addr;
		out->peerId.val = (m_net->GetHostBase() | ((uint64_t)m_net->GetHostBase() << 32)) ^ 1;
		*(uint64_t*)&out->gamerHandle.handle[0] = m_net->GetHostBase();
		*(uint16_t*)&out->gamerHandle.handle[8] = 3;
		out->localAddr.ip.addr = (m_net->GetHostNetID() ^ 0xFEED) | 0xc0a80000;
		out->localAddr.port = 6672;
		out->relayAddr.ip.addr = (m_net->GetHostNetID() ^ 0xFEED) | 0xc0a80000;
		out->relayAddr.port = 6672;
		out->publicAddr.ip.addr = (m_net->GetHostNetID() ^ 0xFEED) | 0xc0a80000;
		out->publicAddr.port = 6672;

		for (int i = 0; i < sizeof(out->peerKey) / sizeof(uint32_t); i++)
		{
			*((uint32_t*)out->peerKey + i) = m_net->GetHostBase();
		}

		out->hasPeerKey = true;
	}

	*(uint32_t*)&netAddr.sessionId[0] = 0x2;//g_netLibrary->GetHostBase() ^ 0xFEAFEDE;
	*(uint32_t*)&netAddr.sessionId[8] = 0xCDCDCDCD;

	joinGame(getNetworkManager(), &netAddr, 1, 1, nullptr, 0);
	*/
	
	/*
	msgpack::sbuffer nameArgs;
	msgpack::packer<msgpack::sbuffer> packer(nameArgs);

	packer.pack_array(0);
	
	//((SendNetEvent_t)(net_dll + 0x46790))((__int64)m_net, "hostingSession", std::string(nameArgs.data(), nameArgs.size()), -2);

	//m_net->GetImpl()->SendNetEvent("hostingSession", std::string(nameArgs.data(), nameArgs.size()), -2);
	*/
}

void NetLibrary::SendNetEvent(const std::string& eventName, const std::string& jsonString, int i)
{
	/*
	const char* cmdType = "msgNetEvent";

	if (i == -1)
		i = UINT16_MAX;
	else if (i == -2)
		cmdType = "msgServerEvent";
	else if (i == -3)
		cmdType = "msgNetGameEvent";


	size_t eventNameLength = eventName.length();

	net::Buffer buffer;

	if (i >= 0)
		buffer.Write<uint16_t>(i);

	buffer.Write<uint16_t>(uint16_t(eventNameLength + 1));
	buffer.Write(eventName.c_str(), eventNameLength + 1);

	buffer.Write(jsonString.c_str(), jsonString.size());

	//SendReliableCommand(cmdType, reinterpret_cast<const char*>(buffer.GetBuffer()), buffer.GetCurOffset());
	((SendReliableCommand_t)(net_dll + 0x469E0))((__int64)m_net, cmdType, reinterpret_cast<const char*>(buffer.GetBuffer()), buffer.GetCurOffset());
	*/
}

void net::test()
{
	/*
	net::Buffer buffer;

	buffer.Write<uint8_t>(0);
	buffer.Write<uint64_t>(0);
	buffer.Write<uint64_t>(0);
	buffer.Write<uint64_t>(INT64_MAX);

	((SendReliableCommand_t)(net_dll + 0x469E0))((__int64)m_net, _("gameStateNAck"), (const char*)buffer.GetData().data(), buffer.GetCurOffset());
	*/
	//m_net->SendNetEvent("explosionEvent", "{}", -3);
	//((SendNetEvent_t)(net_dll + 0x47338))((__int64)m_net, "explosionEvent", "{}", 4294967294i64);
	//std::unique_ptr<net::Buffer> msgBuffer(new net::Buffer(64));

	//((SendReliableCommand_t)(net_dll + 0x469E0))((__int64)m_net, "msgHeHost", (const char*)msgBuffer->GetBuffer(), msgBuffer->GetCurOffset());

	//m_net->SendReliableCommand("explosionEvent", (const char*)msgBuffer->GetBuffer(), msgBuffer->GetCurOffset());
}

void net::enable_netevent_bypass()
{
	m_core->OneSyncEnabled = false;
	m_core->OneSyncBigIdEnabled = false;
	m_core->SyncIsARQ = false;
}

void net::setconnection(int state)
{
	m_net->SetConnectionState(state);
}

void net::disable_netevent_bypass()
{
	m_core->OneSyncEnabled = true;
	m_core->OneSyncBigIdEnabled = true;
	m_core->SyncIsARQ = true;
}

void net::setconnect()
{
	m_net->HandleConnected(1, 1, 1, 1, 0);
}

void net::enable_shbypass()
{
	m_core->ShAllowed = true;
}