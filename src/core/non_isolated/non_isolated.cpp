#include "non_isolated.h"

#include "../executor/executor.h"
#include "../../invoker/invoker.h"
#include "../resources/resources/resources.h"

#include "../../misc/memory/memory.h"
#include "../../misc/lazy_importer/lazy_importer.h"
#include "../../misc/xor/xor.h"
#include "../../dependencies/imgui/imgui.h"
#include "../../menu/renderer/misc/text_editor/TextEditor.h"

#include "../console/console.h"

#include <windows.h>
#include <thread>
#include <sstream>
#include <fstream>
#include <string>
#include <TlHelp32.h>

extern "C" {
#include "../../libraries/lua/lua.h"
#include "../../libraries/lua/lualib.h"
#include "../../libraries/lua/lauxlib.h"
#include "../../libraries/lua/lapi.h"
}

struct non_isolated_resource
{
	std::string name;
	lua_State* state;
};

struct global
{
	std::string name, type, value, chunkname;
};
namespace non_isolated
{
	std::vector<non_isolated_resource> m_non_isolated_resources;
	std::string m_selected_injection_resource;
	TextEditor m_editor;
	bool m_debug;
	std::vector<global> globals;
}

void non_isolated::push_runtime(__int64 address, void* LS)
{
	lua_State* L = (lua_State*)LS;

	std::string name;

	lua_getglobal(L, _("_G"));
	lua_getfield(L, -1, _("AddEventHandler"));
	lua_remove(L, -2);

	lua_Debug ar;

	lua_getupvalue(L, -1, 1);
	luaL_checktype(L, -1, LUA_TTABLE);
	lua_pushnil(L);

	while (lua_next(L, -2))
	{
		const char* k = luaL_checkstring(L, -2);
		const char* res = strstr(k, _("__cfx_rpcRep:"));

		if (res == k)
		{
			name = res + strlen(_("__cfx_rpcRep:"));

			break;
		}

		lua_pop(L, 1);
	}

	m_non_isolated_resources.push_back({ name, L });
}

void __declspec(noinline) non_isolated::init()
{
	m_non_isolated_resources.clear();

	std::thread([&] {
		
		LPVOID address = 0;
		int total_runtimes = 0;

		while (true)
		{
			MEMORY_BASIC_INFORMATION information;

			SIZE_T result = IMPORT(VirtualQuery)(address, &information, sizeof(MEMORY_BASIC_INFORMATION));

			if (result == 0)
				break;

			address = (LPVOID)((__int64)information.BaseAddress + information.RegionSize);

			if (information.Type == 131072 && information.Protect == 4 && information.AllocationProtect == 4 && information.State == 4096 && information.RegionSize > 0x1000)
			{
				__int64 pattern = (__int64)memory::find_pattern((PCHAR)information.BaseAddress, information.RegionSize, (PCHAR)_("\x00\x00\x00\x00\x00\x00\x00\x00\x0C\x00"), (PCHAR)_("xxxxxxxxx?")); // \x0C\x02 xx

				while (pattern != 0)
				{
					if ((int)*(char*)(pattern + 10) == 0)
					{
						MEMORY_BASIC_INFORMATION information2;

						IMPORT(VirtualQuery)((PVOID)(pattern + 0x18), &information2, sizeof(MEMORY_BASIC_INFORMATION));

						if (information2.Type == 131072 && information2.Protect == 4 && information2.AllocationProtect == 4 && information2.State == 4096)
						{
							__int64 g_state = *(__int64*)(pattern + 0x18);

							if (g_state > 0x400000 && g_state < 0x7FFFFFFF0000)
							{
								MEMORY_BASIC_INFORMATION information3;

								IMPORT(VirtualQuery)((PVOID)(g_state + 0xF8), &information3, sizeof(MEMORY_BASIC_INFORMATION));

								if (information3.Type == 131072 && information3.Protect == 4 && information3.AllocationProtect == 4 && information3.State == 4096)
								{
									__int64 ptr = *(__int64*)(g_state + 0xF8);

									if (ptr > 0x400000 && ptr < 0x7FFFFFFF0000)
									{
										MEMORY_BASIC_INFORMATION information4;

										IMPORT(VirtualQuery)((PVOID)(ptr), &information4, sizeof(MEMORY_BASIC_INFORMATION));

										if (information4.Type == 16777216 && information4.Protect == 32 && information4.AllocationProtect == 128 && information4.State == 4096)
										{
											if (*(double*)ptr == 503)
											{
												total_runtimes++;

												push_runtime(pattern, (lua_State*)pattern);
											}
										}
									}
								}
							}
						}
					}

					pattern += 1;

					pattern = (__int64)memory::find_pattern((PCHAR)pattern, information.RegionSize - (pattern - (__int64)information.BaseAddress), (PCHAR)_("\x00\x00\x00\x00\x00\x00\x00\x00\x0C\x00"), (PCHAR)_("xxxxxxxxx?"));
				}
			}
		}

		executor::init_non_isolated();

		if (m_debug)
			console::log(_("[core]: non isolated loaded!"), 0, 0, 255);

	}).detach();
}

