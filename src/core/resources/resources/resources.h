#ifndef RESOURCES_H
#define RESOURCES_H

#include <iostream>
#include <vector>
#include <deque>

enum class ResourceState
{
	Uninitialized,
	Stopped,
	Starting,
	Started,
	Stopping
};

class ResourceImpl
{
public:
	char pad_0x0000[0xCC];
	std::string name;
	std::string m_rootPath;
public:
	__int64* m_manager;
public:
	ResourceState m_state;
};

class IScriptRuntime;

namespace resources
{
	bool init(__int32, __int32);
	bool reset();
	bool stop_resources();
	void set_path(std::string resource_name, std::string path);
	bool start_resources();
	void stop_resource(std::string resource_name);
	void start_resource(std::string resource_name);
	std::string get_resource_state(std::string resource_name);
	ResourceImpl* get_resource(std::string name);
	std::vector<std::string> get_resources();
	std::vector<std::pair<std::string, std::string>> get_resource_list();
	std::vector<ResourceImpl*>* get_resource_manager();
	std::deque<IScriptRuntime*>* get_runtime_stack();
	void blacklist(std::string name);
	bool push_runtime();
	void pop_runtime();
	void reset_runtime();
}

#endif