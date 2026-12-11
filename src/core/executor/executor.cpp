#include "executor.h"

#include <iostream>
#include <sstream>
#include <ctime>
#include <chrono>
#include <deque>
#include <functional>
#include <optional>


#include "../../invoker/invoker.h"
#include "../resources/resources/resources.h"
#include "../resources/eventlogger/eventlogger.h"
#include "../console/console.h"

#include "../../menu/drawing/drawing.h"

#include "../../utils/Untils.h"
#include "../../misc/xor/xor.h"

enum class LuaMetaFields : uint8_t
{
	PointerValueInt,
	PointerValueFloat,
	PointerValueVector,
	ReturnResultAnyway,
	ResultAsInteger,
	ResultAsLong,
	ResultAsFloat,
	ResultAsString,
	ResultAsVector,
	ResultAsObject,
	AwaitSentinel,
	Max
};

class LuaRuntime;

uint8_t g_metaFields[(size_t)LuaMetaFields::Max];

#define SCRSTRING_MAGIC_BINARY 0xFEED1212
#define _LUA_IF_CONSTEXPR if constexpr
#define FX_SUCCEEDED(x)			(((x) & 0x80000000) == 0)
#define FX_FAILED(x)			(!FX_SUCCEEDED(x))

struct scrVectorLua
{
	alignas(8) float x;
	alignas(8) float y;
	alignas(8) float z;

	scrVectorLua()
		: x(0.f), y(0.f), z(0.f)
	{
	}

	scrVectorLua(float x, float y, float z)
		: x(x), y(y), z(z)
	{
	}
};

struct fxNativeContext
{
	uintptr_t arguments[32];
	int numArguments;
	int numResults;

	uint64_t nativeIdentifier;
};

template<bool IsPtr>
struct alignas(16) fxLuaNativeContext : fxNativeContext
{
	fxLuaNativeContext()
		: fxNativeContext()
	{
		memset(arguments, 0, sizeof(arguments));
		numArguments = 0;
		numResults = 0;
	}
};

#if defined(GTA_FIVE) || defined(IS_RDR3) || defined(GTA_NY)
template<>
struct alignas(16) fxLuaNativeContext<true> : NativeContextRaw
{
	int numArguments;
	alignas(16) uintptr_t arguments[32];

	fxLuaNativeContext()
		: NativeContextRaw(arguments, 0), numArguments(0)
	{
	}
};
#endif

template<bool IsPtr, typename T>
static void fxLuaNativeContext_PushArgument(fxLuaNativeContext<IsPtr>& context, T value)
{
	using TVal = std::decay_t<decltype(value)>;
	const int na = context.numArguments;

	if (context.numArguments >= std::size(context.arguments))
	{
		return;
	}

	_LUA_IF_CONSTEXPR(sizeof(TVal) < sizeof(uintptr_t))
	{
		_LUA_IF_CONSTEXPR(std::is_integral_v<TVal>)
		{
			_LUA_IF_CONSTEXPR(std::is_signed_v<TVal>)
			{
				*reinterpret_cast<uintptr_t*>(&context.arguments[na]) = (uintptr_t)(uint32_t)value;
			}
	else
	{
		*reinterpret_cast<uintptr_t*>(&context.arguments[na]) = (uintptr_t)value;
	}
		}
	else
	{
		*reinterpret_cast<uintptr_t*>(&context.arguments[na]) = *reinterpret_cast<const uint32_t*>(&value);
	}
	}
	else
	{
		*reinterpret_cast<TVal*>(&context.arguments[na]) = value;
	}

	context.numArguments = na + 1;
}

namespace fx
{
	struct PointerFieldEntry
	{
		bool empty;
		uintptr_t value;
		PointerFieldEntry()
			: empty(true), value(0)
		{
		}
	};

	struct PointerField
	{
		PointerFieldEntry data[64];
	};
}

typedef struct alignas(16) fxLuaResult
{
	fx::PointerField* pointerFields;

	int numReturnValues; // return values and their types
	uintptr_t retvals[16];
	LuaMetaFields rettypes[16];
	LuaMetaFields returnValueCoercion; // coercion for the result value
	bool returnResultAnyway; // flag to return a result even if a pointer return value is passed

	fxLuaResult(fx::PointerField* _fields)
		: pointerFields(_fields), numReturnValues(0), returnValueCoercion(LuaMetaFields::Max), returnResultAnyway(false)
	{
		auto* const __restrict rv = retvals;
		for (size_t i = 0; i < std::size(retvals); ++i)
		{
			rv[i] = 0;
		}

		auto* const __restrict rt = rettypes;
		for (size_t i = 0; i < std::size(rettypes); ++i)
		{
			rt[i] = LuaMetaFields::Max;
		}
	}
} fxLuaResult;

template<bool IsPtr>
static int fxLuaNativeContext_PushPointer(_lua_State* L, fxLuaNativeContext<IsPtr>& context, fxLuaResult& result, LuaMetaFields metaField)
{
	if (result.numReturnValues >= std::size(result.retvals))
	{
		_lua_pushliteral(L, "too many return value arguments");
		return _lua_error(L);
	}

	// push the offset and set the type
	fxLuaNativeContext_PushArgument(context, &result.retvals[result.numReturnValues]);
	result.rettypes[result.numReturnValues] = metaField;

	// increment the counter
	if (metaField == LuaMetaFields::PointerValueVector)
		result.numReturnValues += 3;
	else
		result.numReturnValues += 1;

	return 1;
}

template<bool IsPtr>
static int fxLuaNativeContext_PushTable(_lua_State* L, int idx, fxLuaNativeContext<IsPtr>& context, fxLuaResult& result)
{
	const int t_idx = _lua_absindex(L, idx);
	_luaL_checkstack(L, 2, _("table arguments"));
	_lua_pushliteral(L, "__data");

	// get the type and decide what to do based on it
	auto validType = [](int t)
		{
#if _LUA_VERSION_NUM == 504
			return t == _LUA_TBOOLEAN || t == _LUA_TNUMBER || t == _LUA_TSTRING || t == _LUA_TVECTOR;
#else
			return t == _LUA_TBOOLEAN || t == _LUA_TNUMBER || t == _LUA_TSTRING || t == _LUA_TVECTOR2 || t == _LUA_TVECTOR3 || t == _LUA_TVECTOR4 || t == _LUA_TQUAT;
#endif
		};

	if (validType(_lua_rawget(L, t_idx))) // Account for pushstring if idx < 0
	{
		Lua_PushContextArgument(L, -1, context, result);
		_lua_pop(L, 1);
	}
	else
	{
		_lua_pop(L, 1); // [...]
		if (_luaL_getmetafield(L, idx, _("__data")) == _LUA_TFUNCTION) // [..., metafield]
		{
			// The __data function can only allow one return value (no _LUA_MULTRET)
			// to avoid additional implicitly expanded types during native execution.
			_lua_pushvalue(L, t_idx); // [..., function, argument]
			_lua_call(L, 1, 1); // [..., value]
		}

		if (validType(_lua_type(L, -1)))
		{
			Lua_PushContextArgument(L, -1, context, result);
			_lua_pop(L, 1); // [...]
		}
		else
		{
			_lua_pop(L, 1);
			_lua_pushliteral(L, "Invalid Lua type in __data");
			return _lua_error(L);
		}
	}
	return 1;
}

template<bool IsPtr>
static void fxLuaNativeContext_PushUserdata(_lua_State* L, fxLuaNativeContext<IsPtr>& context, fxLuaResult& result, uint8_t* ptr)
{
	// if the pointer is a metafield
	if (ptr >= g_metaFields && ptr < &g_metaFields[(int)LuaMetaFields::Max])
	{
		LuaMetaFields metaField = static_cast<LuaMetaFields>(ptr - g_metaFields);

		// switch on the metafield
		switch (metaField)
		{
		case LuaMetaFields::PointerValueInt:
		case LuaMetaFields::PointerValueFloat:
		case LuaMetaFields::PointerValueVector:
		{
			result.retvals[result.numReturnValues] = 0;

			if (metaField == LuaMetaFields::PointerValueVector)
			{
				result.retvals[result.numReturnValues + 1] = 0;
				result.retvals[result.numReturnValues + 2] = 0;
			}

			fxLuaNativeContext_PushPointer(L, context, result, metaField);
			break;
		}
		case LuaMetaFields::ReturnResultAnyway:
			result.returnResultAnyway = true;
			break;
		case LuaMetaFields::ResultAsInteger:
		case LuaMetaFields::ResultAsLong:
		case LuaMetaFields::ResultAsString:
		case LuaMetaFields::ResultAsFloat:
		case LuaMetaFields::ResultAsVector:
		case LuaMetaFields::ResultAsObject:
			result.returnResultAnyway = true;
			result.returnValueCoercion = metaField;
			break;
		default:
			break;
		}
	}
	// or if the pointer is a runtime pointer field
	else if (ptr >= reinterpret_cast<uint8_t*>(result.pointerFields) && ptr < (reinterpret_cast<uint8_t*>(result.pointerFields) + (sizeof(fx::PointerField) * 2)))
	{
		// guess the type based on the pointer field type
		const intptr_t ptrField = ptr - reinterpret_cast<uint8_t*>(result.pointerFields);
		const LuaMetaFields metaField = static_cast<LuaMetaFields>(ptrField / sizeof(fx::PointerField));

		if (metaField == LuaMetaFields::PointerValueInt || metaField == LuaMetaFields::PointerValueFloat)
		{
			auto ptrFieldEntry = reinterpret_cast<fx::PointerFieldEntry*>(ptr);

			result.retvals[result.numReturnValues] = ptrFieldEntry->value;
			ptrFieldEntry->empty = true;

			fxLuaNativeContext_PushPointer(L, context, result, metaField);
		}
	}
	else
	{
		// @TODO: Throw an error?
		fxLuaNativeContext_PushArgument(context, ptr);
	}
}

#define _LUA_VALUE(L, I) _lua_getvalue((L), (I))