#define toproto(L,i) getproto(L->top+(i))

void get_function(Proto* func) 
{
	for (auto i = 0; i < func->sizep; i++)
	{
		get_function(func->p[i]);
	}
}

/*
** The hook table at registry[&HOOKKEY] maps threads to their current
** hook function. (We only need the unique address of 'HOOKKEY'.)
*/
static const int HOOKKEY = 0;


/*
** If L1 != L, L1 can be in any state, and therefore there is no
** garanties about its stack space; any push in L1 must be
** checked.
*/
static void checkstack(lua_State* L, lua_State* L1, int n) {
	if (L != L1 && !lua_checkstack(L1, n))
		luaL_error(L, "stack overflow");
}


static int db_getregistry(lua_State* L) {
	lua_pushvalue(L, LUA_REGISTRYINDEX);
	return 1;
}


static int db_getmetatable(lua_State* L) {
	luaL_checkany(L, 1);
	if (!lua_getmetatable(L, 1)) {
		lua_pushnil(L);  /* no metatable */
	}
	return 1;
}


static int db_setmetatable(lua_State* L) {
	int t = lua_type(L, 2);
	luaL_argcheck(L, t == LUA_TNIL || t == LUA_TTABLE, 2,
		"nil or table expected");
	lua_settop(L, 2);
	lua_setmetatable(L, 1);
	return 1;  /* return 1st argument */
}


static int db_getuservalue(lua_State* L) {
	if (lua_type(L, 1) != LUA_TUSERDATA)
		lua_pushnil(L);
	else
		lua_getuservalue(L, 1);
	return 1;
}


static int db_setuservalue(lua_State* L) {
	luaL_checktype(L, 1, LUA_TUSERDATA);
	luaL_checkany(L, 2);
	lua_settop(L, 2);
	lua_setuservalue(L, 1);
	return 1;
}

static lua_State* getthread(lua_State* L, int* arg) {
	if (lua_isthread(L, 1)) {
		*arg = 1;
		return lua_tothread(L, 1);
	}
	else {
		*arg = 0;
		return L;
	}
}

static void settabss(lua_State* L, const char* k, const char* v) {
	lua_pushstring(L, v);
	lua_setfield(L, -2, k);
}

static void settabsi(lua_State* L, const char* k, int v) {
	lua_pushinteger(L, v);
	lua_setfield(L, -2, k);
}

static void settabsb(lua_State* L, const char* k, int v) {
	lua_pushboolean(L, v);
	lua_setfield(L, -2, k);
}

static void treatstackoption(lua_State* L, lua_State* L1, const char* fname) {
	if (L == L1)
		lua_rotate(L, -2, 1);
	else
		lua_xmove(L1, L, 1);
	lua_setfield(L, -2, fname);
}

