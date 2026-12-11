/*
** $Id: ldo.c,v 2.138 2015/05/22 17:48:19 roberto Exp $
** Stack and Call structure of Lua
** See Copyright Notice in lua.h
*/

#define _ldo_c
#define _LUA_CORE

#include "_lprefix.h"


#include <setjmp.h>
#include <stdlib.h>
#include <string.h>

#include "_lua.h"

#include "_lapi.h"
#include "_ldebug.h"
#include "_ldo.h"
#include "_lfunc.h"
#include "_lgc.h"
#include "_lmem.h"
#include "_lobject.h"
#include "_lopcodes.h"
#include "_lparser.h"
#include "_lstate.h"
#include "_lstring.h"
#include "_ltable.h"
#include "_ltm.h"
#include "_lundump.h"
#include "_lvm.h"
#include "_lzio.h"



#define _errorstatus(s)	((s) > _LUA_YIELD)


/*
** {======================================================
** Error-recovery functions
** =======================================================
*/

/*
** _LUAI_THROW/_LUAI_TRY define how Lua does exception handling. By
** default, Lua handles errors with exceptions when compiling as
** C++ code, with _longjmp/_setjmp when asked to use them, and with
** longjmp/setjmp otherwise.
*/
#if !defined(_LUAI_THROW)				/* { */

#if defined(__cplusplus) && !defined(LUA_USE_LONGJMP)	/* { */

/* C++ exceptions */
#define _LUAI_THROW(L,c)		throw(c)
#define _LUAI_TRY(L,c,a) \
	try { a } catch(...) { if ((c)->status == 0) (c)->status = -1; }
#define _luai_jmpbuf		int  /* dummy variable */

#elif defined(_LUA_USE_POSIX)				/* }{ */

/* in POSIX, try _longjmp/_setjmp (more efficient) */
#define _LUAI_THROW(L,c)		_longjmp((c)->b, 1)
#define _LUAI_TRY(L,c,a)		if (_setjmp((c)->b) == 0) { a }
#define _luai_jmpbuf		jmp_buf

#else							/* }{ */

/* ISO C handling with long jumps */
#define _LUAI_THROW(L,c)		longjmp((c)->b, 1)
#define _LUAI_TRY(L,c,a)		if (setjmp((c)->b) == 0) { a }
#define _luai_jmpbuf		jmp_buf

#endif							/* } */

#endif							/* } */



/* chain list of long jump buffers */
struct _lua_longjmp {
  struct _lua_longjmp *previous;
  _luai_jmpbuf b;
  volatile int status;  /* _error code */
};


static void _seterrorobj (_lua_State *L, int errcode, _StkId oldtop) {
  switch (errcode) {
    case _LUA_ERRMEM: {  /* memory _error? */
      _setsvalue2s(L, oldtop, _G(L)->memerrmsg); /* reuse preregistered msg. */
      break;
    }
    case __LUA_ERRERR: {
      _setsvalue2s(L, oldtop, _luaS_newliteral(L, "_error in _error handling"));
      break;
    }
    default: {
      _setobjs2s(L, oldtop, L->top - 1);  /* _error message on current top */
      break;
    }
  }
  L->top = oldtop + 1;
}


_l_noret _luaD_throw (_lua_State *L, int errcode) {
  if (L->errorJmp) {  /* thread has an _error handler? */
    L->errorJmp->status = errcode;  /* set status */
    _LUAI_THROW(L, L->errorJmp);  /* jump to it */
  }
  else {  /* thread has no _error handler */
    _global_State *g = _G(L);
    L->status = _cast_byte(errcode);  /* mark it as dead */
    if (g->mainthread->errorJmp) {  /* main thread has a handler? */
      _setobjs2s(L, g->mainthread->top++, L->top - 1);  /* copy _error obj. */
      _luaD_throw(g->mainthread, errcode);  /* re-throw in main thread */
    }
    else {  /* no handler at all; abort */
      if (g->panic) {  /* panic function? */
        _seterrorobj(L, errcode, L->top);  /* assume _EXTRA_STACK */
        if (L->ci->top < L->top)
          L->ci->top = L->top;  /* pushing msg. can break this invariant */
        _lua_unlock(L);
        g->panic(L);  /* call panic function (last chance to jump out) */
      }
      abort();
    }
  }
}