template<bool IsPtr>
static int Lua_PushContextArgument(_lua_State* L, int idx, fxLuaNativeContext<IsPtr>& context, fxLuaResult& result)
{
	const _TValue value = _LUA_VALUE(L, idx);
	int type = _lua_valuetype(L, value);

	switch (type)
	{
	case _LUA_TNIL:
	{
		fxLuaNativeContext_PushArgument(context, 0);
		break;
	}
	case _LUA_TNUMBER:
	{
		if (_lua_valueisinteger(L, value))
		{
			fxLuaNativeContext_PushArgument(context, _lua_valuetointeger(L, value));
		}
		else if (_lua_valueisfloat(L, value))
		{
			fxLuaNativeContext_PushArgument(context, static_cast<float>(_lua_valuetonumber(L, value)));
		}
		break;
	}
	case _LUA_TBOOLEAN:
	{
		fxLuaNativeContext_PushArgument(context, _lua_valuetoboolean(L, value));
		break;
	}
	case _LUA_TTABLE:
	{
		fxLuaNativeContext_PushTable(L, idx, context, result);
		break;
	}
	case _LUA_TSTRING:
	{
		fxLuaNativeContext_PushArgument(context, _lua_valuetostring(L, value));
		break;
	}
	case _LUA_TVECTOR2:
	{
		auto f4 = _lua_valuetofloat4(L, value);

		fxLuaNativeContext_PushArgument(context, f4.x);
		fxLuaNativeContext_PushArgument(context, f4.y);

		break;
	}
	case _LUA_TVECTOR3:
	{
		auto f4 = _lua_valuetofloat4(L, value);

		fxLuaNativeContext_PushArgument(context, f4.x);
		fxLuaNativeContext_PushArgument(context, f4.y);
		fxLuaNativeContext_PushArgument(context, f4.z);

		break;
	}
	case _LUA_TVECTOR4:
	case _LUA_TQUAT:
	{
		auto f4 = _lua_valuetofloat4(L, value);

		fxLuaNativeContext_PushArgument(context, f4.x);
		fxLuaNativeContext_PushArgument(context, f4.y);
		fxLuaNativeContext_PushArgument(context, f4.z);
		fxLuaNativeContext_PushArgument(context, f4.w);

		break;
	}
	case _LUA_TLIGHTUSERDATA:
	{
		uint8_t* ptr = reinterpret_cast<uint8_t*>(_lua_valuetolightuserdata(L, &value));
		fxLuaNativeContext_PushUserdata(L, context, result, ptr);
		break;
	}
	default:
	{
		return _luaL_error(L, _("Invalid Lua type: %s"), _lua_typename(L, type));
	}
	}
	return 1;
}


fx::PointerField m_pointerFields[3];

static int _lua_InvokeNative(_lua_State* L);

static int Lua_InvokeNative(_lua_State* L)
{
	return _lua_InvokeNative(L);
}

static int _lua_InvokeNative(_lua_State* L)
{
	uint64_t hash;
	uint64_t origHash;

	origHash = hash = _lua_tointeger(L, 1);

	if (origHash == 0xD24D37CC275948CC)
	{
		if (_lua_isnil(L, 2) || _lua_type(L, 2) == _LUA_TNUMBER)
		{
			_lua_pushinteger(L, 0);

			return 1;
		}

		const char* str = _luaL_checkstring(L, 2);
		_lua_pushinteger(L, static_cast<_lua_Integer>(static_cast<int32_t>(HashString(str))));

		return 1;
	}

	fxLuaNativeContext<false> context;
	fxLuaResult result(m_pointerFields);

	context.nativeIdentifier = (uint64_t)hash;

	const int numArgs = _lua_gettop(L);
	for (int arg = 2; arg <= numArgs; arg++)
	{
		if (!Lua_PushContextArgument(L, arg, context, result))
		{
			return _luaL_error(L, _("Unexpected context result"));
		}
	}

	ScriptContextRaw contex(context.arguments, context.numArguments);

	NativeContextRaw scriptContext(contex.GetArgumentBuffer(), contex.GetArgumentCount());


	invoker::invoke_native(&scriptContext, hash);
	/*if (!invoker::invoke_native(&scriptContext, hash))
	{
		char str[256];

		sprintf(str, _("[core]: execution of native failed: 0x%llx\n"), origHash);

		//Console::get()->add_log(str);

		_lua_pushstring(L, _("Execution of native %016llx in script host failed: %s"));
		_lua_error(L);
	}*/

	int numResults = 0;

	// if no other result was requested, or we need to return the result anyway, push the result
	if (result.numReturnValues == 0 || result.returnResultAnyway)
	{
		// increment the result count
		numResults++;

		// handle the type coercion
		switch (result.returnValueCoercion)
		{
		case LuaMetaFields::ResultAsString:
		{

			auto strString = scriptContext.GetArgument<scrString>(0);

			//auto strString = reinterpret_cast<scrString*>(&context.arguments[0]);

			if (strString.magic == SCRSTRING_MAGIC_BINARY)
			{
				_lua_pushlstring(L, strString.str, strString.len);
			}
			else if (strString.str)
			{
				_lua_pushstring(L, strString.str);
			}
			else
			{
				_lua_pushnil(L);
			}

			break;
		}
		case LuaMetaFields::ResultAsFloat:
		{

			_lua_pushnumber(L, scriptContext.GetArgument<float>(0));
			break;
		}
		case LuaMetaFields::ResultAsVector:
		{
			const scrVector& vector = scriptContext.GetArgument<scrVector>(0);
#if _LUA_VERSION_NUM == 504
			glm_pushvec3(L, glm::vec<3, glm_Float>(vector.x, vector.y, vector.z));
#else
			_lua_pushvector3(L, vector.x, vector.y, vector.z);
#endif
			break;
		}
		case LuaMetaFields::ResultAsObject:
		{
			scrObject object = scriptContext.GetArgument<scrObject>(0);
			_lua_pushlstring(L, object.data, object.length);
			break;
		}
		case LuaMetaFields::ResultAsInteger:
		{

			_lua_pushinteger(L, scriptContext.GetArgument<int32_t>(0));
			break;
		}
		case LuaMetaFields::ResultAsLong:
		{
			_lua_pushinteger(L, scriptContext.GetArgument<int64_t>(0));
			break;
		}
		default:
		{
			const int32_t integer = scriptContext.GetArgument<int32_t>(0);

			if ((integer & 0xFFFFFFFF) == 0)
			{
				_lua_pushboolean(L, false);
			}
			else
			{
				_lua_pushinteger(L, integer);
			}
			break;
		}
		}
	}

	// loop over the return value pointers
	{
		int i = 0;

		while (i < result.numReturnValues)
		{
			switch (result.rettypes[i])
			{
			case LuaMetaFields::PointerValueInt:
			{
				_lua_pushinteger(L, *reinterpret_cast<int32_t*>(&result.retvals[i]));
				i++;
				break;
			}
			case LuaMetaFields::PointerValueFloat:
			{
				_lua_pushnumber(L, *reinterpret_cast<float*>(&result.retvals[i]));
				i++;
				break;
			}
			case LuaMetaFields::PointerValueVector:
			{
				const scrVector& vector = *reinterpret_cast<scrVector*>(&result.retvals[i]);
				_lua_pushvector3(L, vector.x, vector.y, vector.z);
				i += 3;
				break;
			}
			default:
				break;
			}

			numResults++;
		}
	}

	// and return with the 'desired' amount of results
	return numResults;
}
template<LuaMetaFields MetaField>
static int Lua_GetPointerField(_lua_State* L)
{
	auto pointerFields = m_pointerFields;
	auto pointerFieldStart = &pointerFields[(int)MetaField];

	static uintptr_t dummyOut;
	fx::PointerFieldEntry* pointerField = nullptr;

	for (int i = 0; i < _countof(pointerFieldStart->data); i++)
	{
		if (pointerFieldStart->data[i].empty)
		{
			pointerField = &pointerFieldStart->data[i];
			pointerField->empty = false;

			// to prevent accidental passing of arguments like _r, we check if this is a userdata
			const int type = _lua_type(L, 1);
			if (type == _LUA_TNIL || type == _LUA_TLIGHTUSERDATA || type == _LUA_TUSERDATA)
			{
				pointerField->value = 0;
			}
			else if (MetaField == LuaMetaFields::PointerValueFloat)
			{
				float value = static_cast<float>(_luaL_checknumber(L, 1));

				pointerField->value = *reinterpret_cast<uint32_t*>(&value);
			}
			else if (MetaField == LuaMetaFields::PointerValueInt)
			{
				intptr_t value = _luaL_checkinteger(L, 1);

				pointerField->value = value;
			}

			break;
		}
	}

	_lua_pushlightuserdata(L, (pointerField) ? static_cast<void*>(pointerField) : &dummyOut);
	return 1;
}

LuaRuntime* currentRuntime;

result_t TickBookmarks(uint64_t* bookmarks, int numBookmarks);

_lua_State* current_state;
bool g_hadProfiler;


std::deque<_lua_State*> m_runningThreads;

struct LuaBoundary
{
	_lua_Integer hint;
	_lua_State* thread;
};

using Boundary = std::vector<uint8_t>;
using BoundaryPair = std::pair<std::optional<Boundary>, std::optional<Boundary>>;

static std::deque<BoundaryPair> ms_boundaryStack;

inline std::chrono::microseconds usec()
{
	return std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::high_resolution_clock::now().time_since_epoch());
}

#include <list>

class Bookmarker;

struct Bookmark
{
	std::chrono::microseconds deadline;
	Bookmarker* scRT;
	LuaRuntime* resource;
	uint64_t bookmark;
};

static struct
{
	std::list<Bookmark> list;
	std::list<Bookmark> newList;
	std::list<Bookmarker*> removeList;

	bool executing = false;
} bookmarkRefs;

static void QueueBookmark(LuaRuntime* resource, Bookmarker* scRT, uint64_t bookmark, std::chrono::microseconds deadline)
{
	bookmarkRefs.newList.push_back(Bookmark{ deadline, scRT, resource, bookmark });
}

static void DoRemoveBookmarks(Bookmarker* scRT)
{
	for (auto list : { &bookmarkRefs.list, &bookmarkRefs.newList })
	{
		for (auto it = list->begin(); it != list->end();)
		{
			if (it->scRT == scRT)
			{
				it = list->erase(it);
			}
			else
			{
				++it;
			}
		}
	}
}

static void RemoveBookmarks(Bookmarker* scRT)
{
	if (bookmarkRefs.executing)
	{
		bookmarkRefs.removeList.push_back(scRT);
		return;
	}

	DoRemoveBookmarks(scRT);
}

class Bookmarker
{
public:
	result_t ScheduleBookmark(LuaRuntime* resource, Bookmarker* scRT, uint64_t bookmark, int64_t deadline)
	{
		auto newDeadline = std::chrono::microseconds{
			deadline
		};

		if (deadline < 0)
		{
			newDeadline = usec() + std::chrono::milliseconds{ -deadline };
		}

		QueueBookmark(resource, scRT, bookmark, newDeadline);

		return 1;
	}