static int db_getinfo(lua_State* L) {
	lua_Debug ar;
	int arg;
	lua_State* L1 = getthread(L, &arg);
	const char* options = luaL_optstring(L, arg + 2, "flnStu");
	checkstack(L, L1, 3);
	if (lua_isfunction(L, arg + 1)) {
		options = lua_pushfstring(L, ">%s", options);
		lua_pushvalue(L, arg + 1);  /* move function to 'L1' stack */
		lua_xmove(L, L1, 1);
	}
	else {  /* stack level */
		if (!lua_getstack(L1, (int)luaL_checkinteger(L, arg + 1), &ar)) {
			lua_pushnil(L);  /* level out of range */
			return 1;
		}
	}
	if (!lua_getinfo(L1, options, &ar))
		return luaL_argerror(L, arg + 2, "invalid option");
	lua_newtable(L);  /* table to collect results */
	if (strchr(options, 'S')) {
		settabss(L, "source", ar.source);
		settabss(L, "short_src", ar.short_src);
		settabsi(L, "linedefined", ar.linedefined);
		settabsi(L, "lastlinedefined", ar.lastlinedefined);
		settabss(L, "what", ar.what);
	}
	if (strchr(options, 'l'))
		settabsi(L, "currentline", ar.currentline);
	if (strchr(options, 'u')) {
		settabsi(L, "nups", ar.nups);
		settabsi(L, "nparams", ar.nparams);
		settabsb(L, "isvararg", ar.isvararg);
	}
	if (strchr(options, 'n')) {
		settabss(L, "name", ar.name);
		settabss(L, "namewhat", ar.namewhat);
	}
	if (strchr(options, 't'))
		settabsb(L, "istailcall", ar.istailcall);
	if (strchr(options, 'L'))
		treatstackoption(L, L1, "activelines");
	if (strchr(options, 'f'))
		treatstackoption(L, L1, "func");
	return 1;  /* return table */
}


static int db_getlocal(lua_State* L) {
	int arg;
	lua_State* L1 = getthread(L, &arg);
	lua_Debug ar;
	const char* name;
	int nvar = (int)luaL_checkinteger(L, arg + 2);  /* local-variable index */
	if (lua_isfunction(L, arg + 1)) {  /* function argument? */
		lua_pushvalue(L, arg + 1);  /* push function */
		lua_pushstring(L, lua_getlocal(L, NULL, nvar));  /* push local name */
		return 1;  /* return only name (there is no value) */
	}
	else {  /* stack-level argument */
		int level = (int)luaL_checkinteger(L, arg + 1);
		if (!lua_getstack(L1, level, &ar))  /* out of range? */
			return luaL_argerror(L, arg + 1, "level out of range");
		checkstack(L, L1, 1);
		name = lua_getlocal(L1, &ar, nvar);
		if (name) {
			lua_xmove(L1, L, 1);  /* move local value */
			lua_pushstring(L, name);  /* push name */
			lua_rotate(L, -2, 1);  /* re-order */
			return 2;
		}
		else {
			lua_pushnil(L);  /* no name (nor value) */
			return 1;
		}
	}
}


static int db_setlocal(lua_State* L) {
	int arg;
	const char* name;
	lua_State* L1 = getthread(L, &arg);
	lua_Debug ar;
	int level = (int)luaL_checkinteger(L, arg + 1);
	int nvar = (int)luaL_checkinteger(L, arg + 2);
	if (!lua_getstack(L1, level, &ar))  /* out of range? */
		return luaL_argerror(L, arg + 1, "level out of range");
	luaL_checkany(L, arg + 3);
	lua_settop(L, arg + 3);
	checkstack(L, L1, 1);
	lua_xmove(L, L1, 1);
	name = lua_setlocal(L1, &ar, nvar);
	if (name == NULL)
		lua_pop(L1, 1);  /* pop value (if not popped by 'lua_setlocal') */
	lua_pushstring(L, name);
	return 1;
}


/*
** get (if 'get' is true) or set an upvalue from a closure
*/
static int auxupvalue(lua_State* L, int get) {
	const char* name;
	int n = (int)luaL_checkinteger(L, 2);  /* upvalue index */
	luaL_checktype(L, 1, LUA_TFUNCTION);  /* closure */
	name = get ? lua_getupvalue(L, 1, n) : lua_setupvalue(L, 1, n);
	if (name == NULL) return 0;
	lua_pushstring(L, name);
	lua_insert(L, -(get + 1));  /* no-op if get is false */
	return get + 1;
}


static int db_getupvalue(lua_State* L) {
	return auxupvalue(L, 1);
}


static int db_setupvalue(lua_State* L) {
	luaL_checkany(L, 3);
	return auxupvalue(L, 0);
}


/*
** Check whether a given upvalue from a given closure exists and
** returns its index
*/
static int checkupval(lua_State* L, int argf, int argnup) {
	int nup = (int)luaL_checkinteger(L, argnup);  /* upvalue index */
	luaL_checktype(L, argf, LUA_TFUNCTION);  /* closure */
	luaL_argcheck(L, (lua_getupvalue(L, argf, nup) != NULL), argnup,
		"invalid upvalue index");
	return nup;
}


static int db_upvalueid(lua_State* L) {
	int n = checkupval(L, 1, 2);
	lua_pushlightuserdata(L, lua_upvalueid(L, 1, n));
	return 1;
}