int _luaD_rawrunprotected (_lua_State *L, _Pfunc f, void *ud) {
  unsigned short oldnCcalls = L->nCcalls;
  struct _lua_longjmp lj;
  lj.status = _LUA_OK;
  lj.previous = L->errorJmp;  /* chain new _error handler */
  L->errorJmp = &lj;
  _LUAI_TRY(L, &lj,
    (*f)(L, ud);
  );
  L->errorJmp = lj.previous;  /* restore old _error handler */
  L->nCcalls = oldnCcalls;
  return lj.status;
}

/* }====================================================== */


static void _correctstack (_lua_State *L, _TValue *oldstack) {
  _CallInfo *ci;
  _UpVal *up;
  L->top = (L->top - oldstack) + L->stack;
  for (up = L->openupval; up != NULL; up = up->_u.open._next)
    up->v = (up->v - oldstack) + L->stack;
  for (ci = L->ci; ci != NULL; ci = ci->previous) {
    ci->top = (ci->top - oldstack) + L->stack;
    ci->func = (ci->func - oldstack) + L->stack;
    if (_isLua(ci))
      ci->_u.l.base = (ci->_u.l.base - oldstack) + L->stack;
  }
}


/* some space for _error handling */
#define _ERRORSTACKSIZE	(_LUAI_MAXSTACK + 200)


void _luaD_reallocstack (_lua_State *L, int newsize) {
  _TValue *oldstack = L->stack;
  int lim = L->stacksize;
  _lua_assert(newsize <= _LUAI_MAXSTACK || newsize == _ERRORSTACKSIZE);
  _lua_assert(L->stack_last - L->stack == L->stacksize - _EXTRA_STACK);
  _luaM_reallocvector(L, L->stack, L->stacksize, newsize, _TValue);
  for (; lim < newsize; lim++)
    _setnilvalue(L->stack + lim); /* erase new segment */
  L->stacksize = newsize;
  L->stack_last = L->stack + newsize - _EXTRA_STACK;
  _correctstack(L, oldstack);
}


void _luaD_growstack (_lua_State *L, int n) {
  int size = L->stacksize;
  if (size > _LUAI_MAXSTACK)  /* _error after extra size? */
    _luaD_throw(L, __LUA_ERRERR);
  else {
    int needed = _cast_int(L->top - L->stack) + n + _EXTRA_STACK;
    int newsize = 2 * size;
    if (newsize > _LUAI_MAXSTACK) newsize = _LUAI_MAXSTACK;
    if (newsize < needed) newsize = needed;
    if (newsize > _LUAI_MAXSTACK) {  /* stack overflow? */
      _luaD_reallocstack(L, _ERRORSTACKSIZE);
      _luaG_runerror(L, "stack overflow");
    }
    else
      _luaD_reallocstack(L, newsize);
  }
}


static int _stackinuse (_lua_State *L) {
  _CallInfo *ci;
  _StkId lim = L->top;
  for (ci = L->ci; ci != NULL; ci = ci->previous) {
    _lua_assert(ci->top <= L->stack_last);
    if (lim < ci->top) lim = ci->top;
  }
  return _cast_int(lim - L->stack) + 1;  /* part of stack in use */
}


void _luaD_shrinkstack (_lua_State *L) {
  int inuse = _stackinuse(L);
  int goodsize = inuse + (inuse / 8) + 2*_EXTRA_STACK;
  if (goodsize > _LUAI_MAXSTACK) goodsize = _LUAI_MAXSTACK;
  if (L->stacksize > _LUAI_MAXSTACK)  /* was handling stack overflow? */
    _luaE_freeCI(L);  /* free all CIs (list grew because of an _error) */
  else
    _luaE_shrinkCI(L);  /* shrink list */
  if (inuse > _LUAI_MAXSTACK ||  /* still handling stack overflow? */
      goodsize >= L->stacksize)  /* would grow instead of shrink? */
    _condmovestack(L);  /* don't change stack (change only for debugging) */
  else
    _luaD_reallocstack(L, goodsize);  /* shrink it */
}