	result_t RemoveBookmarks(Bookmarker* scRT)
	{
		::RemoveBookmarks(scRT);
		return 1;
	}

};

class ScriptHost
{
public:
	result_t SubmitBoundaryStart(char* boundaryData, int boundarySize)
	{
		if (!ms_boundaryStack.empty())
		{
			ms_boundaryStack.front().first = Boundary{ (uint8_t*)boundaryData, (uint8_t*)boundaryData + boundarySize };
		}

		return 1;
	}

	result_t SubmitBoundaryEnd(char* boundaryData, int boundarySize)
	{
		if (!ms_boundaryStack.empty())
		{
			if (boundaryData)
			{
				ms_boundaryStack.front().second = Boundary{ (uint8_t*)boundaryData, (uint8_t*)boundaryData + boundarySize };
			}
			else
			{
				ms_boundaryStack.front().second = {};
			}
		}

		return 1;
	}

};

static int Lua_SubmitBoundaryStart(_lua_State* L);
static int Lua_SubmitBoundaryEnd(_lua_State* L);
static int Lua_SetBoundaryRoutine(_lua_State* L);

template<LuaMetaFields metaField>
static int Lua_GetMetaField(_lua_State* L)
{
	_lua_pushlightuserdata(L, &g_metaFields[(int)metaField]);

	return 1;
}

int Lua_Wait(_lua_State* L)
{
	// push argument 1
	_lua_pushvalue(L, 1);

	// yield with argument
	_lua_yield(L, 1);

	// no return values
	return 0;
}

static int Lua_CreateThreadInternal(_lua_State* L, bool now, int timeout, int funcArg = 1);

static int Lua_CreateThread(_lua_State* L)
{
	return Lua_CreateThreadInternal(L, false, 0);
}

static int Lua_CanonicalizeRef(_lua_State* L)
{
	_lua_pop(L, 1);

	return 0;
}
static int Lua_CreateThreadNow(_lua_State* L)
{
	return Lua_CreateThreadInternal(L, true, 0);
}

static int Lua_SetTimeout(_lua_State* L)
{
	auto timeout = (int)_luaL_checknumber(L, 1);
	return Lua_CreateThreadInternal(L, false, timeout, 2);
}

/*
static const struct _luaL_Reg g_citizenLib[] = {

	{ "SetBoundaryRoutine", Lua_SetBoundaryRoutine },
	//{ "SetTickRoutine", Lua_SetTickRoutine },
	//{ "SetEventRoutine", Lua_SetEventRoutine },
	//{ "Trace", Lua_Trace },

	{ "CreateThread", Lua_CreateThread },
	{ "CreateThreadNow", Lua_CreateThreadNow },
	{ "Wait", Lua_Wait },
	{ "SetTimeout", Lua_SetTimeout },

	{ "InvokeNative", Lua_InvokeNative },

	//{ "LoadNative", Lua_LoadNative },
	/* ref things
	/{ "SetCallRefRoutine", Lua_SetCallRefRoutine },
	{ "SetDeleteRefRoutine", Lua_SetDeleteRefRoutine },
	{ "SetDuplicateRefRoutine", Lua_SetDuplicateRefRoutine },
	{ "CanonicalizeRef", Lua_CanonicalizeRef },
	{ "InvokeFunctionReference", Lua_InvokeFunctionReference },
	// boundary
	{ "SubmitBoundaryStart", Lua_SubmitBoundaryStart },
	{ "SubmitBoundaryEnd", Lua_SubmitBoundaryEnd },
	/{ "SetStackTraceRoutine", Lua_SetStackTraceRoutine },
	// metafields
	{ "PointerValueIntInitialized", Lua_GetPointerField<LuaMetaFields::PointerValueInt> },
	{ "PointerValueFloatInitialized", Lua_GetPointerField<LuaMetaFields::PointerValueFloat> },
	{ "PointerValueInt", Lua_GetMetaField<LuaMetaFields::PointerValueInt> },
	{ "PointerValueFloat", Lua_GetMetaField<LuaMetaFields::PointerValueFloat> },
	{ "PointerValueVector", Lua_GetMetaField<LuaMetaFields::PointerValueVector> },
	{ "ReturnResultAnyway", Lua_GetMetaField<LuaMetaFields::ReturnResultAnyway> },
	{ "ResultAsInteger", Lua_GetMetaField<LuaMetaFields::ResultAsInteger> },
	{ "ResultAsLong", Lua_GetMetaField<LuaMetaFields::ResultAsLong> },
	{ "ResultAsFloat", Lua_GetMetaField<LuaMetaFields::ResultAsFloat> },
	{ "ResultAsString", Lua_GetMetaField<LuaMetaFields::ResultAsString> },
	{ "ResultAsVector", Lua_GetMetaField<LuaMetaFields::ResultAsVector> },
	{ "ResultAsObject", Lua_GetMetaField<LuaMetaFields::ResultAsObject> },
	{ "AwaitSentinel", Lua_GetMetaField<LuaMetaFields::AwaitSentinel> },
	{ nullptr, nullptr }
};*/

#include "../../misc/lazy_importer/lazy_importer.h"

static int Lua_GetTickCount(_lua_State* L)
{
	_lua_pushinteger(L, IMPORT(GetTickCount64)());

	return 01;
}

static int Lua_SendNetEvent(_lua_State* L)
{
	const char* eventName = _lua_tostring(L, 1); /* get result */
	const char* payload = _lua_tostring(L, 2); /* get result */

	//Net::get()->SendNetEvent(eventName, payload);

	_lua_pop(L, 1); /* pop result */

	return 0;
}

static int Lua_EnableNetEventBypass(_lua_State* L)
{
	//NetEventBypass::get()->get_core()->OneSyncEnabled = 0;

	_lua_pop(L, 1); /* pop result */

	return 0;
}

static int Lua_DisableNetEventBypass(_lua_State* L)
{
	//NetEventBypass::get()->get_core()->OneSyncEnabled = 1;

	_lua_pop(L, 1); /* pop result */

	return 0;
}

#include "../non_isolated/non_isolated.h"

static int Lua_RunLua(_lua_State* L)
{
	const char* resource = _lua_tostring(L, 1);
	const char* code = _lua_tostring(L, 2);

	non_isolated::run_code(resource, code);

	_lua_pop(L, 1); /* pop result */

	return 0;
}

static int Lua_RunLuaAll(_lua_State* L)
{
	const char* code = _lua_tostring(L, 1);

	non_isolated::run_all(code);

	_lua_pop(L, 1); /* pop result */

	return 0;
}

static int Lua_BreakNative(_lua_State* L)
{
	uint64_t hash = _lua_tointeger(L, 1);

	invoker::break_native(hash);

	_lua_pop(L, 1); /* pop result */

	return 0;
}

static int Lua_FixNative(_lua_State* L)
{
	uint64_t hash;
	uint64_t origHash;

	origHash = hash = _lua_tointeger(L, 1);

	invoker::fix_native(hash);

	_lua_pop(L, 1); /* pop result */

	return 0;
}

static int Lua_DrawRect(_lua_State* L)
{
	drawing::draw_rect(_lua_tonumber(L, 1), _lua_tonumber(L, 2), _lua_tonumber(L, 3), _lua_tonumber(L, 4), _lua_tointeger(L, 5), _lua_tointeger(L, 6), _lua_tointeger(L, 7), _lua_tointeger(L, 8), _lua_toboolean(L, 9), _lua_tonumber(L, 10), _lua_tonumber(L, 11), _lua_toboolean(L, 12), _lua_tointeger(L, 13));

	_lua_pop(L, 1);

	return 0;
}

static int Lua_DrawLine(_lua_State* L)
{
	drawing::draw_line(_lua_tonumber(L, 1), _lua_tonumber(L, 2), _lua_tonumber(L, 3), _lua_tonumber(L, 4), _lua_tointeger(L, 5), _lua_tointeger(L, 6), _lua_tointeger(L, 7), _lua_tointeger(L, 8), _lua_tointeger(L, 9), _lua_toboolean(L, 10));

	_lua_pop(L, 1);

	return 0;
}

static int Lua_DrawText(_lua_State* L)
{
	const char* text = _lua_tostring(L, 1);

	std::string text_str(text);

	drawing::draw_text(text_str, _lua_tonumber(L, 2), _lua_tonumber(L, 3), _lua_tonumber(L, 4), _lua_tointeger(L, 5), _lua_tointeger(L, 6), _lua_tointeger(L, 7), _lua_tointeger(L, 8), _lua_toboolean(L, 9), _lua_toboolean(L, 10), _lua_toboolean(L, 11), _lua_toboolean(L, 12), _lua_tointeger(L, 13));

	_lua_pop(L, 1);

	return 0;
}

static int Lua_DrawCircle(_lua_State* L)
{
	drawing::draw_circle(_lua_tonumber(L, 1), _lua_tonumber(L, 2), _lua_tointeger(L, 3), _lua_tointeger(L, 4), _lua_tointeger(L, 5), _lua_tointeger(L, 6), _lua_tointeger(L, 7), _lua_tointeger(L, 8), _lua_toboolean(L, 9), _lua_tonumber(L, 10), _lua_toboolean(L, 11));

	_lua_pop(L, 1);

	return 0;
}

static int Lua_DrawCursor(_lua_State* L)
{
	drawing::draw_cursor(0);

	_lua_pop(L, 1);

	return 0;
}

static int Lua_LoadFont(_lua_State* L)
{
	_lua_pushinteger(L, drawing::load_font(_lua_tostring(L, 1), _lua_tointeger(L, 2), _lua_tonumber(L, 3)));

	return 1;
}

static int Lua_DrawImage(_lua_State* L)
{
	drawing::draw_image(_lua_tointeger(L, 1), _lua_tonumber(L, 2), _lua_tonumber(L, 3), _lua_tonumber(L, 4), _lua_tonumber(L, 5));

	_lua_pop(L, 1);

	return 0;
}

static int Lua_LoadImage(_lua_State* L)
{
	_lua_pushinteger(L, drawing::load_image(_lua_tostring(L, 1)));

	return 1;
}
std::function<void(std::string, std::string)> server_event_routine;
std::string server_event_routine_global_name;

std::function<void(std::string, std::string)> event_routine;
std::string event_routine_global_name;

