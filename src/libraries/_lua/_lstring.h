/*
** $Id: lstring.h,v 1.59 2015/03/25 13:42:19 roberto Exp $
** String table (keep all strings handled by Lua)
** See Copyright Notice in lua.h
*/

#ifndef _lstring_h
#define _lstring_h

#include "_lgc.h"
#include "_lobject.h"
#include "_lstate.h"


#define _sizelstring(l)  (sizeof(union _UTString) + ((l) + 1) * sizeof(char))

#define _sizeludata(l)	(sizeof(union _UUdata) + (l))
#define _sizeudata(_u)	_sizeludata((_u)->len)

#define _luaS_newliteral(L, s)	(_luaS_newlstr(L, "" s, \
                                 (sizeof(s)/sizeof(char))-1))


/*
** test whether a string is a reserved word
*/
#define _isreserved(s)	((s)->tt == _LUA_TSHRSTR && (s)->extra > 0)


/*
** equality for short strings, which are always internalized
*/
#define _eqshrstr(a,b)	_check_exp((a)->tt == _LUA_TSHRSTR, (a) == (b))


_LUAI_FUNC unsigned int _luaS_hash (const char *str, size_t l, unsigned int seed);
_LUAI_FUNC int _luaS_eqlngstr (_TString *a, _TString *b);
_LUAI_FUNC void _luaS_resize (_lua_State *L, int newsize);
_LUAI_FUNC void _luaS_clearcache (_global_State *g);
_LUAI_FUNC void _luaS_init (_lua_State *L);
_LUAI_FUNC void _luaS_remove (_lua_State *L, _TString *ts);
_LUAI_FUNC _Udata *_luaS_newudata (_lua_State *L, size_t s);
_LUAI_FUNC _TString *_luaS_newlstr (_lua_State *L, const char *str, size_t l);
_LUAI_FUNC _TString *_luaS_new (_lua_State *L, const char *str);


#endif
