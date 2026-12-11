/*
** $Id: ldo.h,v 2.22 2015/05/22 17:48:19 roberto Exp $
** Stack and Call structure of Lua
** See Copyright Notice in lua.h
*/

#ifndef _ldo_h
#define _ldo_h


#include "_lobject.h"
#include "_lstate.h"
#include "_lzio.h"


#define _luaD_checkstack(L,n)	if (L->stack_last - L->top <= (n)) \
				    _luaD_growstack(L, n); else _condmovestack(L);


#define _incr_top(L) {L->top++; _luaD_checkstack(L,0);}

#define _savestack(L,p)		((char *)(p) - (char *)L->stack)
#define _restorestack(L,n)	((_TValue *)((char *)L->stack + (n)))


/* type of protected functions, to be ran by 'runprotected' */
typedef void (*_Pfunc) (_lua_State *L, void *ud);

_LUAI_FUNC int _luaD_protectedparser (_lua_State *L, _ZIO *z, const char *name,
                                                  const char *mode);
_LUAI_FUNC void _luaD_hook (_lua_State *L, int event, int line);
_LUAI_FUNC int _luaD_precall (_lua_State *L, _StkId func, int nresults);
_LUAI_FUNC void _luaD_call (_lua_State *L, _StkId func, int nResults,
                                        int allowyield);
_LUAI_FUNC int _luaD_pcall (_lua_State *L, _Pfunc func, void *_u,
                                        ptrdiff_t oldtop, ptrdiff_t ef);
_LUAI_FUNC int _luaD_poscall (_lua_State *L, _StkId firstResult, int nres);
_LUAI_FUNC void _luaD_reallocstack (_lua_State *L, int newsize);
_LUAI_FUNC void _luaD_growstack (_lua_State *L, int n);
_LUAI_FUNC void _luaD_shrinkstack (_lua_State *L);

_LUAI_FUNC _l_noret _luaD_throw (_lua_State *L, int errcode);
_LUAI_FUNC int _luaD_rawrunprotected (_lua_State *L, _Pfunc f, void *ud);

#endif