int executor::server_event_handler(std::string event, std::string payload)
{
	if (server_event_routine)
	{
		if (resources::push_runtime())
		{
			server_event_routine(event, payload);

			resources::pop_runtime();
		}
	}

	return 0;
}

int executor::event_handler(std::string event, std::string payload)
{
	if (event_routine)
	{
		if (resources::push_runtime())
		{
			event_routine(event, payload);

			resources::pop_runtime();
		}
	}

	return 0;
}

static int Lua_SetTriggerEventHandler(_lua_State* L)
{
	int ref = _luaL_ref(L, _LUA_REGISTRYINDEX);

	event_routine = [=](std::string name, std::string payload)
		{
			_lua_rawgeti(L, _LUA_REGISTRYINDEX, ref);

			_lua_pushstring(L, name.c_str());
			_lua_pushstring(L, payload.c_str());

			if (_lua_pcall(L, 2, 0, 0) != 0)
				console::log((std::string)_("[core]: Couldn't run code: ") + (std::string)_luaL_checkstring(L, -1), 255, 0, 0);

			_lua_pop(L, 1);
		};

	_lua_pop(L, 1);

	return 0;
}

static int Lua_SetTriggerServerEventHandler(_lua_State* L)
{
	int ref = _luaL_ref(L, _LUA_REGISTRYINDEX);

	server_event_routine = [=](std::string name, std::string payload)
		{
			_lua_rawgeti(L, _LUA_REGISTRYINDEX, ref);

			_lua_pushstring(L, name.c_str());
			_lua_pushstring(L, payload.c_str());

			if (_lua_pcall(L, 2, 0, 0) != 0)
				console::log((std::string)_("[core]: Couldn't run code: ") + (std::string)_luaL_checkstring(L, -1), 255, 0, 0);

			_lua_pop(L, 1);
		};

	_lua_pop(L, 1);

	return 0;
}

#include "../../misc/memory/memory.h"

std::vector<native_hook> native_hooks;

std::vector<native_hook> executor::get_native_hooks()
{
	return native_hooks;
}

arg get_arg(scrNativeCallContext* cxt, int type, int i)
{
	arg ret;

	ret.type = type;

	switch (ret.type)
	{
	case _bool:
		*(bool*)&ret.buffer = cxt->GetArgument<bool>(i);
		break;
	case _int:
		*(int*)&ret.buffer = cxt->GetArgument<int>(i);
		break;
	case _float:
		*(float*)&ret.buffer = cxt->GetArgument<float>(i);
		break;
	case _longlong:
		*(__int64*)&ret.buffer = cxt->GetArgument<__int64>(i);
		break;
	case _string:
		ret.buffer = (__int64)cxt->GetArgument<char*>(i);
		break;
	case _vector3:
	{
		scrVector buffer = cxt->GetArgument<scrVector>(i);

		ret.bufferx = buffer.x;
		ret.buffery = buffer.y;
		ret.bufferz = buffer.z;
	}
	break;
	}

	return ret;
}

__int64 native_hook_manager(scrNativeCallContext* cxt, __int64 hash)
{
	for (auto hook : native_hooks)
	{
		if (hook.hash == hash)
		{
			std::vector<arg> args;

			if (hook.arg_type_0 != _none)
				args.push_back(get_arg(cxt, hook.arg_type_0, 0));

			if (hook.arg_type_1 != _none)
				args.push_back(get_arg(cxt, hook.arg_type_1, 1));

			if (hook.arg_type_2 != _none)
				args.push_back(get_arg(cxt, hook.arg_type_2, 2));

			if (hook.arg_type_3 != _none)
				args.push_back(get_arg(cxt, hook.arg_type_3, 3));

			if (hook.arg_type_4 != _none)
				args.push_back(get_arg(cxt, hook.arg_type_4, 4));

			if (hook.arg_type_5 != _none)
				args.push_back(get_arg(cxt, hook.arg_type_5, 5));

			if (hook.arg_type_6 != _none)
				args.push_back(get_arg(cxt, hook.arg_type_6, 6));

			if (hook.arg_type_7 != _none)
				args.push_back(get_arg(cxt, hook.arg_type_7, 7));

			if (hook.arg_type_8 != _none)
				args.push_back(get_arg(cxt, hook.arg_type_8, 8));

			if (hook.arg_type_9 != _none)
				args.push_back(get_arg(cxt, hook.arg_type_9, 9));

			if (hook.arg_type_10 != _none)
				args.push_back(get_arg(cxt, hook.arg_type_10, 10));

			auto ret = hook.cb(args, hook.ret_type);

			switch (ret.type)
			{
			case _bool:
				cxt->SetResult<bool>(0, *(bool*)&ret.buffer);
				break;
			case _int:
				cxt->SetResult<int>(0, *(int*)&ret.buffer);
				break;
			case _float:
				cxt->SetResult<float>(0, *(float*)&ret.buffer);
				break;
			case _longlong:
				cxt->SetResult<__int64>(0, *(__int64*)&ret.buffer);
				break;
			case _string:
				cxt->SetResult<char*>(0, (char*)ret.buffer);
				break;
			case _vector3:
				scrVector vector;

				vector.x = ret.bufferx;
				vector.y = ret.buffery;
				vector.z = ret.bufferz;

				cxt->SetResult<scrVector>(0, vector);

				break;
			}
		}
	}

	return 0;
}

#include "../../misc/lazy_importer/lazy_importer.h"

static int Lua_HookNative(_lua_State* L)
{
	if (!invoker::get_hook_enabled())
	{
		console::log((std::string)_("[core]: Safe mode is enabled some features wont work!"), 255, 0, 0);

		_lua_pop(L, 1);

		return 0;
	}

	int ref = _luaL_ref(L, _LUA_REGISTRYINDEX);

	native_hook hook;

	hook.cb = [=](std::vector<arg> args, __int32 ret_type) -> arg
		{
			_lua_rawgeti(L, _LUA_REGISTRYINDEX, ref);

			for (int i = 0; i < args.size(); i++)
			{
				arg _arg = args.at(i);

				switch (_arg.type)
				{
				case _bool:
					_lua_pushboolean(L, *(bool*)&_arg.buffer);
					break;
				case _int:
					_lua_pushinteger(L, *(int*)&_arg.buffer);
					break;
				case _float:
					_lua_pushnumber(L, *(float*)&_arg.buffer);
					break;
				case _longlong:
					_lua_pushinteger(L, *(__int64*)&_arg.buffer);
					break;
				case _string:
					_lua_pushstring(L, (char*)_arg.buffer);
					break;
				case _vector3:
					_lua_pushvector4(L, _arg.bufferx, _arg.buffery, _arg.bufferz, 0);
					break;
				}
			}

			arg ret;

			ret.type = ret_type;

			if (ret_type != _none)
			{
				if (_lua_pcall(L, args.size(), 1, 0) != 0)
					console::log((std::string)_("[core]: Couldn't run code: ") + (std::string)_luaL_checkstring(L, -1), 255, 0, 0);

				switch (ret_type)
				{
				case _bool:
					*(bool*)&ret.buffer = _lua_toboolean(L, -1);
					break;
				case _int:
					*(int*)&ret.buffer = _lua_tointeger(L, -1);
					break;
				case _float:
					*(float*)&ret.buffer = _lua_tonumber(L, -1);
					break;
				case _longlong:
					ret.buffer = _lua_tointeger(L, -1);
					break;
				case _string:
					ret.buffer = (__int64)_lua_tostring(L, -1);
					break;
				case _vector3:
					auto value = _lua_valuetofloat4(L, _lua_getvalue(L, -1));

					ret.bufferx = value.x;
					ret.buffery = value.y;
					ret.bufferz = value.z;
					break;
				}
			}
			else
				if (_lua_pcall(L, args.size(), 0, 0) != 0)
					console::log((std::string)_("[core]: Couldn't run code: ") + (std::string)_luaL_checkstring(L, -1), 255, 0, 0);

			_lua_pop(L, 1);

			return ret;
		};

	__int64 hash = _lua_tointeger(L, 1);

	char shellcode[] = { 0x48, 0xBA, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x48, 0xB8, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0xFF, 0xE0, 0xC3 };

	*(__int64*)&shellcode[2] = hash;
	*(__int64*)&shellcode[12] = (__int64)native_hook_manager;

	__int64 alloc = (__int64)IMPORT(VirtualAlloc)((LPVOID)0, sizeof shellcode, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE);

	memory::_memcpy((uint8_t*)alloc, (uint8_t*)shellcode, sizeof shellcode);

	hook.hash = hash;
	hook.ret_type = _lua_tointeger(L, 2);

	hook.arg_type_0 = _lua_tointeger(L, 3);
	hook.arg_type_1 = _lua_tointeger(L, 4);
	hook.arg_type_2 = _lua_tointeger(L, 5);
	hook.arg_type_3 = _lua_tointeger(L, 6);
	hook.arg_type_4 = _lua_tointeger(L, 7);
	hook.arg_type_5 = _lua_tointeger(L, 8);
	hook.arg_type_6 = _lua_tointeger(L, 9);
	hook.arg_type_7 = _lua_tointeger(L, 10);
	hook.arg_type_8 = _lua_tointeger(L, 11);
	hook.arg_type_9 = _lua_tointeger(L, 12);
	hook.arg_type_10 = _lua_tointeger(L, 13);

	hook.original = (void*)invoker::hook_native((uint64_t)hook.hash, (NativeHandler)alloc);

	native_hooks.push_back(hook);

	_lua_pop(L, 1);

	return 0;
}

static size_t get_write_function(void* data, size_t size, size_t nmemb, void* userp)
{
	size_t realsize = size * nmemb;

	std::string* str = static_cast<std::string*>(userp);

	str->append(static_cast<char*>(data), realsize);

	return realsize;
}

