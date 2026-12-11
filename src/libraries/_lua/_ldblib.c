/*
** $Id: ldblib.c,v 1.149 2015/02/19 17:06:21 roberto Exp $
** Interface from Lua to its debug API
** See Copyright Notice in lua.h
*/

#define _ldblib_c
#define _LUA_LIB

#include "_lprefix.h"


#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "_lua.h"

#include "_lauxlib.h"
#include "_lualib.h"


/*
** The hook table at registry[&_HOOKKEY] maps threads to their current
** hook function. (We only need the unique address of '_HOOKKEY'.)
*/
static const int _HOOKKEY = 0;


/*
** If L1 != L, L1 can be in any state, and therefore there is no
** garanties about its stack space; any push in L1 must be
** checked.
*/
static void _checkstack (_lua_State *L, _lua_State *L1, int n) {
  if (L != L1 && !_lua_checkstack(L1, n))
    _luaL_error(L, "stack overflow");
}


static int _db_getregistry (_lua_State *L) {
  _lua_pushvalue(L, _LUA_REGISTRYINDEX);
  return 1;
}


static int _db_getmetatable (_lua_State *L) {
  _luaL_checkany(L, 1);
  if (!_lua_getmetatable(L, 1)) {
    _lua_pushnil(L);  /* no metatable */
  }
  return 1;
}


static int _db_setmetatable (_lua_State *L) {
  int t = _lua_type(L, 2);
  _luaL_argcheck(L, t == _LUA_TNIL || t == _LUA_TTABLE, 2,
                    "nil or table expected");
  _lua_settop(L, 2);
  _lua_setmetatable(L, 1);
  return 1;  /* return 1st argument */
}


static int _db_getuservalue (_lua_State *L) {
  if (_lua_type(L, 1) != _LUA_TUSERDATA)
    _lua_pushnil(L);
  else
    _lua_getuservalue(L, 1);
  return 1;
}


static int _db_setuservalue (_lua_State *L) {
  _luaL_checktype(L, 1, _LUA_TUSERDATA);
  _luaL_checkany(L, 2);
  _lua_settop(L, 2);
  _lua_setuservalue(L, 1);
  return 1;
}


/*
** Auxiliary function used by several library functions: _check for
** an optional thread as function's first argument and set 'arg' with
** 1 if this argument is present (so that functions can skip it to
** access their other arguments)
*/
static _lua_State *_getthread (_lua_State *L, int *arg) {
  if (_lua_isthread(L, 1)) {
    *arg = 1;
    return _lua_tothread(L, 1);
  }
  else {
    *arg = 0;
    return L;  /* function will operate over current thread */
  }
}


/*
** Variations of 'lua_settable', used by '_db_getinfo' to put results
** from '_lua_getinfo' into result table. Key is always a string;
** value can be a string, an int, or a boolean.
*/
static void _settabss (_lua_State *L, const char *k, const char *v) {
  _lua_pushstring(L, v);
  _lua_setfield(L, -2, k);
}

static void _settabsi (_lua_State *L, const char *k, int v) {
  _lua_pushinteger(L, v);
  _lua_setfield(L, -2, k);
}

static void _settabsb (_lua_State *L, const char *k, int v) {
  _lua_pushboolean(L, v);
  _lua_setfield(L, -2, k);
}


/*
** In function '_db_getinfo', the call to '_lua_getinfo' may push
** results on the stack; later it creates the result table to put
** these objects. Function '_treatstackoption' puts the result from
** '_lua_getinfo' on top of the result table so that it can call
** 'lua_setfield'.
*/
static void _treatstackoption (_lua_State *L, _lua_State *L1, const char *fname) {
  if (L == L1)
    _lua_rotate(L, -2, 1);  /* exchange object and table */
  else
    _lua_xmove(L1, L, 1);  /* move object to the "main" stack */
  _lua_setfield(L, -2, fname);  /* put object into table */
}