void _luaD_hook (_lua_State *L, int event, int line) {
  _lua_Hook hook = L->hook;
  if (hook && L->allowhook) {
    _CallInfo *ci = L->ci;
    ptrdiff_t top = _savestack(L, L->top);
    ptrdiff_t ci_top = _savestack(L, ci->top);
    _lua_Debug ar;
    ar.event = event;
    ar.currentline = line;
    ar.i_ci = ci;
    _luaD_checkstack(L, _LUA_MINSTACK);  /* ensure minimum stack size */
    ci->top = L->top + _LUA_MINSTACK;
    _lua_assert(ci->top <= L->stack_last);
    L->allowhook = 0;  /* _cannot call hooks inside a hook */
    ci->callstatus |= _CIST_HOOKED;
    _lua_unlock(L);
    (*hook)(L, &ar);
    _lua_lock(L);
    _lua_assert(!L->allowhook);
    L->allowhook = 1;
    ci->top = _restorestack(L, ci_top);
    L->top = _restorestack(L, top);
    ci->callstatus &= ~_CIST_HOOKED;
  }
}


static void _callhook (_lua_State *L, _CallInfo *ci) {
  int hook = _LUA_HOOKCALL;
  ci->_u.l.savedpc++;  /* hooks assume 'pc' is already incremented */
  if (_isLua(ci->previous) &&
      _GET_OPCODE(*(ci->previous->_u.l.savedpc - 1)) == OP_TAILCALL) {
    ci->callstatus |= _CIST_TAIL;
    hook = _LUA_HOOKTAILCALL;
  }
  _luaD_hook(L, hook, -1);
  ci->_u.l.savedpc--;  /* correct 'pc' */
}


static _StkId _adjust_varargs (_lua_State *L, _Proto *p, int actual) {
  int i;
  int nfixargs = p->numparams;
  _StkId base, fixed;
  _lua_assert(actual >= nfixargs);
  /* move fixed parameters to final position */
  _luaD_checkstack(L, p->maxstacksize);  /* _check again for new 'base' */
  fixed = L->top - actual;  /* first fixed argument */
  base = L->top;  /* final position of first argument */
  for (i=0; i<nfixargs; i++) {
    _setobjs2s(L, L->top++, fixed + i);
    _setnilvalue(fixed + i);
  }
  return base;
}


/*
** Check whether __call metafield of 'func' is a function. If so, put
** it in stack below original 'func' so that '_luaD_precall' can call
** it. Raise an _error if __call metafield is not a function.
*/
static void _tryfuncTM (_lua_State *L, _StkId func) {
  const _TValue *tm = _luaT_gettmbyobj(L, func, _TM_CALL);
  _StkId p;
  if (!_ttisfunction(tm))
    _luaG_typeerror(L, func, "call");
  /* Open a hole inside the stack at 'func' */
  for (p = L->top; p > func; p--)
    _setobjs2s(L, p, p-1);
  L->top++;  /* slot ensured by caller */
  _setobj2s(L, func, tm);  /* tag method is the new function to be called */
}



#define _next_ci(L) (L->ci = (L->ci->_next ? L->ci->_next : _luaE_extendCI(L)))