/*

std::pair<int, std::string> get_request_(std::string url)
{
	auto curl = curl_easy_init();

	if (curl)
	{
		curl_global_init(CURL_GLOBAL_DEFAULT);

		auto curl = curl_easy_init();

		if (curl)
		{
			curl_easy_setopt(curl, CURLOPT_URL, url.c_str());
			curl_easy_setopt(curl, CURLOPT_NOPROGRESS, 1L);
			curl_easy_setopt(curl, CURLOPT_MAXREDIRS, 50L);
			curl_easy_setopt(curl, CURLOPT_TCP_KEEPALIVE, 1L);
			curl_easy_setopt(curl, CURLOPT_SSLVERSION, CURL_SSLVERSION_TLSv1_3);

			std::string response_string;
			std::string header_string;

			curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, get_write_function);
			curl_easy_setopt(curl, CURLOPT_WRITEDATA, &response_string);
			curl_easy_setopt(curl, CURLOPT_HEADERDATA, &header_string);

			auto res = curl_easy_perform(curl);

			long http_code = 0;

			curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &http_code);

			curl_easy_cleanup(curl);
			curl_global_cleanup();

			curl = NULL;

			return { http_code, response_string };
		}
	}
}

std::pair<int, std::string> post_request_(std::string url, std::string body)
{
	auto curl = curl_easy_init();

	if (curl)
	{
		curl_global_init(CURL_GLOBAL_DEFAULT);

		auto curl = curl_easy_init();

		if (curl)
		{
			curl_easy_setopt(curl, CURLOPT_URL, url.c_str());
			curl_easy_setopt(curl, CURLOPT_POSTFIELDS, body.c_str());
			curl_easy_setopt(curl, CURLOPT_POSTFIELDSIZE, body.length());
			curl_easy_setopt(curl, CURLOPT_NOPROGRESS, 1L);
			curl_easy_setopt(curl, CURLOPT_MAXREDIRS, 50L);
			curl_easy_setopt(curl, CURLOPT_TCP_KEEPALIVE, 1L);
			curl_easy_setopt(curl, CURLOPT_SSLVERSION, CURL_SSLVERSION_TLSv1_3);
			curl_easy_setopt(curl, CURLOPT_POST, 1);
			curl_easy_setopt(curl, CURLOPT_CUSTOMREQUEST, _("POST"));

			std::string response_string;
			std::string header_string;

			curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, get_write_function);
			curl_easy_setopt(curl, CURLOPT_WRITEDATA, &response_string);
			curl_easy_setopt(curl, CURLOPT_HEADERDATA, &header_string);

			auto res = curl_easy_perform(curl);

			long http_code = 0;

			curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &http_code);

			curl_easy_cleanup(curl);
			curl_global_cleanup();

			curl = NULL;

			return { http_code, response_string };
		}
	}
}

static int Lua_Get(_lua_State* L)
{
	std::pair<int, std::string> res = get_request_(_lua_tostring(L, 1));

	_lua_pushinteger(L, res.first);
	_lua_pushstring(L, res.second.c_str());

	return 2;
}

static int Lua_Post(_lua_State* L)
{
	std::pair<int, std::string> res = post_request_(_lua_tostring(L, 1), _lua_tostring(L, 2));

	_lua_pushinteger(L, res.first);
	_lua_pushstring(L, res.second.c_str());

	return 2;
}

*/

#include "../../dependencies/imgui/imgui.h"

static int Lua_GetClipboard(_lua_State* L)
{
	_lua_pushstring(L, ImGui::GetClipboardText());

	return 1;
}

static int Lua_SetClipboard(_lua_State* L)
{
	std::string data = _lua_tostring(L, 1);

	ImGui::SetClipboardText(data.c_str());

	_lua_pop(L, 1);

	return 0;
}

#include "../../misc/memory/memory.h"

static int Lua_GetModuleHandle(_lua_State* L)
{
	_lua_pushinteger(L, memory::get_module_a(_lua_tostring(L, 1)));

	return 1;
}

static int Lua_ReadMemory(_lua_State* L)
{
	int type = _lua_tointeger(L, 1);

	switch (type)
	{
	case _bool:
	{
		bool buff;

		buff = *(bool*)((__int64)_lua_tointeger(L, 2));

		_lua_pushboolean(L, buff);
	}
	break;
	case _int:
	{
		int buff;

		buff = *(int*)((__int64)_lua_tointeger(L, 2));

		_lua_pushinteger(L, buff);
	}
	break;
	case _float:
	{
		float buff;

		buff = *(float*)((__int64)_lua_tointeger(L, 2));

		_lua_pushnumber(L, buff);
	}
	break;
	case _longlong:
	{
		__int64 buff;

		buff = *(__int64*)((__int64)_lua_tointeger(L, 2));

		_lua_pushinteger(L, buff);
	}
	break;
	case _string:

		break;
	}

	return 1;
}

static int Lua_WriteMemory(_lua_State* L)
{
	int type = _lua_tointeger(L, 1);

	switch (type)
	{
	case _bool:
		*(bool*)((__int64)_lua_tointeger(L, 2)) = _lua_toboolean(L, 3);
		break;
	case _int:
		*(int*)((__int64)_lua_tointeger(L, 2)) = _lua_tointeger(L, 3);
		break;
	case _float:
		*(float*)((__int64)_lua_tointeger(L, 2)) = _lua_tonumber(L, 3);
		break;
	case _longlong:
		*(__int64*)((__int64)_lua_tointeger(L, 2)) = _lua_tonumber(L, 3);
		break;
	case _string:

		break;
	}

	_lua_pop(L, 1);

	return 0;
}

static int Lua_PatternScan(_lua_State* L)
{
	_lua_pushinteger(L, (__int64)memory::pattern_scan(_lua_tointeger(L, 1), _lua_tostring(L, 2)));

	return 1;
}

#include <filesystem>
#include <fstream>

static int Lua_ReadFile(_lua_State* L)
{
	std::string buffer;

	std::ifstream file(_lua_tostring(L, 1));

	file >> buffer;

	file.close();

	_lua_pushstring(L, buffer.c_str());

	return 1;
}

static int Lua_SaveFile(_lua_State* L)
{
	std::string buffer = _lua_tostring(L, 2);

	std::ofstream file;

	file.open(_lua_tostring(L, 1));

	file << buffer;

	file.close();

	_lua_pop(L, 1);

	return 0;
}

#include <filesystem>

static int Lua_GetDirFiles(_lua_State* L)
{
	const char* path = _lua_tostring(L, 1);

	int results = 0;

	_lua_newtable(L);

	int index = 1;

	for (const auto& entry : std::filesystem::directory_iterator(path))
	{
		std::string path_str = entry.path().string();
		std::string name = path_str;

		name.erase(0, strlen(path));

		_lua_pushstring(L, name.c_str());

		_lua_rawseti(L, -2, index);

		index++;
		results++;
	}

	return 1;
}

static int Lua_CreateDir(_lua_State* L)
{
	std::filesystem::create_directories(_lua_tostring(L, 1));

	_lua_pop(L, 1);

	return 0;
}
#include "../camera/camera.h"

static int Lua_WorldToScreen(_lua_State* L)
{
	float x = _lua_tonumber(L, 1);
	float y = _lua_tonumber(L, 2);
	float z = _lua_tonumber(L, 3);
	float w = _lua_tonumber(L, 4);
	float h = _lua_tonumber(L, 5);

	vec3 screen = camera::world_to_screen({ x, y, z }, w, h);
	bool on_screen = true;

	if (screen.x != 0.f && screen.y != 0.f)
		on_screen = false;

	_lua_pushboolean(L, on_screen);
	_lua_pushnumber(L, screen.x);
	_lua_pushnumber(L, screen.y);

	return 3;
}

#include "../../misc/keybinds/keybinds.h"

static int Lua_GetKeyState(_lua_State* L)
{
	//_lua_pushinteger(L, GetKeyState(_lua_tonumber(L, 1)));
	_lua_pushinteger(L, 0);

	return 1;
}

static int Lua_GetKeyAsyncState(_lua_State* L)
{
	_lua_pushinteger(L, keybinds::get_key_async_state(_lua_tonumber(L, 1)));

	return 1;
}

std::function<void()> on_load_cb;

bool loaded = false;

void executor::on_load()
{
	if (on_load_cb)
		on_load_cb();

	loaded = true;
}

static int Lua_OnLoad(_lua_State* L)
{
	int ref = _luaL_ref(L, _LUA_REGISTRYINDEX);

	on_load_cb = [=]()
		{
			_lua_rawgeti(L, _LUA_REGISTRYINDEX, ref);

			if (_lua_pcall(L, 0, 0, 0) != 0)
				console::log((std::string)_("[core]: Couldn't run code: ") + (std::string)_luaL_checkstring(L, -1), 255, 0, 0);

			_lua_pop(L, 1);
		};

	if (loaded)
		on_load_cb();

	_lua_pop(L, 1);

	return 0;
}

std::function<void()> init_non_isolated_cb;

void executor::init_non_isolated()
{
	if (init_non_isolated_cb)
		init_non_isolated_cb();
}

static int Lua_InitNonIsolated(_lua_State* L)
{
	int ref = _luaL_ref(L, _LUA_REGISTRYINDEX);

	init_non_isolated_cb = [=]()
		{
			_lua_rawgeti(L, _LUA_REGISTRYINDEX, ref);

			if (_lua_pcall(L, 0, 0, 0) != 0)
				console::log((std::string)_("[core]: Couldn't run code: ") + (std::string)_luaL_checkstring(L, -1), 255, 0, 0);

			_lua_pop(L, 1);
		};

	non_isolated::init();

	_lua_pop(L, 1);

	return 0;
}

static int Lua_GetRuntimes(_lua_State* L)
{
	std::vector<std::string> runtimes = non_isolated::get_runtimes();

	int num_strings = runtimes.size();;
	int i;

	_lua_newtable(L);

	for (i = 0; i < num_strings; i++)
	{
		_lua_pushstring(L, runtimes.at(i).c_str());
		_lua_rawseti(L, -2, i + 1);
	}

	return 1;
}
/*
static const struct _luaL_Reg g_customlua_API[] = {
	{ "get_tick_count", Lua_GetTickCount },

	{ "send_net_event", Lua_SendNetEvent },

	{ "enable_net_event_bypass", Lua_EnableNetEventBypass },
	{ "disable_net_event_bypass", Lua_DisableNetEventBypass },

	{ "set_trigger_event_handler", Lua_SetTriggerEventHandler },
	{ "set_trigger_server_event_handler", Lua_SetTriggerServerEventHandler },

	{ "run_lua", Lua_RunLua },
	{ "run_lua_all", Lua_RunLuaAll },
	{ "init_non_isolated", Lua_InitNonIsolated },
	{ "get_runtimes", Lua_GetRuntimes },

	{ "break_native", Lua_BreakNative },
	{ "fix_native", Lua_FixNative },
	{ "hook_native", Lua_HookNative },

	{ "draw_rect", Lua_DrawRect },
	{ "draw_text", Lua_DrawText },
	{ "draw_circle", Lua_DrawCircle },
	{ "draw_line", Lua_DrawLine },
	{ "draw_cursor", Lua_DrawCursor },
	{ "draw_image", Lua_DrawImage },
	{ "load_font", Lua_LoadFont },
	{ "load_image", Lua_LoadImage },

	{ "get", Lua_Get },
	{ "post", Lua_Post },

	{ "set_clipboard", Lua_SetClipboard },
	{ "get_clipboard", Lua_GetClipboard },

	{ "get_module_handle", Lua_GetModuleHandle },
	{ "pattern_scan", Lua_PatternScan },
	{ "read_memory", Lua_ReadMemory },
	{ "write_memory", Lua_WriteMemory },

	{ "read_file", Lua_ReadFile },
	{ "save_file", Lua_SaveFile },
	{ "create_directory", Lua_CreateDir },

	{ "world_to_screen", Lua_WorldToScreen },

	{ "get_key_state", Lua_GetKeyState },
	{ "get_key_async_state", Lua_GetKeyAsyncState },

	{ "on_load", Lua_OnLoad },

	{ nullptr, nullptr }
};
*/