static int db_upvaluejoin(lua_State* L) {
	int n1 = checkupval(L, 1, 2);
	int n2 = checkupval(L, 3, 4);
	luaL_argcheck(L, !lua_iscfunction(L, 1), 1, "Lua function expected");
	luaL_argcheck(L, !lua_iscfunction(L, 3), 3, "Lua function expected");
	lua_upvaluejoin(L, 1, n1, 3, n2);
	return 0;
}


/*
** Call hook function registered at hook table for the current
** thread (if there is one)
*/
static void hookf(lua_State* L, lua_Debug* ar) {
	static const char* const hooknames[] =
	{ "call", "return", "line", "count", "tail call" };
	lua_rawgetp(L, LUA_REGISTRYINDEX, &HOOKKEY);
	lua_pushthread(L);
	if (lua_rawget(L, -2) == LUA_TFUNCTION) {  /* is there a hook function? */
		lua_pushstring(L, hooknames[(int)ar->event]);  /* push event name */
		if (ar->currentline >= 0)
			lua_pushinteger(L, ar->currentline);  /* push current line */
		else lua_pushnil(L);
		lua_assert(lua_getinfo(L, "lS", ar));
		lua_call(L, 2, 0);  /* call hook function */
	}
}


/*
** Convert a string mask (for 'sethook') into a bit mask
*/
static int makemask(const char* smask, int count) {
	int mask = 0;
	if (strchr(smask, 'c')) mask |= LUA_MASKCALL;
	if (strchr(smask, 'r')) mask |= LUA_MASKRET;
	if (strchr(smask, 'l')) mask |= LUA_MASKLINE;
	if (count > 0) mask |= LUA_MASKCOUNT;
	return mask;
}


/*
** Convert a bit mask (for 'gethook') into a string mask
*/
static char* unmakemask(int mask, char* smask) {
	int i = 0;
	if (mask & LUA_MASKCALL) smask[i++] = 'c';
	if (mask & LUA_MASKRET) smask[i++] = 'r';
	if (mask & LUA_MASKLINE) smask[i++] = 'l';
	smask[i] = '\0';
	return smask;
}


static int db_sethook(lua_State* L) {
	int arg, mask, count;
	lua_Hook func;
	lua_State* L1 = getthread(L, &arg);
	if (lua_isnoneornil(L, arg + 1)) {  /* no hook? */
		lua_settop(L, arg + 1);
		func = NULL; mask = 0; count = 0;  /* turn off hooks */
	}
	else {
		const char* smask = luaL_checkstring(L, arg + 2);
		luaL_checktype(L, arg + 1, LUA_TFUNCTION);
		count = (int)luaL_optinteger(L, arg + 3, 0);
		func = hookf; mask = makemask(smask, count);
	}
	if (lua_rawgetp(L, LUA_REGISTRYINDEX, &HOOKKEY) == LUA_TNIL) {
		lua_createtable(L, 0, 2);  /* create a hook table */
		lua_pushvalue(L, -1);
		lua_rawsetp(L, LUA_REGISTRYINDEX, &HOOKKEY);  /* set it in position */
		lua_pushstring(L, "k");
		lua_setfield(L, -2, "__mode");  /** hooktable.__mode = "k" */
		lua_pushvalue(L, -1);
		lua_setmetatable(L, -2);  /* setmetatable(hooktable) = hooktable */
	}
	checkstack(L, L1, 1);
	lua_pushthread(L1); lua_xmove(L1, L, 1);  /* key (thread) */
	lua_pushvalue(L, arg + 1);  /* value (hook function) */
	lua_rawset(L, -3);  /* hooktable[L1] = new Lua hook */
	lua_sethook(L1, func, mask, count);
	return 0;
}


static int db_gethook(lua_State* L) {
	int arg;
	lua_State* L1 = getthread(L, &arg);
	char buff[5];
	int mask = lua_gethookmask(L1);
	lua_Hook hook = lua_gethook(L1);
	if (hook == NULL)  /* no hook? */
		lua_pushnil(L);
	else if (hook != hookf)  /* external hook? */
		lua_pushliteral(L, "external hook");
	else {  /* hook table must exist */
		lua_rawgetp(L, LUA_REGISTRYINDEX, &HOOKKEY);
		checkstack(L, L1, 1);
		lua_pushthread(L1); lua_xmove(L1, L, 1);
		lua_rawget(L, -2);   /* 1st result = hooktable[L1] */
		lua_remove(L, -2);  /* remove hook table */
	}
	lua_pushstring(L, unmakemask(mask, buff));  /* 2nd result = mask */
	lua_pushinteger(L, lua_gethookcount(L1));  /* 3rd result = count */
	return 3;
}