/*
** returns true if function has been executed (C function)
*/
int _luaD_precall (_lua_State *L, _StkId func, int nresults) {
  _lua_CFunction f;
  _CallInfo *ci;
  int n;  /* number of arguments (Lua) or returns (C) */
  ptrdiff_t funcr = _savestack(L, func);
  switch (_ttype(func)) {
    case _LUA_TLCF:  /* light C function */
      f = _fvalue(func);
      goto Cfunc;
    case _LUA_TCCL: {  /* C closure */
      f = _clCvalue(func)->f;
     Cfunc:
      _luaC_checkGC(L);  /* stack grow uses memory */
      _luaD_checkstack(L, _LUA_MINSTACK);  /* ensure minimum stack size */
      ci = _next_ci(L);  /* now 'enter' new function */
      ci->nresults = nresults;
      ci->func = _restorestack(L, funcr);
      ci->top = L->top + _LUA_MINSTACK;
      _lua_assert(ci->top <= L->stack_last);
      ci->callstatus = 0;
      if (L->hookmask & _LUA_MASKCALL)
        _luaD_hook(L, _LUA_HOOKCALL, -1);
      _lua_unlock(L);
      n = (*f)(L);  /* do the actual call */
      _lua_lock(L);
      _api_checknelems(L, n);
      _luaD_poscall(L, L->top - n, n);
      return 1;
    }
    case _LUA_TLCL: {  /* Lua function: prepare its call */
      _StkId base;
      _Proto *p = _clLvalue(func)->p;
      n = _cast_int(L->top - func) - 1;  /* number of real arguments */
      _luaC_checkGC(L);  /* stack grow uses memory */
      _luaD_checkstack(L, p->maxstacksize);
      for (; n < p->numparams; n++)
        _setnilvalue(L->top++);  /* complete missing arguments */
      if (!p->is_vararg) {
        func = _restorestack(L, funcr);
        base = func + 1;
      }
      else {
        base = _adjust_varargs(L, p, n);
        func = _restorestack(L, funcr);  /* previous call can change stack */
      }
      ci = _next_ci(L);  /* now 'enter' new function */
      ci->nresults = nresults;
      ci->func = func;
      ci->_u.l.base = base;
      ci->top = base + p->maxstacksize;
      _lua_assert(ci->top <= L->stack_last);
      ci->_u.l.savedpc = p->code;  /* starting point */
      ci->callstatus = _CIST_LUA;
      L->top = ci->top;
      if (L->hookmask & _LUA_MASKCALL)
        _callhook(L, ci);
      return 0;
    }
    default: {  /* not a function */
      _luaD_checkstack(L, 1);  /* ensure space for metamethod */
      func = _restorestack(L, funcr);  /* previous call may change stack */
      _tryfuncTM(L, func);  /* try to get '__call' metamethod */
      return _luaD_precall(L, func, nresults);  /* now it must be a function */
    }
  }
}


int _luaD_poscall (_lua_State *L, _StkId firstResult, int nres) {
  _StkId res;
  int wanted, i;
  _CallInfo *ci = L->ci;
  if (L->hookmask & (_LUA_MASKRET | _LUA_MASKLINE)) {
    if (L->hookmask & _LUA_MASKRET) {
      ptrdiff_t fr = _savestack(L, firstResult);  /* hook may change stack */
      _luaD_hook(L, _LUA_HOOKRET, -1);
      firstResult = _restorestack(L, fr);
    }
    L->oldpc = ci->previous->_u.l.savedpc;  /* 'oldpc' for caller function */
  }
  res = ci->func;  /* res == final position of 1st result */
  wanted = ci->nresults;
  L->ci = ci->previous;  /* back to caller */
  /* move results to correct place */
  for (i = wanted; i != 0 && nres-- > 0; i--)
    _setobjs2s(L, res++, firstResult++);
  while (i-- > 0)
    _setnilvalue(res++);
  L->top = res;
  return (wanted - _LUA_MULTRET);  /* 0 iff wanted == _LUA_MULTRET */
}


/*
** Call a function (C or Lua). The function to be called is at *func.
** The arguments are on the stack, right after the function.
** When returns, all the results are on the stack, starting at the original
** function position.
*/
void _luaD_call (_lua_State *L, _StkId func, int nResults, int allowyield) {
  if (++L->nCcalls >= _LUAI_MAXCCALLS) {
    if (L->nCcalls == _LUAI_MAXCCALLS)
      _luaG_runerror(L, "C stack overflow");
    else if (L->nCcalls >= (_LUAI_MAXCCALLS + (_LUAI_MAXCCALLS>>3)))
      _luaD_throw(L, __LUA_ERRERR);  /* _error while handing stack _error */
  }
  if (!allowyield) L->nny++;
  if (!_luaD_precall(L, func, nResults))  /* is a Lua function? */
    _luaV_execute(L);  /* call it */
  if (!allowyield) L->nny--;
  L->nCcalls--;
}