/*
** Calls '_lua_getinfo' and collects all results in a new table.
** L1 needs stack space for an optional input (function) plus
** two optional outputs (function and line table) from function
** '_lua_getinfo'.
*/
static int _db_getinfo (_lua_State *L) {
  _lua_Debug ar;
  int arg;
  _lua_State *L1 = _getthread(L, &arg);
  const char *options = _luaL_optstring(L, arg+2, "flnStu");
  _checkstack(L, L1, 3);
  if (_lua_isfunction(L, arg + 1)) {  /* info about a function? */
    options = _lua_pushfstring(L, ">%s", options);  /* add '>' to 'options' */
    _lua_pushvalue(L, arg + 1);  /* move function to 'L1' stack */
    _lua_xmove(L, L1, 1);
  }
  else {  /* stack level */
    if (!_lua_getstack(L1, (int)_luaL_checkinteger(L, arg + 1), &ar)) {
      _lua_pushnil(L);  /* level out of range */
      return 1;
    }
  }
  if (!_lua_getinfo(L1, options, &ar))
    return _luaL_argerror(L, arg+2, "invalid option");
  _lua_newtable(L);  /* table to collect results */
  if (strchr(options, 'S')) {
    _settabss(L, "source", ar.source);
    _settabss(L, "short_src", ar.short_src);
    _settabsi(L, "linedefined", ar.linedefined);
    _settabsi(L, "lastlinedefined", ar.lastlinedefined);
    _settabss(L, "what", ar.what);
  }
  if (strchr(options, 'l'))
    _settabsi(L, "currentline", ar.currentline);
  if (strchr(options, 'u')) {
    _settabsi(L, "nups", ar.nups);
    _settabsi(L, "nparams", ar.nparams);
    _settabsb(L, "isvararg", ar.isvararg);
  }
  if (strchr(options, 'n')) {
    _settabss(L, "name", ar.name);
    _settabss(L, "namewhat", ar.namewhat);
  }
  if (strchr(options, 't'))
    _settabsb(L, "istailcall", ar.istailcall);
  if (strchr(options, 'L'))
    _treatstackoption(L, L1, "activelines");
  if (strchr(options, 'f'))
    _treatstackoption(L, L1, "func");
  return 1;  /* return table */
}


static int _db_getlocal (_lua_State *L) {
  int arg;
  _lua_State *L1 = _getthread(L, &arg);
  _lua_Debug ar;
  const char *name;
  int nvar = (int)_luaL_checkinteger(L, arg + 2);  /* local-variable index */
  if (_lua_isfunction(L, arg + 1)) {  /* function argument? */
    _lua_pushvalue(L, arg + 1);  /* push function */
    _lua_pushstring(L, _lua_getlocal(L, NULL, nvar));  /* push local name */
    return 1;  /* return only name (there is no value) */
  }
  else {  /* stack-level argument */
    int level = (int)_luaL_checkinteger(L, arg + 1);
    if (!_lua_getstack(L1, level, &ar))  /* out of range? */
      return _luaL_argerror(L, arg+1, "level out of range");
    _checkstack(L, L1, 1);
    name = _lua_getlocal(L1, &ar, nvar);
    if (name) {
      _lua_xmove(L1, L, 1);  /* move local value */
      _lua_pushstring(L, name);  /* push name */
      _lua_rotate(L, -2, 1);  /* re-order */
      return 2;
    }
    else {
      _lua_pushnil(L);  /* no name (nor value) */
      return 1;
    }
  }
}


static int _db_setlocal (_lua_State *L) {
  int arg;
  const char *name;
  _lua_State *L1 = _getthread(L, &arg);
  _lua_Debug ar;
  int level = (int)_luaL_checkinteger(L, arg + 1);
  int nvar = (int)_luaL_checkinteger(L, arg + 2);
  if (!_lua_getstack(L1, level, &ar))  /* out of range? */
    return _luaL_argerror(L, arg+1, "level out of range");
  _luaL_checkany(L, arg+3);
  _lua_settop(L, arg+3);
  _checkstack(L, L1, 1);
  _lua_xmove(L, L1, 1);
  name = _lua_setlocal(L1, &ar, nvar);
  if (name == NULL)
    _lua_pop(L1, 1);  /* pop value (if not popped by '_lua_setlocal') */
  _lua_pushstring(L, name);
  return 1;
}