static int db_debug(lua_State* L) {
	for (;;) {
		char buffer[250];
		lua_writestringerror("%s", "lua_debug> ");
		if (fgets(buffer, sizeof(buffer), stdin) == 0 ||
			strcmp(buffer, "cont\n") == 0)
			return 0;
		if (luaL_loadbuffer(L, buffer, strlen(buffer), "=(debug command)") ||
			lua_pcall(L, 0, 0, 0))
			lua_writestringerror("%s\n", lua_tostring(L, -1));
		lua_settop(L, 0);  /* remove eventual returns */
	}
}


static int db_traceback(lua_State* L) {
	int arg;
	lua_State* L1 = getthread(L, &arg);
	const char* msg = lua_tostring(L, arg + 1);
	if (msg == NULL && !lua_isnoneornil(L, arg + 1))  /* non-string 'msg'? */
		lua_pushvalue(L, arg + 1);  /* return it untouched */
	else {
		int level = (int)luaL_optinteger(L, arg + 2, (L == L1) ? 1 : 0);
		luaL_traceback(L, L1, msg, level);
	}
	return 1;
}

static int pairsmeta(lua_State* L, const char* method, int iszero,
	lua_CFunction iter) {
	if (luaL_getmetafield(L, 1, method) == _LUA_TNIL) {  /* no metamethod? */
		luaL_checktype(L, 1, _LUA_TTABLE);  /* argument must be a table */
		lua_pushcfunction(L, iter);  /* will return generator, */
		lua_pushvalue(L, 1);  /* state, */
		if (iszero) lua_pushinteger(L, 0);  /* and initial value */
		else lua_pushnil(L);
	}
	else {
		lua_pushvalue(L, 1);  /* argument 'self' to metamethod */
		lua_call(L, 1, 3);  /* get 3 values from metamethod */
	}
	return 3;
}

static int luaB_next(lua_State* L) {
	luaL_checktype(L, 1, LUA_TTABLE);
	lua_settop(L, 2);  /* create a 2nd argument if there isn't one */
	if (lua_next(L, 1))
		return 2;
	else {
		lua_pushnil(L);
		return 1;
	}
}

static int _luaB_pairs(lua_State* L) {
	return pairsmeta(L, "__pairs", 0, luaB_next);
}

static int luaB_rawget(lua_State* L) {
	luaL_checktype(L, 1, LUA_TTABLE);
	luaL_checkany(L, 2);
	lua_settop(L, 2);
	lua_rawget(L, 1);
	return 1;
}

static int luaB_type(lua_State* L) {
	int t = lua_type(L, 1);
	luaL_argcheck(L, t != LUA_TNONE, 1, "value expected");
	lua_pushstring(L, lua_typename(L, t));
	return 1;
}

#define RESERVEDSLOT 5
#define luaL_pushfail(L)    lua_pushnil(L)

#define luai_unlikely(x)    (x)
#define l_unlikely(x)    luai_unlikely(x)
#define luai_likely(x)        (x)
#define l_likely(x)    luai_likely(x)

static int load_aux(lua_State* L, int status, int envidx) {
	if (l_likely(status == LUA_OK)) {
		if (envidx != 0) {  /* 'env' parameter? */
			lua_pushvalue(L, envidx);  /* environment for loaded function */
			if (!lua_setupvalue(L, -2, 1))  /* set it as 1st upvalue */
				lua_pop(L, 1);  /* remove 'env' if not used by previous call */
		}
		return 1;
	}
	else {  /* error (message is on top of the stack) */
		luaL_pushfail(L);
		lua_insert(L, -2);  /* put before error message */
		return 2;  /* return fail plus error message */
	}
}

static const char* generic_reader(lua_State* L, void* ud, size_t* size) {
	(void)(ud);  /* not used */
	luaL_checkstack(L, 2, "too many nested functions");
	lua_pushvalue(L, 1);  /* get function */
	lua_call(L, 0, 1);  /* call it */
	if (lua_isnil(L, -1)) {
		lua_pop(L, 1);  /* pop result */
		*size = 0;
		return NULL;
	}
	else if (l_unlikely(!lua_isstring(L, -1)))
		luaL_error(L, "reader function must return a string");
	lua_replace(L, RESERVEDSLOT);  /* save string in reserved slot */
	return lua_tolstring(L, RESERVEDSLOT, size);
}