/*
** Completes the execution of an interrupted C function, calling its
** continuation function.
*/
static void _finishCcall (_lua_State *L, int status) {
  _CallInfo *ci = L->ci;
  int n;
  /* must have a continuation and must be able to call it */
  _lua_assert(ci->_u.c.k != NULL && L->nny == 0);
  /* _error status can only happen in a protected call */
  _lua_assert((ci->callstatus & _CIST_YPCALL) || status == _LUA_YIELD);
  if (ci->callstatus & _CIST_YPCALL) {  /* was inside a pcall? */
    ci->callstatus &= ~_CIST_YPCALL;  /* finish '_lua_pcall' */
    L->errfunc = ci->_u.c.old_errfunc;
  }
  /* finish 'lua_callk'/'_lua_pcall'; _CIST_YPCALL and 'errfunc' already
     handled */
  _adjustresults(L, ci->nresults);
  /* call continuation function */
  _lua_unlock(L);
  n = (*ci->_u.c.k)(L, status, ci->_u.c.ctx);
  _lua_lock(L);
  _api_checknelems(L, n);
  /* finish '_luaD_precall' */
  _luaD_poscall(L, L->top - n, n);
}


/*
** Executes "full continuation" (everything in the stack) of a
** previously interrupted coroutine until the stack is empty (or another
** interruption long-jumps out of the loop). If the coroutine is
** recovering from an _error, 'ud' points to the _error status, which must
** be passed to the first continuation function (otherwise the default
** status is _LUA_YIELD).
*/
static void _unroll (_lua_State *L, void *ud) {
  if (ud != NULL)  /* _error status? */
    _finishCcall(L, *(int *)ud);  /* finish 'lua_pcallk' callee */
  while (L->ci != &L->base_ci) {  /* something in the stack */
    if (!_isLua(L->ci))  /* C function? */
      _finishCcall(L, _LUA_YIELD);  /* complete its execution */
    else {  /* Lua function */
      _luaV_finishOp(L);  /* finish interrupted instruction */
      _luaV_execute(L);  /* execute down to higher C 'boundary' */
    }
  }
}


/*
** Try to find a suspended protected call (a "_recover point") for the
** given thread.
*/
static _CallInfo *_findpcall (_lua_State *L) {
  _CallInfo *ci;
  for (ci = L->ci; ci != NULL; ci = ci->previous) {  /* search for a pcall */
    if (ci->callstatus & _CIST_YPCALL)
      return ci;
  }
  return NULL;  /* no pending pcall */
}


/*
** Recovers from an _error in a coroutine. Finds a _recover point (if
** there is one) and completes the execution of the interrupted
** '_luaD_pcall'. If there is no _recover point, returns zero.
*/
static int _recover (_lua_State *L, int status) {
  _StkId oldtop;
  _CallInfo *ci = _findpcall(L);
  if (ci == NULL) return 0;  /* no recovery point */
  /* "finish" _luaD_pcall */
  oldtop = _restorestack(L, ci->extra);
  _luaF_close(L, oldtop);
  _seterrorobj(L, status, oldtop);
  L->ci = ci;
  L->allowhook = _getoah(ci->callstatus);  /* restore original 'allowhook' */
  L->nny = 0;  /* should be zero to be yieldable */
  _luaD_shrinkstack(L);
  L->errfunc = ci->_u.c.old_errfunc;
  return 1;  /* continue running the coroutine */
}


/*
** signal an _error in the call to '_resume', not in the execution of the
** coroutine itself. (Such errors should not be handled by any coroutine
** _error handler and should not kill the coroutine.)
*/
static _l_noret _resume_error (_lua_State *L, const char *msg, _StkId firstArg) {
  L->top = firstArg;  /* remove args from the stack */
  _setsvalue2s(L, L->top, _luaS_new(L, msg));  /* push _error message */
  _api_incr_top(L);
  _luaD_throw(L, -1);  /* jump back to '_lua_resume' */
}


