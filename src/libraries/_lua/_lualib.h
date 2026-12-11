/*
** $Id: lualib.h,v 1.44 2014/02/06 17:32:33 roberto Exp $
** Lua standard libraries
** See Copyright Notice in lua.h
*/


#ifndef _lualib_h
#define _lualib_h

#include "_lua.h"



_LUAMOD_API int (_luaopen_base) (_lua_State *L);

#define _LUA_COLIBNAME	"coroutine"
_LUAMOD_API int (_luaopen_coroutine) (_lua_State *L);

#define _LUA_TABLIBNAME	"table"
_LUAMOD_API int (_luaopen_table) (_lua_State *L);

#define _LUA_IOLIBNAME	"io"
_LUAMOD_API int (_luaopen_io) (_lua_State *L);

#define _LUA_OSLIBNAME	"os"
_LUAMOD_API int (_luaopen_os) (_lua_State *L);

#define _LUA_STRLIBNAME	"string"
_LUAMOD_API int (_luaopen_string) (_lua_State *L);

#define _LUA_UTF8LIBNAME	"utf8"
_LUAMOD_API int (_luaopen_utf8) (_lua_State *L);

#define _LUA_BITLIBNAME	"bit32"
_LUAMOD_API int (_luaopen_bit32) (_lua_State *L);

#define _LUA_MATHLIBNAME	"math"
_LUAMOD_API int (_luaopen_math) (_lua_State *L);

#define _LUA_DBLIBNAME	"debug"
_LUAMOD_API int (_luaopen_debug) (_lua_State *L);

#define _LUA_LOADLIBNAME	"package"
_LUAMOD_API int (_luaopen_package) (_lua_State *L);


/* open all previous libraries */
_LUALIB_API void (_luaL_openlibs) (_lua_State *L);



#if !defined(_lua_assert)
#define _lua_assert(x)	((void)0)
#endif


#endif