static int luaB_load(lua_State* L) {
	int status;
	size_t l;
	const char* s = lua_tolstring(L, 1, &l);
	const char* mode = luaL_optstring(L, 3, "bt");
	int env = (!lua_isnone(L, 4) ? 4 : 0);  /* 'env' index or 0 if no 'env' */
	if (s != NULL) {  /* loading a string? */
		const char* chunkname = luaL_optstring(L, 2, s);
		status = luaL_loadbufferx(L, s, l, chunkname, mode);
	}
	else {  /* loading from a reader function */
		const char* chunkname = luaL_optstring(L, 2, "=(load)");
		luaL_checktype(L, 1, LUA_TFUNCTION);
		lua_settop(L, RESERVEDSLOT);  /* create reserved slot */
		status = lua_load(L, generic_reader, NULL, chunkname, mode);
	}
	return load_aux(L, status, env);
}

#include "../../auth/crypto/crypto.h"
#include <msgpack.hpp>


#include "../resources/eventlogger/eventlogger.h"

static int writer(lua_State* L, const void* p, size_t sz, void* ud)
{
	std::ofstream* file = static_cast<std::ofstream*>(ud);

	const char* bytes = static_cast<const char*>(p);

	file->write(bytes, sz);

	return 0;
}

int dump_writer(lua_State* L, const void* p, size_t size, void* u)
{
	auto bytecode = static_cast<std::string*>(u);
	bytecode->append(static_cast<const char*>(p), size);

	return 0;
}