/*
static const _luaL_Reg lualibs[] = {
	{ "_G", luaopen_base },
	{ _LUA_TABLIBNAME, luaopen_table },
	{ _LUA_STRLIBNAME, luaopen_string },
	{ _LUA_MATHLIBNAME, luaopen_math },
	{ _LUA_DBLIBNAME, luaopen_debug },
	{ _LUA_COLIBNAME, luaopen_coroutine },
	{ _LUA_UTF8LIBNAME, luaopen_utf8 },
	{ "json", luaopen_rapidjson },
	{ "msgpack", luaopen_cmsgpack },

	{ NULL, NULL }
};
*/

static int Lua_Resume(_lua_State* L);

static int Lua_Print(_lua_State* L)
{
	int n = _lua_gettop(L); /* number of arguments */
	int i;
	_lua_getglobal(L, _("tostring"));

	std::string str;

	_lua_Debug ar;

	_lua_getstack(L, 1, &ar);
	_lua_getinfo(L, "S", &ar);

	for (i = 1; i <= n; i++)
	{
		const char* s;
		size_t l;
		_lua_pushvalue(L, -1); /* function to be called */
		_lua_pushvalue(L, i); /* value to print */
		_lua_call(L, 1, 1);
		s = _lua_tolstring(L, -1, &l); /* get result */

		if (s == NULL)
			return _luaL_error(L, _("'tostring' must return a string to 'print'"));

		if (i > 1)
			str += " ";

		str += std::string(s, l);

		_lua_pop(L, 1); /* pop result */
	}

	console::log(_("[") + (std::string)ar.short_src + _("]: ") + str, 255, 255, 255);

	return 0;
}

NativeHandler entitycoords;

#include <msgpack.hpp>

void try_log_client2(scrNativeCallContext* cxt)
{
	std::string eventName = cxt->GetArgument<const char*>(0);

	console::log(eventName, 255, 255, 255);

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

		console::log(deserialized_payload, 255, 255, 255);
	}
}

void PositionWarp(scrNativeCallContext* cxt)
{
	console::log("eventName", 255, 255, 255);
	std::string eventName = cxt->GetArgument<const char*>(0);
	console::log(eventName, 255, 255, 255);

	try_log_client2(cxt);

	return entitycoords(cxt);
}

static int Lua_CreateBypass(_lua_State* L)
{

	entitycoords = invoker::hook_native(0xB721981B2B939E07, PositionWarp);
	console::log("test", 255, 255, 255);

	return 0;
}

#include "../../libraries/fmt/printf.h"

std::string natives, json, message, scheduler, deferred;

