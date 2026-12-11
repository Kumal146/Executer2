/*
** $Id: ldebug.h,v 2.14 2015/05/22 17:45:56 roberto Exp $
** Auxiliary functions from Debug Interface module
** See Copyright Notice in lua.h
*/

#ifndef _ldebug_h
#define _ldebug_h


#include "_lstate.h"


#define _pcRel(pc, p)	(_cast(int, (pc) - (p)->code) - 1)

#define _getfuncline(f,pc)	(((f)->lineinfo) ? (f)->lineinfo[pc] : -1)

#define _resethookcount(L)	(L->hookcount = L->basehookcount)


_LUAI_FUNC _l_noret _luaG_typeerror (_lua_State *L, const _TValue *o,
                                                const char *opname);
_LUAI_FUNC _l_noret _luaG_concaterror (_lua_State *L, const _TValue *p1,
                                                  const _TValue *p2);
_LUAI_FUNC _l_noret _luaG_opinterror (_lua_State *L, const _TValue *p1,
                                                 const _TValue *p2,
                                                 const char *msg);
_LUAI_FUNC _l_noret _luaG_tointerror (_lua_State *L, const _TValue *p1,
                                                 const _TValue *p2);
_LUAI_FUNC _l_noret _luaG_ordererror (_lua_State *L, const _TValue *p1,
                                                 const _TValue *p2);
_LUAI_FUNC _l_noret _luaG_runerror (_lua_State *L, const char *fmt, ...);
_LUAI_FUNC const char *_luaG_addinfo (_lua_State *L, const char *msg,
                                                  _TString *src, int line);
_LUAI_FUNC _l_noret _luaG_errormsg (_lua_State *L);
_LUAI_FUNC void _luaG_traceexec (_lua_State *L);


#endif