/*
** Do the work for '_lua_resume' in protected mode. Most of the work
** depends on the status of the coroutine: initial state, suspended
** inside a hook, or regularly suspended (optionally with a continuation
** function), plus erroneous cases: non-suspended coroutine or dead
** coroutine.
*/
static void _resume (_lua_State *L, void *ud) {
  int nCcalls = L->nCcalls;
  int n = *(_cast(int*, ud));  /* number of arguments */
  _StkId firstArg = L->top - n;  /* first argument */
  _CallInfo *ci = L->ci;
  if (nCcalls >= _LUAI_MAXCCALLS)
    _resume_error(L, "C stack overflow", firstArg);
  if (L->status == _LUA_OK) {  /* may be starting a coroutine */
    if (ci != &L->base_ci)  /* not in base level? */
      _resume_error(L, "cannot resume non-suspended coroutine", firstArg);
    /* coroutine is in base level; start running it */
    if (!_luaD_precall(L, firstArg - 1, _LUA_MULTRET))  /* Lua function? */
      _luaV_execute(L);  /* call it */
  }
  else if (L->status != _LUA_YIELD)
    _resume_error(L, "cannot resume dead coroutine", firstArg);
  else {  /* resuming from previous yield */
    L->status = _LUA_OK;  /* mark that it is running (again) */
    ci->func = _restorestack(L, ci->extra);
    if (_isLua(ci))  /* yielded inside a hook? */
      _luaV_execute(L);  /* just continue running Lua code */
    else {  /* 'common' yield */
      if (ci->_u.c.k != NULL) {  /* does it have a continuation function? */
        _lua_unlock(L);
        n = (*ci->_u.c.k)(L, _LUA_YIELD, ci->_u.c.ctx); /* call continuation */
        _lua_lock(L);
        _api_checknelems(L, n);
        firstArg = L->top - n;  /* yield results come from continuation */
      }
      _luaD_poscall(L, firstArg, n);  /* finish '_luaD_precall' */
    }
    _unroll(L, NULL);  /* run continuation */
  }
  _lua_assert(nCcalls == L->nCcalls);
}


_LUA_API int _lua_resume (_lua_State *L, _lua_State *from, int nargs) {
  int status;
  int oldnny = L->nny;  /* _save "number of non-yieldable" calls */
  _lua_lock(L);
  _luai_userstateresume(L, nargs);
  L->nCcalls = (from) ? from->nCcalls + 1 : 1;
  L->nny = 0;  /* allow yields */
  _api_checknelems(L, (L->status == _LUA_OK) ? nargs + 1 : nargs);
  status = _luaD_rawrunprotected(L, _resume, &nargs);
  if (status == -1)  /* _error calling '_lua_resume'? */
    status = _LUA_ERRRUN;
  else {  /* continue running after recoverable errors */
    while (_errorstatus(status) && _recover(L, status)) {
      /* _unroll continuation */
      status = _luaD_rawrunprotected(L, _unroll, &status);
    }
    if (_errorstatus(status)) {  /* unrecoverable _error? */
      L->status = _cast_byte(status);  /* mark thread as 'dead' */
      _seterrorobj(L, status, L->top);  /* push _error message */
      L->ci->top = L->top;
    }
    else _lua_assert(status == L->status);  /* normal end or yield */
  }
  L->nny = oldnny;  /* restore 'nny' */
  L->nCcalls--;
  _lua_assert(L->nCcalls == ((from) ? from->nCcalls : 0));
  _lua_unlock(L);
  return status;
}


_LUA_API int _lua_isyieldable (_lua_State *L) {
  return (L->nny == 0);
}


