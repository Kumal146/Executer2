/*
** $Id: linit.c,v 1.38 2015/01/05 13:48:33 roberto Exp $
** Initialization of libraries for lua.c and other clients
** See Copyright Notice in lua.h
*/


#define _linit_c
#define _LUA_LIB

/*
** If you embed Lua in your program and need to open the standard
** libraries, call _luaL_openlibs in your program. If you need a
** different set of libraries, copy this file to your project and edit
** it to suit your needs.
**
** You can also *preload* libraries, so that a later 'require' can
** open the library, which is already linked to the application.
** For that, do the following code:
**
**  luaL_getsubtable(L, _LUA_REGISTRYINDEX, "_PRELOAD");
**  _lua_pushcfunction(L, luaopen_modname);
**  lua_setfield(L, -2, modname);
**  _lua_pop(L, 1);  // remove _PRELOAD table
*/

#include "_lprefix.h"


#include <stddef.h>

#include "_lua.h"

#include "_lualib.h"
#include "_lauxlib.h"


/*
** these libs are loaded by lua.c and are readily available to any Lua
** program
*/
static const _luaL_Reg _loadedlibs[] = {
  {"_G", _luaopen_base},
  {_LUA_LOADLIBNAME, _luaopen_package},
  {_LUA_COLIBNAME, _luaopen_coroutine},
  {_LUA_TABLIBNAME, _luaopen_table},
  {_LUA_IOLIBNAME, _luaopen_io},
  {_LUA_OSLIBNAME, _luaopen_os},
  {_LUA_STRLIBNAME, _luaopen_string},
  {_LUA_MATHLIBNAME, _luaopen_math},
  {_LUA_UTF8LIBNAME, _luaopen_utf8},
  {_LUA_DBLIBNAME, _luaopen_debug},
#if defined(_LUA_COMPAT_BITLIB)
  {_LUA_BITLIBNAME, _luaopen_bit32},
#endif
  {NULL, NULL}
};


_LUALIB_API void _luaL_openlibs (_lua_State *L) {
  const _luaL_Reg *lib;
  /* "require" functions from '_loadedlibs' and set results to global table */
  for (lib = _loadedlibs; lib->func; lib++) {
    _luaL_requiref(L, lib->name, lib->func, 1);
    _lua_pop(L, 1);  /* remove lib */
  }
}

