#ifndef EXECUTOR_H
#define EXECUTOR_H

#include <iostream>
#include <Windows.h>
#include <functional>

#include <stdexcept>

extern "C"
{
#include "../../libraries/_lua/_lua.h"
#include "../../libraries/_lua/_lualib.h"
#include "../../libraries/_lua/_lauxlib.h"
#include "../../libraries/_lua/_lapi.h"
}

struct scrObject
{
	const char* data;
	uintptr_t length;
};

struct scrVector
{
	float x;

private:
	uint32_t pad;

public:
	float y;

private:
	uint32_t pad2;

public:
	float z;

private:
	uint32_t pad3;
};

struct scrString
{
	const char* str;
	size_t len;
	uint32_t magic;
};

typedef uint32_t result_t;
class ScriptHost;
class Bookmarker;

class LuaRuntime
{
public:

	LuaRuntime();
	bool RunBookmark(uint64_t bookmark);
	void Run(std::string code);
	void RunInternal(std::string code);
	void RunFile(std::string path);
	auto GetScriptHostWithBookmarks();
	void SetBoundaryRoutine(int routine);
	auto GetBoundaryRoutine();
	void RunCompiled(char* buffer, __int32 size);
	ScriptHost* GetScriptHost();
	result_t TickBookmarks(uint64_t* bookmarks, int numBookmarks);
	void Stop();

private:

	int m_boundaryRoutine = 0;
	bool stopped = false;

	_lua_State* m_state;
	ScriptHost* m_scriptHost;
	Bookmarker* m_bookmarkHost;
	_lua_CFunction m_dbTraceback;
};

enum variable_types
{
	_none,
	_bool,
	_int,
	_float,
	_longlong,
	_string,
	_vector3
};

struct arg
{
	int type;
	__int64 buffer;
	float bufferx, buffery, bufferz;
};

struct native_hook
{
	__int64 hash;
	__int32 ret_type;

	std::function<arg(std::vector<arg>, __int32 ret_type)> cb;

	__int32 arg_type_0;
	__int32 arg_type_1;
	__int32 arg_type_2;
	__int32 arg_type_3;
	__int32 arg_type_4;
	__int32 arg_type_5;
	__int32 arg_type_6;
	__int32 arg_type_7;
	__int32 arg_type_8;
	__int32 arg_type_9;
	__int32 arg_type_10;

	void* original;
};

namespace executor
{
	auto run_bookmarks() -> void;
	auto set_natives(std::string) -> void;
	auto set_json(std::string) -> void;
	auto set_message(std::string) -> void;
	auto set_scheduler(std::string) -> void;
	auto set_deferred(std::string) -> void;

	auto server_event_handler(std::string event, std::string payload) -> int;
	int event_handler(std::string event, std::string payload);

	std::vector<native_hook> get_native_hooks();

	void on_load();
	void init_non_isolated();

	void draw();
}

#endif