/*
** get (if 'get' is true) or set an upvalue from a closure
*/
static int _auxupvalue (_lua_State *L, int get) {
  const char *name;
  int n = (int)_luaL_checkinteger(L, 2);  /* upvalue index */
  _luaL_checktype(L, 1, _LUA_TFUNCTION);  /* closure */
  name = get ? _lua_getupvalue(L, 1, n) : _lua_setupvalue(L, 1, n);
  if (name == NULL) return 0;
  _lua_pushstring(L, name);
  _lua_insert(L, -(get+1));  /* no-op if get is false */
  return get + 1;
}


static int _db_getupvalue (_lua_State *L) {
  return _auxupvalue(L, 1);
}


static int _db_setupvalue (_lua_State *L) {
  _luaL_checkany(L, 3);
  return _auxupvalue(L, 0);
}


/*
** Check whether a given upvalue from a given closure exists and
** returns its index
*/
static int _checkupval (_lua_State *L, int argf, int argnup) {
  int nup = (int)_luaL_checkinteger(L, argnup);  /* upvalue index */
  _luaL_checktype(L, argf, _LUA_TFUNCTION);  /* closure */
  _luaL_argcheck(L, (_lua_getupvalue(L, argf, nup) != NULL), argnup,
                   "invalid upvalue index");
  return nup;
}


static int _db_upvalueid (_lua_State *L) {
  int n = _checkupval(L, 1, 2);
  _lua_pushlightuserdata(L, _lua_upvalueid(L, 1, n));
  return 1;
}


static int _db_upvaluejoin (_lua_State *L) {
  int n1 = _checkupval(L, 1, 2);
  int n2 = _checkupval(L, 3, 4);
  _luaL_argcheck(L, !_lua_iscfunction(L, 1), 1, "Lua function expected");
  _luaL_argcheck(L, !_lua_iscfunction(L, 3), 3, "Lua function expected");
  _lua_upvaluejoin(L, 1, n1, 3, n2);
  return 0;
}


/*
** Call hook function registered at hook table for the current
** thread (if there is one)
*/
static void _hookf (_lua_State *L, _lua_Debug *ar) {
  static const char *const hooknames[] =
    {"call", "return", "line", "count", "tail call"};
  _lua_rawgetp(L, _LUA_REGISTRYINDEX, &_HOOKKEY);
  _lua_pushthread(L);
  if (_lua_rawget(L, -2) == _LUA_TFUNCTION) {  /* is there a hook function? */
    _lua_pushstring(L, hooknames[(int)ar->event]);  /* push event name */
    if (ar->currentline >= 0)
      _lua_pushinteger(L, ar->currentline);  /* push current line */
    else _lua_pushnil(L);
    _lua_assert(_lua_getinfo(L, "lS", ar));
    _lua_call(L, 2, 0);  /* call hook function */
  }
}


/*
** Convert a string _mask (for 'sethook') into a bit _mask
*/
static int _makemask (const char *smask, int count) {
  int _mask = 0;
  if (strchr(smask, 'c')) _mask |= _LUA_MASKCALL;
  if (strchr(smask, 'r')) _mask |= _LUA_MASKRET;
  if (strchr(smask, 'l')) _mask |= _LUA_MASKLINE;
  if (count > 0) _mask |= _LUA_MASKCOUNT;
  return _mask;
}


/*
** Convert a bit _mask (for 'gethook') into a string _mask
*/
static char *_unmakemask (int _mask, char *smask) {
  int i = 0;
  if (_mask & _LUA_MASKCALL) smask[i++] = 'c';
  if (_mask & _LUA_MASKRET) smask[i++] = 'r';
  if (_mask & _LUA_MASKLINE) smask[i++] = 'l';
  smask[i] = '\0';
  return smask;
}