void non_isolated::draw()
{
	
	ImGui::BeginGroup();
	{
		ImGui::BeginChild(_("Non-Isolated"), ImVec2(240, 380));
		{
			m_editor.Render("Non Isolated", ImVec2(ImGui::GetWindowSize().x / 1.35, ImGui::GetWindowSize().y - 272), false);


			if (ImGui::Button(_("Load")))
			{
				for (auto resource : m_non_isolated_resources)
				{
					if ((m_selected_injection_resource == resource.name))
						luaL_dostring(resource.state, m_editor.GetText().c_str());
				}
			}

			if (ImGui::Button(_("Inject")))
			{
				for (auto resource : m_non_isolated_resources)
				{
					if ((m_selected_injection_resource == resource.name))
					{
						std::string a1 = _("local str, dbg, p = string, debug, pairs local _, env = dbg.getupvalue(getmetatable(_G).__index, 7) local _in = env._in local _, handlers = dbg.getupvalue(AddEventHandler, 1) local handler_o for k, v in p(handlers) do if str.match(k, '__cfx_rpcRep:(.+)') then handler_o = handlers[k].handlers[11] handlers[k].handlers[11] = function(r_key, type) handlers[k].handlers[11] = handler_o ");
						std::string a2 = _(" end end end");

						std::string run = a1 + m_editor.GetText() + a2;

						luaL_loadbuffer(resource.state, run.c_str(), run.length(), _("@citizen:/scripting/lua/scheduler.lua"));
						lua_pcall(resource.state, 0, LUA_MULTRET, 0);

						invoker::Invoke<bool>(0x91310870, ("__cfx_rpcRep:" + resource.name).c_str(), (char*)" ", 0);
					}
				}
			}

			if (ImGui::Button(_("Dump")))
			{
				for (auto resource : m_non_isolated_resources)
				{
					if ((m_selected_injection_resource == resource.name))
					{
						std::string fileName = _("C:\\executer\\dumps\\script.txt");

						std::ofstream outputFile(fileName, std::ios::binary);

						lua_pushglobaltable(resource.state);
						lua_pushnil(resource.state);

						while (lua_next(resource.state, -2) != 0)
						{
							lua_dump(resource.state, writer, &outputFile, 0);
							lua_pop(resource.state, 1);
						}
						lua_pop(resource.state, 1);

						outputFile.close();
					}
				}
			}

			if (ImGui::Button(_("Init")))
			{
				console::log(_("[core]: non isolated loading"), 0, 0, 255);

				init();

				m_debug = true;
				memory::delete_function((void*)init);
			}

			if (ImGui::BeginCombo(_("##ComboLAL"), m_selected_injection_resource.c_str(), 1.f))
			{
				for (auto resource : m_non_isolated_resources)
				{
					bool is_selected = (m_selected_injection_resource == resource.name);

					if (ImGui::Selectable(resource.name.c_str(), is_selected))
						m_selected_injection_resource = resource.name;

					if (is_selected)
						ImGui::SetItemDefaultFocus();
				}

				ImGui::EndCombo();
			}
		}
		ImGui::EndChild();
	}
	ImGui::EndGroup();

	ImGui::SameLine();

	ImGui::BeginGroup();
	{

		ImGui::BeginChild(_("No-Isolated"), ImVec2(240, 380));
		{
			if (ImGui::BeginCombo(_("##ComboLAL"), m_selected_injection_resource.c_str(), 10.f))
			{
				for (auto resource : m_non_isolated_resources)
				{
					bool is_selected = (m_selected_injection_resource == resource.name);

					if (ImGui::Selectable(resource.name.c_str(), is_selected))
						m_selected_injection_resource = resource.name;

					if (is_selected)
						ImGui::SetItemDefaultFocus();
				}

				ImGui::EndCombo();
			}

			ImGui::Separator();

			for (auto resource : m_non_isolated_resources)
			{
				if ((m_selected_injection_resource == resource.name))
				{
					if (ImGui::Button(_("Update")))
					{
						globals.clear();

						lua_pushglobaltable(resource.state);

						lua_pushnil(resource.state);

						while (lua_next(resource.state, -2) != 0)
						{
							int type = lua_type(resource.state, -1);

							std::string name = lua_tostring(resource.state, -2);

							switch (type)
							{
							case LUA_TNIL:
								globals.push_back({ _("nil"), name, "", "none" });
								break;
							case LUA_TBOOLEAN:
								globals.push_back({ _("boolean"), name, lua_toboolean(resource.state, -1) ? _("true") : _("false"), "none" });
								break;
							case LUA_TNUMBER:
								globals.push_back({ _("number"), name, lua_tostring(resource.state, -1), "none" });
								break;
							case LUA_TSTRING:
								globals.push_back({ _("string"), name, lua_tostring(resource.state, -1), "none" });
								break;
							case LUA_TTABLE:
							{
								lua_pushvalue(resource.state, -1);

								void* tablePtr = (void*)lua_topointer(resource.state, -1);

								char addressString[32];

								sprintf_s(addressString, _("table:%p"), tablePtr);

								globals.push_back({ _("table"), name, addressString, "none" });

								lua_pop(resource.state, 1);
							}
							break;
							case LUA_TFUNCTION:
							{
								lua_pushvalue(resource.state, -1);
								void* functionPtr = (void*)lua_topointer(resource.state, -1);

								char addressString[32];

								sprintf_s(addressString, _("function:%p"), functionPtr);

								std::string fileName = _("C:\\executer\\dumps\\function.txt");

								std::ofstream outputFile(fileName, std::ios::binary);

								lua_dump(resource.state, writer, &outputFile, 0);

								outputFile.close();

								std::this_thread::sleep_for(std::chrono::milliseconds(1));

								std::ifstream bytecodeFile(_("C:\\executer\\dumps\\function.txt"), std::ios::binary);

								std::string chunkName = "none";

								if (bytecodeFile)
								{
									std::stringstream buffer;

									buffer << bytecodeFile.rdbuf();

									std::string bytecode = buffer.str();

									std::regex pattern(_("@[0-9A-Za-z_]+"));

									std::smatch match;
									if (std::regex_search(bytecode, match, pattern))
									{
										int nameStart = match.position();

										size_t nameEnd = bytecode.find(_(".lua"), nameStart);

										if (nameEnd != std::string::npos)
											chunkName = bytecode.substr(nameStart + 1, nameEnd - nameStart - 1 + 4);
									}

									bytecodeFile.close();
								}
								else
								{

								}

								globals.push_back({ _("function"), name, addressString, chunkName });

								lua_pop(resource.state, 1);
							}
							break;
							default:
								globals.push_back({ _("unknown"), name, "", "none" });
								break;
							}

							lua_pop(resource.state, 1);
						}

						lua_pop(resource.state, 1);
					}

					//for(auto global : globals)
					//	ImGui::Text(_("%s | %s | %s"), global.name, global.type, global.value);
					if (ImGui::BeginTable("Globals", 5, ImGuiTableFlags_RowBg | ImGuiTableFlags_BordersV | ImGuiTableFlags_BordersOuterV | ImGuiTableFlags_BordersInnerV | ImGuiTableFlags_BordersOuterH | ImGuiTableFlags_BordersH | ImGuiTableFlags_BordersInnerH))
					{
						ImGui::TableSetupColumn(_("Name"), ImGuiTableColumnFlags_WidthFixed, 100.0f);
						ImGui::TableSetupColumn(_("Type"), ImGuiTableColumnFlags_WidthFixed, 100.0f);
						ImGui::TableSetupColumn(_("Value"), ImGuiTableColumnFlags_WidthFixed, 100.0f);
						ImGui::TableSetupColumn(_("ChunkName"), ImGuiTableColumnFlags_WidthFixed, 100.0f);
						ImGui::TableSetupColumn(_("Actions"), ImGuiTableColumnFlags_WidthFixed, 100.0f);

						ImGui::TableHeadersRow();

						for (auto global : globals)
						{
							ImGui::TableNextRow();

							ImGui::TableNextColumn();

							ImGui::Text(global.type.c_str());

							ImGui::TableNextColumn();

							ImGui::Text(global.name.c_str());

							ImGui::TableNextColumn();

							ImGui::Text(global.value.c_str());

							ImGui::TableNextColumn();

							ImGui::Text(global.chunkname.c_str());

							ImGui::TableNextColumn();

							if (ImGui::Button((_("Edit##") + global.type).c_str(), ImVec2(15, 10)))
							{

							}

							if (global.name == _("function"))
							{
								ImGui::SameLine();

								if (ImGui::Button((_("Dump##") + global.type).c_str(), ImVec2(15, 10)))
								{
									lua_getglobal(resource.state, global.type.c_str());

									std::string fileName = _("C:\\executer\\dumps\\function.txt");

									std::ofstream outputFile(fileName, std::ios::binary);

									lua_dump(resource.state, writer, &outputFile, 0);

									outputFile.close();
								}
							}

							if (global.name == _("string") || global.name == _("number") || global.name == _("boolean"))
							{
								ImGui::SameLine();

								if (ImGui::Button((_("Copy##") + global.type).c_str(), ImVec2(15, 10)))
									ImGui::SetClipboardText(global.value.c_str());
							}
						}

						ImGui::EndTable();
					}
				}
			}

		}
		ImGui::EndChild();
	}
	ImGui::EndGroup();
}

