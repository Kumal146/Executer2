#include "resources.h"

#include "../../../misc/memory/memory.h"
#include "../../../misc/xor/xor.h"

#include <filesystem>
#include <mutex>
namespace resources
{
	std::vector<ResourceImpl*>* m_resourcemanager;
	std::vector<std::string> m_blacklistedresources;
	std::deque<IScriptRuntime*>* ms_runtimeStack;
	std::recursive_mutex* ms_runtimeMutex;

	IScriptRuntime* m_globalruntime = 0;

	bool m_should_restart = true;
}

bool __declspec(noinline) resources::init(__int32 a1, __int32 a2)
{
	__int64 resources_core, scripting_core;

	resources_core = memory::get_module_a(_("citizen-resources-core.dll"));
	scripting_core = memory::get_module_a(_("citizen-scripting-core.dll"));

	if (!resources_core || !scripting_core)
		return false;

	__int64 resource_pointer = (__int64)memory::find_pattern_image((PCHAR)resources_core, (PCHAR)_("\x48\x8D\x0D\x00\x00\x00\x00\xE8\x00\x00\x00\x00\xEB\x21"), (PCHAR)_("xxx????x????xx"));
	__int64 runtime_stack = (__int64)memory::find_pattern_image((PCHAR)scripting_core, (PCHAR)_("\x48\x8D\x0D\x00\x00\x00\x00\xE8\x00\x00\x00\x00\x4C\x8B\x05\x00\x00\x00\x00"), (PCHAR)_("xxx????x????xxx????"));
	//__int64 runtime_mutex = (__int64)memory::find_pattern_image((PCHAR)scripting_core, (PCHAR)_("\x48\x8D\x0D\x00\x00\x00\x00\xE8\x00\x00\x00\x00\x85\xC0\x74\x00\x83\xF8\x03"), (PCHAR)_("xxx????x????xxx?xxx"));

	//__int64 resource_pointer = resources_core + a1;
	//__int64 runtime_stack = scripting_core + a2;
	
	//printf("resource_pointer: %d\n", resource_pointer - resources_core);
	//printf("runtime_stack: 0x%llX\n", runtime_stack - scripting_core);
	//printf("runtime_stack: 0x%llX\n", runtime_mutex - scripting_core);

	m_resourcemanager = (std::vector<ResourceImpl*>*)(resource_pointer + *reinterpret_cast<int*>(resource_pointer + 0x3) + 0x7);
	ms_runtimeStack = (std::deque<IScriptRuntime*>*)(runtime_stack + *reinterpret_cast<int*>(runtime_stack + 0x3) + 0x7);
	//ms_runtimeMutex = (std::recursive_mutex*)(runtime_mutex + *reinterpret_cast<int*>(runtime_mutex + 0x3) + 0x7);

	return true;
}

bool hooked = false;

__int64 table_copy[24];

bool resources::reset()
{
	if (!m_globalruntime)
		m_globalruntime = 0;

	if (ms_runtimeStack->size() > 0 && m_globalruntime == 0)
	{
		auto front = ms_runtimeStack->front();

		if (front)
			m_globalruntime = front;
	}

	if (m_resourcemanager->size() == 1)
		m_should_restart = true;

	if (m_should_restart == true && m_resourcemanager->size() > 1)
	{
		m_should_restart = false;
		return true;
	}
	else
		return false;
}

bool resources::stop_resources()
{
	for (auto res : m_blacklistedresources)
	{
		for (int i = 0; i < m_resourcemanager->size(); i++)
		{
			auto resource = m_resourcemanager->at(i);

			if (resource->name == res)
				resource->m_state = ResourceState::Stopped;
		}
	}
}

void resources::set_path(std::string resource_name, std::string path)
{
	for (int i = 0; i < m_resourcemanager->size(); i++)
	{
		auto resource = m_resourcemanager->at(i);

		if (resource->name == resource_name)
		{
			resource->m_rootPath = path;
		}
	}
}

bool resources::start_resources()
{
	for (auto res : m_blacklistedresources)
	{
		for (int i = 0; i < m_resourcemanager->size(); i++)
		{
			auto resource = m_resourcemanager->at(i);

			if (resource->name == res)
				resource->m_state = ResourceState::Started;
		}
	}
}

void resources::stop_resource(std::string resource_name)
{
	for (int i = 0; i < m_resourcemanager->size(); i++)
	{
		auto resource = m_resourcemanager->at(i);

		if (resource->name == resource_name)
		{
			resource->m_state = ResourceState::Stopped;
		}
	}
}

void resources::start_resource(std::string resource_name)
{
	for (int i = 0; i < m_resourcemanager->size(); i++)
	{
		auto resource = m_resourcemanager->at(i);

		if (resource->name == resource_name)
		{
			resource->m_state = ResourceState::Started;
		}
	}
}

std::string resources::get_resource_state(std::string resource_name)
{
	for (int i = 0; i < m_resourcemanager->size(); i++)
	{
		auto resource = m_resourcemanager->at(i);

		if (resource->name == resource_name)
		{
			auto resource_state = resource->m_state;

			switch (resource_state)
			{
			case ResourceState::Uninitialized:
				return (std::string)_("Uninitialized");
			case ResourceState::Stopped:
				return (std::string)_("Stopped");
			case ResourceState::Stopping:
				return (std::string)_("Stopping");
			case ResourceState::Starting:
				return (std::string)_("Starting");
			case ResourceState::Started:
				return (std::string)_("Started");
			}
		}
	}
}

ResourceImpl* resources::get_resource(std::string name)
{
	for (int i = 0; i < m_resourcemanager->size(); i++)
	{
		auto resource = m_resourcemanager->at(i);

		if (resource->name == name)
			return resource;
	}
}

std::vector<std::string> resources::get_resources()
{
	std::vector<std::string> buf;

	for (auto resource : *m_resourcemanager)
		buf.push_back(resource->name);

	return buf;
}

std::vector<std::pair<std::string, std::string>> resources::get_resource_list()
{
	std::vector<std::pair<std::string, std::string>> buf;

	for (auto resource : *m_resourcemanager)
		buf.push_back({ resource->name, resource->m_rootPath });

	return buf;
}

std::vector<ResourceImpl*>* resources::get_resource_manager()
{
	return m_resourcemanager;
}

std::deque<IScriptRuntime*>* resources::get_runtime_stack()
{
	return ms_runtimeStack;
}

void resources::blacklist(std::string name)
{
	m_blacklistedresources.push_back(name);
}

bool resources::push_runtime()
{
	//if (!ms_runtimeMutex->try_lock())
	//	return false;

	ms_runtimeStack->push_front(m_globalruntime);

	return true;
}

void resources::pop_runtime()
{
	ms_runtimeStack->pop_front();

	//ms_runtimeMutex->unlock();
}

void resources::reset_runtime()
{
	m_globalruntime = 0;
}