/*
** $Id: lfunc.h,v 2.15 2015/01/13 15:49:11 roberto Exp $
** Auxiliary functions to manipulate prototypes and closures
** See Copyright Notice in lua.h
*/

#ifndef _lfunc_h
#define _lfunc_h


#include "_lobject.h"


#define _sizeCclosure(n)	(_cast(int, sizeof(_CClosure)) + \
                         _cast(int, sizeof(_TValue)*((n)-1)))

#define _sizeLclosure(n)	(_cast(int, sizeof(_LClosure)) + \
                         _cast(int, sizeof(_TValue *)*((n)-1)))


/* test whether thread is in 'twups' list */
#define _isintwups(L)	(L->twups != L)


/*
** maximum number of upvalues in a closure (both C and Lua). (_Value
** must fit in a VM register.)
*/
#define _MAXUPVAL	255


/*
** Upvalues for Lua closures
*/
struct _UpVal {
  _TValue *v;  /* points to stack or to its own value */
  _lu_mem refcount;  /* reference counter */
  union {
    struct {  /* (when open) */
      _UpVal *_next;  /* linked list */
      int touched;  /* mark to avoid cycles with dead threads */
    } open;
    _TValue value;  /* the value (when closed) */
  } _u;
};

#define _upisopen(up)	((up)->v != &(up)->_u.value)


_LUAI_FUNC _Proto *_luaF_newproto (_lua_State *L);
_LUAI_FUNC _CClosure *_luaF_newCclosure (_lua_State *L, int nelems);
_LUAI_FUNC _LClosure *_luaF_newLclosure (_lua_State *L, int nelems);
_LUAI_FUNC void _luaF_initupvals (_lua_State *L, _LClosure *cl);
_LUAI_FUNC _UpVal *_luaF_findupval (_lua_State *L, _StkId level);
_LUAI_FUNC void _luaF_close (_lua_State *L, _StkId level);
_LUAI_FUNC void _luaF_freeproto (_lua_State *L, _Proto *f);
_LUAI_FUNC const char *_luaF_getlocalname (const _Proto *func, int local_number,
                                         int pc);


#endif