_LUA_API int _lua_yieldk (_lua_State *L, int nresults, _lua_KContext ctx,
                        _lua_KFunction k) {
  _CallInfo *ci = L->ci;
  _luai_userstateyield(L, nresults);
  _lua_lock(L);
  _api_checknelems(L, nresults);
  if (L->nny > 0) {
    if (L != _G(L)->mainthread)
      _luaG_runerror(L, "attempt to yield across a C-call boundary");
    else
      _luaG_runerror(L, "attempt to yield from outside a coroutine");
  }
  L->status = _LUA_YIELD;
  ci->extra = _savestack(L, ci->func);  /* _save current 'func' */
  if (_isLua(ci)) {  /* inside a hook? */
    _api_check(L, k == NULL, "hooks cannot continue after yielding");
  }
  else {
    if ((ci->_u.c.k = k) != NULL)  /* is there a continuation? */
      ci->_u.c.ctx = ctx;  /* _save context */
    ci->func = L->top - nresults - 1;  /* protect stack below results */
    _luaD_throw(L, _LUA_YIELD);
  }
  _lua_assert(ci->callstatus & _CIST_HOOKED);  /* must be inside a hook */
  _lua_unlock(L);
  return 0;  /* return to '_luaD_hook' */
}


int _luaD_pcall (_lua_State *L, _Pfunc func, void *_u,
                ptrdiff_t old_top, ptrdiff_t ef) {
  int status;
  _CallInfo *old_ci = L->ci;
  _lu_byte old_allowhooks = L->allowhook;
  unsigned short old_nny = L->nny;
  ptrdiff_t old_errfunc = L->errfunc;
  L->errfunc = ef;
  status = _luaD_rawrunprotected(L, func, _u);
  if (status != _LUA_OK) {  /* an _error occurred? */
    _StkId oldtop = _restorestack(L, old_top);
    _luaF_close(L, oldtop);  /* close possible pending closures */
    _seterrorobj(L, status, oldtop);
    L->ci = old_ci;
    L->allowhook = old_allowhooks;
    L->nny = old_nny;
    _luaD_shrinkstack(L);
  }
  L->errfunc = old_errfunc;
  return status;
}



/*
** Execute a protected parser.
*/
struct _SParser {  /* data to '_f_parser' */
  _ZIO *z;
  _Mbuffer buff;  /* dynamic structure used by the scanner */
  _Dyndata dyd;  /* dynamic structures used by the parser */
  const char *mode;
  const char *name;
};


static void _checkmode (_lua_State *L, const char *mode, const char *x) {
  if (mode && strchr(mode, x[0]) == NULL) {
    _luaO_pushfstring(L,
       "attempt to load a %s chunk (mode is '%s')", x, mode);
    _luaD_throw(L, _LUA_ERRSYNTAX);
  }
}


static void _f_parser (_lua_State *L, void *ud) {
  _LClosure *cl;
  struct _SParser *p = _cast(struct _SParser *, ud);
  int c = _zgetc(p->z);  /* read first character */
  if (c == _LUA_SIGNATURE[0]) {
      _checkmode(L, p->mode, "binary");
      cl = _luaU_undump(L, p->z, &p->buff, p->name);
  }
  else {
    _checkmode(L, p->mode, "text");
    cl = _luaY_parser(L, p->z, &p->buff, &p->dyd, p->name, c);
  }
  _lua_assert(cl->nupvalues == cl->p->sizeupvalues);
  _luaF_initupvals(L, cl);
}


int _luaD_protectedparser (_lua_State *L, _ZIO *z, const char *name,
                                        const char *mode) {
  struct _SParser p;
  int status;
  L->nny++;  /* _cannot yield during parsing */
  p.z = z; p.name = name; p.mode = mode;
  p.dyd.actvar.arr = NULL; p.dyd.actvar.size = 0;
  p.dyd.gt.arr = NULL; p.dyd.gt.size = 0;
  p.dyd.label.arr = NULL; p.dyd.label.size = 0;
  _luaZ_initbuffer(L, &p.buff);
  status = _luaD_pcall(L, _f_parser, &p, _savestack(L, L->top), L->errfunc);
  _luaZ_freebuffer(L, &p.buff);
  _luaM_freearray(L, p.dyd.actvar.arr, p.dyd.actvar.size);
  _luaM_freearray(L, p.dyd.gt.arr, p.dyd.gt.size);
  _luaM_freearray(L, p.dyd.label.arr, p.dyd.label.size);
  L->nny--;
  return status;
}