static int _db_sethook (_lua_State *L) {
  int arg, _mask, count;
  _lua_Hook func;
  _lua_State *L1 = _getthread(L, &arg);
  if (_lua_isnoneornil(L, arg+1)) {  /* no hook? */
    _lua_settop(L, arg+1);
    func = NULL; _mask = 0; count = 0;  /* turn off hooks */
  }
  else {
    const char *smask = _luaL_checkstring(L, arg+2);
    _luaL_checktype(L, arg+1, _LUA_TFUNCTION);
    count = (int)_luaL_optinteger(L, arg + 3, 0);
    func = _hookf; _mask = _makemask(smask, count);
  }
  if (_lua_rawgetp(L, _LUA_REGISTRYINDEX, &_HOOKKEY) == _LUA_TNIL) {
    _lua_createtable(L, 0, 2);  /* create a hook table */
    _lua_pushvalue(L, -1);
    _lua_rawsetp(L, _LUA_REGISTRYINDEX, &_HOOKKEY);  /* set it in position */
    _lua_pushstring(L, "k");
    _lua_setfield(L, -2, "__mode");  /** hooktable.__mode = "k" */
    _lua_pushvalue(L, -1);
    _lua_setmetatable(L, -2);  /* setmetatable(hooktable) = hooktable */
  }
  _checkstack(L, L1, 1);
  _lua_pushthread(L1); _lua_xmove(L1, L, 1);  /* key (thread) */
  _lua_pushvalue(L, arg + 1);  /* value (hook function) */
  _lua_rawset(L, -3);  /* hooktable[L1] = new Lua hook */
  _lua_sethook(L1, func, _mask, count);
  return 0;
}


static int _db_gethook (_lua_State *L) {
  int arg;
  _lua_State *L1 = _getthread(L, &arg);
  char buff[5];
  int _mask = _lua_gethookmask(L1);
  _lua_Hook hook = _lua_gethook(L1);
  if (hook == NULL)  /* no hook? */
    _lua_pushnil(L);
  else if (hook != _hookf)  /* external hook? */
    _lua_pushliteral(L, "external hook");
  else {  /* hook table must exist */
    _lua_rawgetp(L, _LUA_REGISTRYINDEX, &_HOOKKEY);
    _checkstack(L, L1, 1);
    _lua_pushthread(L1); _lua_xmove(L1, L, 1);
    _lua_rawget(L, -2);   /* 1st result = hooktable[L1] */
    _lua_remove(L, -2);  /* remove hook table */
  }
  _lua_pushstring(L, _unmakemask(_mask, buff));  /* 2nd result = _mask */
  _lua_pushinteger(L, _lua_gethookcount(L1));  /* 3rd result = count */
  return 3;
}


static int _db_debug (_lua_State *L) {
  for (;;) {
    char buffer[250];
    _lua_writestringerror("%s", "lua_debug> ");
    if (fgets(buffer, sizeof(buffer), stdin) == 0 ||
        strcmp(buffer, "cont\n") == 0)
      return 0;
    if (_luaL_loadbuffer(L, buffer, strlen(buffer), "=(debug command)") ||
        _lua_pcall(L, 0, 0, 0))
      _lua_writestringerror("%s\n", _lua_tostring(L, -1));
    _lua_settop(L, 0);  /* remove eventual returns */
  }
}


static int _db_traceback (_lua_State *L) {
  int arg;
  _lua_State *L1 = _getthread(L, &arg);
  const char *msg = _lua_tostring(L, arg + 1);
  if (msg == NULL && !_lua_isnoneornil(L, arg + 1))  /* non-string 'msg'? */
    _lua_pushvalue(L, arg + 1);  /* return it untouched */
  else {
    int level = (int)_luaL_optinteger(L, arg + 2, (L == L1) ? 1 : 0);
    _luaL_traceback(L, L1, msg, level);
  }
  return 1;
}


static const _luaL_Reg _dblib[] = {
  {"debug", _db_debug},
  {"getuservalue", _db_getuservalue},
  {"gethook", _db_gethook},
  {"getinfo", _db_getinfo},
  {"getlocal", _db_getlocal},
  {"getregistry", _db_getregistry},
  {"getmetatable", _db_getmetatable},
  {"getupvalue", _db_getupvalue},
  {"upvaluejoin", _db_upvaluejoin},
  {"upvalueid", _db_upvalueid},
  {"setuservalue", _db_setuservalue},
  {"sethook", _db_sethook},
  {"setlocal", _db_setlocal},
  {"setmetatable", _db_setmetatable},
  {"setupvalue", _db_setupvalue},
  {"traceback", _db_traceback},
  {NULL, NULL}
};


_LUAMOD_API int _luaopen_debug (_lua_State *L) {
  _luaL_newlib(L, _dblib);
  return 1;
}

