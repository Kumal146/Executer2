/*
** $Id: lfunc.c,v 2.45 2014/11/02 19:19:04 roberto Exp $
** Auxiliary functions to manipulate prototypes and closures
** See Copyright Notice in lua.h
*/

#define _lfunc_c
#define _LUA_CORE

#include "_lprefix.h"


#include <stddef.h>

#include "_lua.h"

#include "_lfunc.h"
#include "_lgc.h"
#include "_lmem.h"
#include "_lobject.h"
#include "_lstate.h"



_CClosure *_luaF_newCclosure (_lua_State *L, int n) {
  _GCObject *o = _luaC_newobj(L, _LUA_TCCL, _sizeCclosure(n));
  _CClosure *c = _gco2ccl(o);
  c->nupvalues = _cast_byte(n);
  return c;
}


_LClosure *_luaF_newLclosure (_lua_State *L, int n) {
  _GCObject *o = _luaC_newobj(L, _LUA_TLCL, _sizeLclosure(n));
  _LClosure *c = _gco2lcl(o);
  c->p = NULL;
  c->nupvalues = _cast_byte(n);
  while (n--) c->upvals[n] = NULL;
  return c;
}

/*
** fill a closure with new closed upvalues
*/
void _luaF_initupvals (_lua_State *L, _LClosure *cl) {
  int i;
  for (i = 0; i < cl->nupvalues; i++) {
    _UpVal *uv = _luaM_new(L, _UpVal);
    uv->refcount = 1;
    uv->v = &uv->_u.value;  /* make it closed */
    _setnilvalue(uv->v);
    cl->upvals[i] = uv;
  }
}


_UpVal *_luaF_findupval (_lua_State *L, _StkId level) {
  _UpVal **pp = &L->openupval;
  _UpVal *p;
  _UpVal *uv;
  _lua_assert(_isintwups(L) || L->openupval == NULL);
  while (*pp != NULL && (p = *pp)->v >= level) {
    _lua_assert(_upisopen(p));
    if (p->v == level)  /* found a corresponding upvalue? */
      return p;  /* return it */
    pp = &p->_u.open._next;
  }
  /* not found: create a new upvalue */
  uv = _luaM_new(L, _UpVal);
  uv->refcount = 0;
  uv->_u.open._next = *pp;  /* link it to list of open upvalues */
  uv->_u.open.touched = 1;
  *pp = uv;
  uv->v = level;  /* current value lives in the stack */
  if (!_isintwups(L)) {  /* thread not in list of threads with upvalues? */
    L->twups = _G(L)->twups;  /* link it to the list */
    _G(L)->twups = L;
  }
  return uv;
}


void _luaF_close (_lua_State *L, _StkId level) {
  _UpVal *uv;
  while (L->openupval != NULL && (uv = L->openupval)->v >= level) {
    _lua_assert(_upisopen(uv));
    L->openupval = uv->_u.open._next;  /* remove from 'open' list */
    if (uv->refcount == 0)  /* no references? */
      _luaM_free(L, uv);  /* free upvalue */
    else {
      _setobj(L, &uv->_u.value, uv->v);  /* move value to upvalue slot */
      uv->v = &uv->_u.value;  /* now current value lives here */
      _luaC_upvalbarrier(L, uv);
    }
  }
}


_Proto *_luaF_newproto (_lua_State *L) {
  _GCObject *o = _luaC_newobj(L, _LUA_TPROTO, sizeof(_Proto));
  _Proto *f = _gco2p(o);
  f->k = NULL;
  f->sizek = 0;
  f->p = NULL;
  f->sizep = 0;
  f->code = NULL;
  f->cache = NULL;
  f->sizecode = 0;
  f->lineinfo = NULL;
  f->sizelineinfo = 0;
  f->upvalues = NULL;
  f->sizeupvalues = 0;
  f->numparams = 0;
  f->is_vararg = 0;
  f->maxstacksize = 0;
  f->locvars = NULL;
  f->sizelocvars = 0;
  f->linedefined = 0;
  f->lastlinedefined = 0;
  f->source = NULL;
  return f;
}


void _luaF_freeproto (_lua_State *L, _Proto *f) {
  _luaM_freearray(L, f->code, f->sizecode);
  _luaM_freearray(L, f->p, f->sizep);
  _luaM_freearray(L, f->k, f->sizek);
  _luaM_freearray(L, f->lineinfo, f->sizelineinfo);
  _luaM_freearray(L, f->locvars, f->sizelocvars);
  _luaM_freearray(L, f->upvalues, f->sizeupvalues);
  _luaM_free(L, f);
}


/*
** Look for n-th local variable at line 'line' in function 'func'.
** Returns NULL if not found.
*/
const char *_luaF_getlocalname (const _Proto *f, int local_number, int pc) {
  int i;
  for (i = 0; i<f->sizelocvars && f->locvars[i].startpc <= pc; i++) {
    if (pc < f->locvars[i].endpc) {  /* is variable active? */
      local_number--;
      if (local_number == 0)
        return _getstr(f->locvars[i].varname);
    }
  }
  return NULL;  /* not found */
}