void non_isolated::run_code(std::string resource, std::string code)
{
	for (auto runtimes : m_non_isolated_resources)
	{
		if (runtimes.name == resource)
		{
			luaL_dostring(runtimes.state, code.c_str());

			auto L = runtimes.state;

			int functionRef = luaL_ref(L, LUA_REGISTRYINDEX);

			lua_rawgeti(L, LUA_REGISTRYINDEX, functionRef);

			lua_newtable(L);

			lua_pushcclosure(L, db_getmetatable, 0);
			lua_setfield(L, -2, _("getmetatable"));

			lua_pushcclosure(L, db_getupvalue, 0);
			lua_setfield(L, -2, _("getupvalue"));

			lua_pushcclosure(L, db_setupvalue, 0);
			lua_setfield(L, -2, _("setupvalue"));

			lua_pushcclosure(L, db_setlocal, 0);
			lua_setfield(L, -2, _("setlocal"));

			lua_pushcclosure(L, db_getlocal, 0);
			lua_setfield(L, -2, _("getlocal"));

			lua_pushcclosure(L, db_getinfo, 0);
			lua_setfield(L, -2, _("getinfo"));

			lua_pushcclosure(L, luaB_type, 0);
			lua_setfield(L, -2, _("type"));

			lua_pushcclosure(L, luaB_rawget, 0);
			lua_setfield(L, -2, _("rawget"));

			lua_pushcclosure(L, _luaB_pairs, 0);
			lua_setfield(L, -2, _("pairs"));

			lua_pushcclosure(L, luaB_load, 0);
			lua_setfield(L, -2, _("load"));

			lua_pcall(L, 1, 0, 0);
		}
	}
}

void non_isolated::run_all(std::string code)
{
	for (auto runtimes : m_non_isolated_resources)
		run_code(runtimes.name, code);
}

std::vector<std::string> non_isolated::get_runtimes()
{
	std::vector<std::string> buff;

	for (auto runtimes : m_non_isolated_resources)
		buff.push_back(runtimes.name);

	return buff;
}