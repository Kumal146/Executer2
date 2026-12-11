/*
** $Id: lundump.h,v 1.44 2014/06/19 18:27:20 roberto Exp $
** load precompiled Lua chunks
** See Copyright Notice in lua.h
*/

#ifndef _lundump_h
#define _lundump_h

#include "_llimits.h"
#include "_lobject.h"
#include "_lzio.h"


/* data to catch conversion errors */
#define _LUAC_DATA	"\x19\x93\r\n\x1a\n"

#define _LUAC_INT	0x5678
#define _LUAC_NUM	_cast_num(370.5)

#define _MYINT(s)	(s[0]-'0')
#define _LUAC_VERSION	(_MYINT(_LUA_VERSION_MAJOR)*16+_MYINT(_LUA_VERSION_MINOR))
#define _LUAC_FORMAT	'C'	/* C standing for CitizenFX */

/* load one chunk; from lundump.c */
_LUAI_FUNC _LClosure* _luaU_undump (_lua_State* L, _ZIO* Z, _Mbuffer* buff,
                                 const char* name);

/* dump one chunk; from ldump.c */
_LUAI_FUNC int _luaU_dump (_lua_State* L, const _Proto* f, _lua_Writer w,
                         void* data, int strip);

#endif