LuaRuntime::LuaRuntime()
{
	currentRuntime = this;

	m_state = _luaL_newstate();

	m_scriptHost = new ScriptHost;
	m_bookmarkHost = new Bookmarker;

	_luaL_requiref(m_state, _("_G"), _luaopen_base, 1);
	_lua_pop(m_state, 1);

	_luaL_requiref(m_state, _("table"), _luaopen_table, 1);
	_lua_pop(m_state, 1);

	_luaL_requiref(m_state, _("string"), _luaopen_string, 1);
	_lua_pop(m_state, 1);

	_luaL_requiref(m_state, _("math"), _luaopen_math, 1);
	_lua_pop(m_state, 1);

	_luaL_requiref(m_state, _("debug"), _luaopen_debug, 1);
	_lua_pop(m_state, 1);

	_luaL_requiref(m_state, _("coroutine"), _luaopen_coroutine, 1);
	_lua_pop(m_state, 1);

	_luaL_requiref(m_state, _("utf8"), _luaopen_utf8, 1);
	_lua_pop(m_state, 1);

	_luaL_openlibs(m_state);

	{
		// 0
		_lua_getglobal(m_state, _("debug"));

		// 1
		_lua_getfield(m_state, -1, _("traceback"));

		// 2
		m_dbTraceback = _lua_tocfunction(m_state, -1);
		_lua_pop(m_state, 2);

		// 0
	}

	_lua_newtable(m_state);
	//_luaL_setfuncs(m_state, g_citizenLib, 0);
	_lua_pushcclosure(m_state, Lua_SetBoundaryRoutine, 0);
	_lua_setfield(m_state, -2, _("SetBoundaryRoutine"));
	_lua_pop(m_state, 0);

	_lua_pushcclosure(m_state, Lua_CreateThread, 0);
	_lua_setfield(m_state, -2, _("CreateThread"));
	_lua_pop(m_state, 0);

	_lua_pushcclosure(m_state, Lua_CreateThreadNow, 0);
	_lua_setfield(m_state, -2, _("CreateThreadNow"));
	_lua_pop(m_state, 0);

	_lua_pushcclosure(m_state, Lua_CanonicalizeRef, 0);
	_lua_setfield(m_state, -2, _("CanonicalizeRef"));
	_lua_pop(m_state, 0);

	_lua_pushcclosure(m_state, Lua_Wait, 0);
	_lua_setfield(m_state, -2, _("Wait"));
	_lua_pop(m_state, 0);

	_lua_pushcclosure(m_state, Lua_SetTimeout, 0);
	_lua_setfield(m_state, -2, _("SetTimeout"));
	_lua_pop(m_state, 0);

	_lua_pushcclosure(m_state, Lua_InvokeNative, 0);
	_lua_setfield(m_state, -2, _("InvokeNative"));
	_lua_pop(m_state, 0);

	_lua_pushcclosure(m_state, Lua_SubmitBoundaryStart, 0);
	_lua_setfield(m_state, -2, _("SubmitBoundaryStart"));
	_lua_pop(m_state, 0);

	_lua_pushcclosure(m_state, Lua_SubmitBoundaryEnd, 0);
	_lua_setfield(m_state, -2, _("SubmitBoundaryEnd"));
	_lua_pop(m_state, 0);

	_lua_pushcclosure(m_state, Lua_GetPointerField<LuaMetaFields::PointerValueInt>, 0);
	_lua_setfield(m_state, -2, _("PointerValueIntInitialized"));
	_lua_pop(m_state, 0);

	_lua_pushcclosure(m_state, Lua_GetPointerField<LuaMetaFields::PointerValueFloat>, 0);
	_lua_setfield(m_state, -2, _("PointerValueFloatInitialized"));
	_lua_pop(m_state, 0);

	_lua_pushcclosure(m_state, Lua_GetMetaField<LuaMetaFields::PointerValueInt>, 0);
	_lua_setfield(m_state, -2, _("PointerValueInt"));
	_lua_pop(m_state, 0);

	_lua_pushcclosure(m_state, Lua_GetMetaField<LuaMetaFields::PointerValueFloat>, 0);
	_lua_setfield(m_state, -2, _("PointerValueFloat"));
	_lua_pop(m_state, 0);

	_lua_pushcclosure(m_state, Lua_GetMetaField<LuaMetaFields::PointerValueVector>, 0);
	_lua_setfield(m_state, -2, _("PointerValueVector"));
	_lua_pop(m_state, 0);

	_lua_pushcclosure(m_state, Lua_GetMetaField<LuaMetaFields::ReturnResultAnyway>, 0);
	_lua_setfield(m_state, -2, _("ReturnResultAnyway"));
	_lua_pop(m_state, 0);


	_lua_pushcclosure(m_state, Lua_GetMetaField<LuaMetaFields::ResultAsInteger>, 0);
	_lua_setfield(m_state, -2, _("ResultAsInteger"));
	_lua_pop(m_state, 0);


	_lua_pushcclosure(m_state, Lua_GetMetaField<LuaMetaFields::ResultAsLong>, 0);
	_lua_setfield(m_state, -2, _("ResultAsLong"));
	_lua_pop(m_state, 0);


	_lua_pushcclosure(m_state, Lua_GetMetaField<LuaMetaFields::ResultAsFloat>, 0);
	_lua_setfield(m_state, -2, _("ResultAsFloat"));
	_lua_pop(m_state, 0);


	_lua_pushcclosure(m_state, Lua_GetMetaField<LuaMetaFields::ResultAsString>, 0);
	_lua_setfield(m_state, -2, _("ResultAsString"));
	_lua_pop(m_state, 0);


	_lua_pushcclosure(m_state, Lua_GetMetaField<LuaMetaFields::ResultAsVector>, 0);
	_lua_setfield(m_state, -2, _("ResultAsVector"));
	_lua_pop(m_state, 0);

	_lua_pushcclosure(m_state, Lua_GetMetaField<LuaMetaFields::ResultAsObject>, 0);
	_lua_setfield(m_state, -2, _("ResultAsObject"));
	_lua_pop(m_state, 0);

	_lua_pushcclosure(m_state, Lua_GetMetaField<LuaMetaFields::AwaitSentinel>, 0);
	_lua_setfield(m_state, -2, _("AwaitSentinel"));
	_lua_pop(m_state, 0);

	_lua_setglobal(m_state, _("Citizen"));

	_lua_newtable(m_state);
	//_luaL_setfuncs(m_state, g_customlua_API, 0);
	_lua_pushcclosure(m_state, Lua_GetTickCount, 0);
	_lua_setfield(m_state, -2, _("get_tick_count"));
	_lua_pop(m_state, 0);

	_lua_pushcclosure(m_state, Lua_SendNetEvent, 0);
	_lua_setfield(m_state, -2, _("send_net_event"));
	_lua_pop(m_state, 0);

	_lua_pushcclosure(m_state, Lua_EnableNetEventBypass, 0);
	_lua_setfield(m_state, -2, _("enable_net_event_bypass"));
	_lua_pop(m_state, 0);

	_lua_pushcclosure(m_state, Lua_DisableNetEventBypass, 0);
	_lua_setfield(m_state, -2, _("disable_net_event_bypass"));
	_lua_pop(m_state, 0);

	_lua_pushcclosure(m_state, Lua_RunLua, 0);
	_lua_setfield(m_state, -2, _("run_lua"));
	_lua_pop(m_state, 0);

	_lua_pushcclosure(m_state, Lua_RunLuaAll, 0);
	_lua_setfield(m_state, -2, _("run_lua_all"));
	_lua_pop(m_state, 0);

	_lua_pushcclosure(m_state, Lua_InitNonIsolated, 0);
	_lua_setfield(m_state, -2, _("init_non_isolated"));
	_lua_pop(m_state, 0);

	_lua_pushcclosure(m_state, Lua_GetRuntimes, 0);
	_lua_setfield(m_state, -2, _("get_runtimes"));
	_lua_pop(m_state, 0);

	_lua_pushcclosure(m_state, Lua_SetTriggerEventHandler, 0);
	_lua_setfield(m_state, -2, _("set_trigger_event_handler"));
	_lua_pop(m_state, 0);

	_lua_pushcclosure(m_state, Lua_SetTriggerServerEventHandler, 0);
	_lua_setfield(m_state, -2, _("set_trigger_server_event_handler"));
	_lua_pop(m_state, 0);

	_lua_pushcclosure(m_state, Lua_BreakNative, 0);
	_lua_setfield(m_state, -2, _("break_native"));
	_lua_pop(m_state, 0);

	_lua_pushcclosure(m_state, Lua_FixNative, 0);
	_lua_setfield(m_state, -2, _("fix_native"));
	_lua_pop(m_state, 0);

	_lua_pushcclosure(m_state, Lua_HookNative, 0);
	_lua_setfield(m_state, -2, _("hook_native"));
	_lua_pop(m_state, 0);

	_lua_pushcclosure(m_state, Lua_DrawRect, 0);
	_lua_setfield(m_state, -2, _("draw_rect"));
	_lua_pop(m_state, 0);

	_lua_pushcclosure(m_state, Lua_DrawText, 0);
	_lua_setfield(m_state, -2, _("draw_text"));
	_lua_pop(m_state, 0);

	_lua_pushcclosure(m_state, Lua_DrawCircle, 0);
	_lua_setfield(m_state, -2, _("draw_circle"));
	_lua_pop(m_state, 0);

	_lua_pushcclosure(m_state, Lua_DrawLine, 0);
	_lua_setfield(m_state, -2, _("draw_line"));
	_lua_pop(m_state, 0);

	_lua_pushcclosure(m_state, Lua_DrawCursor, 0);
	_lua_setfield(m_state, -2, _("draw_cursor"));
	_lua_pop(m_state, 0);

	_lua_pushcclosure(m_state, Lua_DrawImage, 0);
	_lua_setfield(m_state, -2, _("draw_image"));
	_lua_pop(m_state, 0);

	_lua_pushcclosure(m_state, Lua_LoadFont, 0);
	_lua_setfield(m_state, -2, _("load_font"));
	_lua_pop(m_state, 0);

	_lua_pushcclosure(m_state, Lua_LoadImage, 0);
	_lua_setfield(m_state, -2, _("load_image"));
	_lua_pop(m_state, 0);

	_lua_pushcclosure(m_state, Lua_SetClipboard, 0);
	_lua_setfield(m_state, -2, _("set_clipboard"));
	_lua_pop(m_state, 0);

	_lua_pushcclosure(m_state, Lua_GetClipboard, 0);
	_lua_setfield(m_state, -2, _("get_clipboard"));
	_lua_pop(m_state, 0);

	_lua_pushcclosure(m_state, Lua_GetModuleHandle, 0);
	_lua_setfield(m_state, -2, _("get_module_handle"));
	_lua_pop(m_state, 0);

	_lua_pushcclosure(m_state, Lua_PatternScan, 0);
	_lua_setfield(m_state, -2, _("pattern_scan"));
	_lua_pop(m_state, 0);

	_lua_pushcclosure(m_state, Lua_ReadMemory, 0);
	_lua_setfield(m_state, -2, _("read_memory"));
	_lua_pop(m_state, 0);

	_lua_pushcclosure(m_state, Lua_WriteMemory, 0);
	_lua_setfield(m_state, -2, _("write_memory"));
	_lua_pop(m_state, 0);

	_lua_pushcclosure(m_state, Lua_ReadFile, 0);
	_lua_setfield(m_state, -2, _("read_file"));
	_lua_pop(m_state, 0);

	_lua_pushcclosure(m_state, Lua_SaveFile, 0);
	_lua_setfield(m_state, -2, _("save_file"));
	_lua_pop(m_state, 0);

	_lua_pushcclosure(m_state, Lua_CreateDir, 0);
	_lua_setfield(m_state, -2, _("create_directory"));
	_lua_pop(m_state, 0);

	_lua_pushcclosure(m_state, Lua_GetDirFiles, 0);
	_lua_setfield(m_state, -2, _("get_directory_files"));
	_lua_pop(m_state, 0);

	_lua_pushcclosure(m_state, Lua_WorldToScreen, 0);
	_lua_setfield(m_state, -2, _("world_to_screen"));
	_lua_pop(m_state, 0);

	_lua_pushcclosure(m_state, Lua_GetKeyState, 0);
	_lua_setfield(m_state, -2, _("get_key_state"));
	_lua_pop(m_state, 0);

	_lua_pushcclosure(m_state, Lua_GetKeyAsyncState, 0);
	_lua_setfield(m_state, -2, _("get_key_async_state"));
	_lua_pop(m_state, 0);

	_lua_pushcclosure(m_state, Lua_OnLoad, 0);
	_lua_setfield(m_state, -2, _("on_load"));
	_lua_pop(m_state, 0);

	_lua_setglobal(m_state, _("akuma"));

	_lua_pushnil(m_state);
	_lua_setglobal(m_state, _("dofile"));

	_lua_pushnil(m_state);
	_lua_setglobal(m_state, _("loadfile"));

	_lua_pushcfunction(m_state, Lua_Print);
	_lua_setglobal(m_state, _("print"));

	_lua_pushcfunction(m_state, Lua_CreateBypass);
	_lua_setglobal(m_state, _("create_bypass"));

	RunCompiled(message.data(), message.length());
	RunCompiled(json.data(), json.length());
	RunCompiled(scheduler.data(), scheduler.length());
	RunCompiled(natives.data(), natives.length());


	/*
	_luaL_dofile(m_state, _("C:\\robloz\\temp\\MessagePack.lua"));
	_luaL_dofile(m_state, _("C:\\robloz\\temp\\json.lua"));
	_luaL_dofile(m_state, _("C:\\robloz\\temp\\scheduler.lua"));
	_luaL_dofile(m_state, _("C:\\robloz\\temp\\natives_universal.lua"));
	*/

	//_lua_pushcfunction(m_state, Lua_Require);
	//_lua_setglobal(m_state, "require");
}


bool LuaRuntime::RunBookmark(uint64_t bookmark)
{
	// --- get the ref
	_lua_State* L = m_state;
	_lua_rawgeti(L, _LUA_REGISTRYINDEX, bookmark);
	// Lua stack: [t]

	// -- get the thread from the ref
	_lua_rawgeti(L, -1, 1);
	// Lua stack: [coro, t]

	std::string_view name;
	_lua_State* thread = _lua_tothread(L, -1);

	// -- boundary ID
	_lua_pop(L, 1);

	_lua_rawgeti(L, -1, 3);
	// Lua stack: [bid, t]

	auto bid = _lua_tointeger(L, -1);

	// -- profiler meta (name)
	bool hadProfiler = g_hadProfiler;

	if (hadProfiler)
	{
		_lua_pop(L, 1);
		// Lua stack: [t]

		// -- get the name from the ref
		_lua_rawgeti(L, -1, 2);
		// Lua stack: [name, t]

		{
			size_t len = 0;
			const char* nameRef = _lua_tolstring(L, -1, &len);

			if (nameRef)
			{
				name = { nameRef, len };
			}
		}
	}

	// since we're done getting stuff, remove both 't' and the last field
	_lua_pop(L, 2);
	// Lua stack: []

	// --- if coroutine status is dead...
	bool coroDead = false;

	{
		auto status = _lua_status(thread);

		if (status == _LUA_OK)
		{
			_lua_Debug ar;
			if (_lua_getstack(thread, 0, &ar) <= 0 && _lua_gettop(thread) == 0)
			{
				coroDead = true;
			}
		}
		else if (status != _LUA_YIELD)
		{
			coroDead = true;
		}
	}

	// -- kill the thread.
	if (coroDead)
	{
		_luaL_unref(L, _LUA_REGISTRYINDEX, bookmark);
		return false;
	}

	// -- running stack
	m_runningThreads.push_front(thread);

	// --- enter profiler scope
	if (hadProfiler)
	{
		//static auto profiler = fx::ResourceManager::GetCurrent()->GetComponent<fx::ProfilerComponent>();
		//profiler->EnterScope(std::string{ name });
	}

	// --- submit boundary start
	{
		LuaBoundary b;
		b.hint = bid;
		b.thread = thread;

		m_scriptHost->SubmitBoundaryStart((char*)&b, sizeof(b));
	}

#if _LUA_VERSION_NUM >= 504
	int nrv;
	int resumeValue = _lua_resume(thread, L, 0, &nrv);
#else
	int resumeValue = _lua_resume(thread, L, 0);
#endif

	if (resumeValue == _LUA_YIELD)
	{
		auto type = _lua_type(thread, -1);

		if (type == _LUA_TNUMBER || type == _LUA_TNIL)
		{
			auto wakeTime = (type == _LUA_TNUMBER) ? (int64_t)_lua_tonumber(thread, -1) : 0;
			_lua_pop(thread, 1);

			m_bookmarkHost->ScheduleBookmark(this, m_bookmarkHost, bookmark, -wakeTime);
		}
		else if (type == _LUA_TLIGHTUSERDATA)
		{
			auto userData = _lua_touserdata(thread, -1);
			_lua_pop(thread, 1);

			if (userData == &g_metaFields[(int)LuaMetaFields::AwaitSentinel])
			{
				// resume again with a reattach callback
				_lua_pushlightuserdata(thread, this);
				// Lua stack: [runtime]

				_lua_pushinteger(thread, bookmark);
				// Lua stack: [bookmark, runtime]

				_lua_pushcclosure(thread, Lua_Resume, 2);
				// Lua stack: [resume func]

#if _LUA_VERSION_NUM >= 504
				resumeValue = _lua_resume(thread, L, 1, &nrv);
#else
				resumeValue = _lua_resume(thread, L, 1);
#endif

				// if _LUA_YIELD, cya later!
				if (resumeValue != _LUA_YIELD)
				{
					// bye, thread
					_luaL_unref(L, _LUA_REGISTRYINDEX, bookmark);
				}
			}
		}
	}
	else
	{
		if (resumeValue != _LUA_OK)
		{
			std::string err = (std::string)_("error object is not a string");
			if (_lua_type(thread, -1) == _LUA_TSTRING)
			{
				err = _lua_tostring(thread, -1);
			}

			console::log((std::string)_("[core]: Couldn't run code: ") + err, 255, 0, 0);

			//static auto formatStackTrace = fx::ScriptEngine::GetNativeHandler(HashString("FORMAT_STACK_TRACE"));
			//auto stack = FxNativeInvoke::Invoke<const char*>(formatStackTrace, nullptr, 0);
			//std::string stackData = "(nil stack trace)";

			//if (stack)
			//{
			//	stackData = stack;
			//}
			//ScriptTrace("^1SCRIPT ERROR: %s^7\n", err);
			//ScriptTrace("%s", stackData);
		}

		_luaL_unref(L, _LUA_REGISTRYINDEX, bookmark);
	}

	m_runningThreads.pop_front();

	//if (hadProfiler)
	//{
	//	static auto profiler = fx::ResourceManager::GetCurrent()->GetComponent<fx::ProfilerComponent>();
	//	profiler->ExitScope();
	//}

	return (resumeValue == _LUA_YIELD);
}

