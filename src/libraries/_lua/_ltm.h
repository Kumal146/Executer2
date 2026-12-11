/*
** $Id: ltm.h,v 2.21 2014/10/25 11:50:46 roberto Exp $
** Tag methods
** See Copyright Notice in lua.h
*/

#ifndef _ltm_h
#define _ltm_h


#include "_lobject.h"


/*
* WARNING: if you change the order of this enumeration,
* grep "ORDER TM" and "ORDER OP"
*/
typedef enum {
  _TM_INDEX,
  _TM_NEWINDEX,
  _TM_GC,
  _TM_MODE,
  _TM_LEN,
  _TM_EQ,  /* last tag method with fast access */
  _TM_ADD,
  _TM_SUB,
  _TM_MUL,
  _TM_MOD,
  _TM_POW,
  _TM_DIV,
  _TM_IDIV,
  _TM_BAND,
  _TM_BOR,
  _TM_BXOR,
  _TM_SHL,
  _TM_SHR,
  _TM_UNM,
  _TM_BNOT,
  _TM_LT,
  _TM_LE,
  _TM_CONCAT,
  _TM_CALL,
  _TM_N		/* number of elements in the enum */
} _TMS;



#define _gfasttm(g,et,e) ((et) == NULL ? NULL : \
  ((et)->flags & (1u<<(e))) ? NULL : _luaT_gettm(et, e, (g)->tmname[e]))

#define _fasttm(l,et,e)	_gfasttm(_G(l), et, e)

#define _ttypename(x)	_luaT_typenames_[(x) + 1]
#define _objtypename(x)	_ttypename(_ttnov(x))

_LUAI_DDEC const char *const _luaT_typenames_[_LUA_TOTALTAGS];


_LUAI_FUNC const _TValue *_luaT_gettm (_Table *events, _TMS event, _TString *ename);
_LUAI_FUNC const _TValue *_luaT_gettmbyobj (_lua_State *L, const _TValue *o,
                                                       _TMS event);
_LUAI_FUNC void _luaT_init (_lua_State *L);

_LUAI_FUNC void _luaT_callTM (_lua_State *L, const _TValue *f, const _TValue *p1,
                            const _TValue *p2, _TValue *p3, int hasres);
_LUAI_FUNC int _luaT_callbinTM (_lua_State *L, const _TValue *p1, const _TValue *p2,
                              _StkId res, _TMS event);
_LUAI_FUNC void _luaT_trybinTM (_lua_State *L, const _TValue *p1, const _TValue *p2,
                              _StkId res, _TMS event);
_LUAI_FUNC int _luaT_callorderTM (_lua_State *L, const _TValue *p1,
                                const _TValue *p2, _TMS event);



#endif