void LuaRuntime::Run(std::string code)
{
	currentRuntime = this;

	if (resources::push_runtime())
	{
		if (_luaL_dostring(m_state, code.c_str()) != 0)
			console::log((std::string)_("[core]: Couldn't run code: ") + (std::string)_luaL_checkstring(m_state, -1), 255, 0, 0);

		resources::pop_runtime();
	}
}

void LuaRuntime::RunInternal(std::string code)
{
	if (resources::push_runtime())
	{
		if (_luaL_dostring(m_state, code.c_str()) != 0)
			console::log((std::string)_("[core]: Couldn't run code: ") + (std::string)_luaL_checkstring(m_state, -1), 255, 0, 0);

		resources::pop_runtime();
	}
}

void LuaRuntime::RunFile(std::string path)
{
	currentRuntime = this;

	if (resources::push_runtime())
	{

		if (_luaL_dofile(m_state, path.c_str()) != 0)
			console::log((std::string)_("[core]: Couldn't run code: ") + (std::string)_luaL_checkstring(m_state, -1), 255, 0, 0);

		resources::pop_runtime();
	}
}

auto LuaRuntime::RunCompiled(char* buffer, __int32 size) -> void
{
	if (resources::push_runtime())
	{

		if (_luaL_loadbuffer(m_state, buffer, size, NULL) != 0)
			console::log((std::string)_("[core]: Couldn't run code: ") + (std::string)_luaL_checkstring(m_state, -1), 255, 0, 0);

		_lua_pcall(m_state, 0, _LUA_MULTRET, 0);

		resources::pop_runtime();
	}
}

auto LuaRuntime::GetScriptHostWithBookmarks()
{
	return m_bookmarkHost;
}

void LuaRuntime::SetBoundaryRoutine(int routine)
{
	if (!m_boundaryRoutine)
	{
		m_boundaryRoutine = routine;
	}
}

auto LuaRuntime::GetBoundaryRoutine()
{
	return m_boundaryRoutine;
}

ScriptHost* LuaRuntime::GetScriptHost()
{
	return m_scriptHost;
}

result_t LuaRuntime::TickBookmarks(uint64_t* bookmarks, int numBookmarks)
{
	if (stopped == false)
	{
		if (numBookmarks > 0)
		{
			currentRuntime = this;

			if (resources::push_runtime())
			{
				for (auto bookmarkIdx = 0; bookmarkIdx < numBookmarks; bookmarkIdx++)
					RunBookmark(bookmarks[bookmarkIdx]);

				resources::pop_runtime();
			}
		}
	}
	return true;
}

void LuaRuntime::Stop()
{
	m_bookmarkHost->RemoveBookmarks(m_bookmarkHost);

	_lua_close(m_state);

	LuaRuntime();
}

static int Lua_Resume(_lua_State* L)
{
	LuaRuntime* lsRT = (LuaRuntime*)_lua_touserdata(L, _lua_upvalueindex(1));

	auto bookmark = _lua_tointeger(L, _lua_upvalueindex(2));
	lsRT->RunBookmark(bookmark);

	return 0;
}

static int Lua_CreateThreadInternal(_lua_State* L, bool now, int timeout, int funcArg)
{
	// Lua stack: [a1]
	auto luaRuntime = currentRuntime;

	// --- get debug info
	_lua_pushvalue(L, 1);
	// Lua stack: [a1, a1]

	_lua_Debug dbgInfo;
	_lua_getinfo(L, _(">S"), &dbgInfo);
	// Lua stack: [a1]

	// -- format and store debug info
	auto name = fmt::sprintf((std::string)_("thread %s[%d..%d]"), dbgInfo.short_src, dbgInfo.linedefined, dbgInfo.lastlinedefined);

	// --- create coroutine
	_lua_State* thread = _lua_newthread(L);
	// Lua stack: [thread, a1]

	_lua_rawgeti(L, _LUA_REGISTRYINDEX, luaRuntime->GetBoundaryRoutine());
	// Lua stack: [br, thread, a1]

	_lua_pushvalue(L, funcArg);
	// Lua stack: [a1, br, thread, a1]

	_lua_call(L, 1, 2);
	// Lua stack: [fn, bid, thread, a1]

	_lua_xmove(L, thread, 1);
	// Lua stack: [bid, thread, a1]
	// thread stack: [fn]

	// -- get boundary ID
	auto bid = _lua_tointeger(L, -1);
	_lua_pop(L, 1);
	// Lua stack: [thread, a1]

	// --- store name and coroutine

	_lua_createtable(L, 3, 0);
	// Lua stack: [t, thread, a1]

	// -- set thread

	_lua_pushvalue(L, -2);
	// Lua stack: [thread, t, thread, a1]

	// t[1] = thread
	_lua_rawseti(L, -2, 1);
	// Lua stack: [t, thread, a1]

	// -- set name

	_lua_pushlstring(L, name.c_str(), name.length());
	// Lua stack: [name, t, thread, a1]

	// t[2] = name
	_lua_rawseti(L, -2, 2);
	// Lua stack: [t, thread, a1]

	// -- set bid
	_lua_pushinteger(L, bid);
	// Lua stack: [bid, t, thread, a1]

	// t[2] = name
	_lua_rawseti(L, -2, 3);
	// Lua stack: [t, thread, a1]

	int ref = _luaL_ref(L, _LUA_REGISTRYINDEX);
	// Lua stack: [thread, a1]

	_lua_pop(L, 1);

	// Lua stack: [a1]
	// thread stack: same

	if (!now)
	{
		auto sh = luaRuntime->GetScriptHostWithBookmarks();

		sh->ScheduleBookmark(currentRuntime, sh, ref, -timeout);

		return 0;
	}
	else
	{
		_lua_pushboolean(L, luaRuntime->RunBookmark(ref));
		return 1;
	}
}

static int Lua_SubmitBoundaryEnd(_lua_State* L)
{
	// get required entries
	auto& luaRuntime = currentRuntime;
	auto scriptHost = luaRuntime->GetScriptHost();

	_lua_Integer val = _lua_tointeger(L, 1);
	_lua_State* thread = _lua_tothread(L, 2);

	LuaBoundary b;
	b.hint = val;
	b.thread = thread;

	scriptHost->SubmitBoundaryEnd((char*)&b, sizeof(b));

	return 0;
}

static int Lua_SubmitBoundaryStart(_lua_State* L)
{
	// get required entries
	auto& luaRuntime = currentRuntime;
	auto scriptHost = luaRuntime->GetScriptHost();

	_lua_Integer val = _lua_tointeger(L, 1);
	_lua_State* thread = _lua_tothread(L, 2);

	LuaBoundary b;
	b.hint = val;
	b.thread = thread;

	scriptHost->SubmitBoundaryStart((char*)&b, sizeof(b));

	return 0;
}

static int Lua_SetBoundaryRoutine(_lua_State* L)
{
	// push the routine to reference and add a reference
	_lua_pushvalue(L, 1);

	int ref = _luaL_ref(L, _LUA_REGISTRYINDEX);
	auto luaRuntime = currentRuntime;

	luaRuntime->SetBoundaryRoutine(ref);

	return 0;
}

void executor::run_bookmarks()
{
	bookmarkRefs.executing = true;

	auto now = usec();

	LuaRuntime* lastResource = nullptr;
	Bookmarker* lastScRT = nullptr;

	std::vector<uint64_t> nextBookmarks;

	auto deq = [&]()
		{
			if (nextBookmarks.size())
			{

				lastResource->TickBookmarks(nextBookmarks.data(), nextBookmarks.size());

				nextBookmarks.clear();
			}
		};

	bookmarkRefs.list.splice(bookmarkRefs.list.end(), bookmarkRefs.newList);

	for (auto it = bookmarkRefs.list.begin(); it != bookmarkRefs.list.end();)
	{
		const auto& entry = *it;

		if (entry.deadline <= now)
		{
			auto scRT = entry.scRT;

			if (lastScRT != scRT)
			{
				deq();
				lastScRT = scRT;
				lastResource = entry.resource;
			}

			nextBookmarks.push_back(entry.bookmark);
			it = bookmarkRefs.list.erase(it);
		}
		else
		{
			++it;
		}
	}

	deq();

	bookmarkRefs.executing = false;
}

void executor::draw()
{

}

auto __declspec(noinline) executor::set_natives(std::string str)->void
{
	natives = str;
}

auto __declspec(noinline) executor::set_json(std::string str)->void
{
	json = str;
}

auto __declspec(noinline) executor::set_message(std::string str)->void
{
	message = str;
}

auto __declspec(noinline) executor::set_scheduler(std::string str)->void
{
	scheduler = str;
}

auto __declspec(noinline) executor::set_deferred(std::string str)->void
{
	deferred = str;
}