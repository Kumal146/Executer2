/*
** $Id: lstate.c,v 2.128 2015/03/04 13:31:21 roberto Exp $
** Global State
** See Copyright Notice in lua.h
*/

#define _lstate_c
#define _LUA_CORE

#include "_lprefix.h"


#include <stddef.h>
#include <string.h>

#include "_lua.h"

#include "_lapi.h"
#include "_ldebug.h"
#include "_ldo.h"
#include "_lfunc.h"
#include "_lgc.h"
#include "_llex.h"
#include "_lmem.h"
#include "_lstate.h"
#include "_lstring.h"
#include "_ltable.h"
#include "_ltm.h"


#if !defined(_LUAI_GCPAUSE)
#define _LUAI_GCPAUSE	200  /* 200% */
#endif

#if !defined(_LUAI_GCMUL)
#define _LUAI_GCMUL	200 /* GC runs 'twice the speed' of memory allocation */
#endif


/*
** a macro to help the creation of a unique random seed when a state is
** created; the seed is used to randomize hashes.
*/
#if !defined(_luai_makeseed)
#include <time.h>
#define _luai_makeseed()		_cast(unsigned int, time(NULL))
#endif



/*
** thread state + extra space
*/
typedef struct _LX {
  _lu_byte extra_[_LUA_EXTRASPACE];
  _lua_State l;
} _LX;


/*
** Main thread combines a thread state and the global state
*/
typedef struct _LG {
  _LX l;
  _global_State g;
} _LG;



#define _fromstate(L)	(_cast(_LX *, _cast(_lu_byte *, (L)) - offsetof(_LX, l)))


/*
** Compute an initial seed as random as possible. Rely on Address Space
** Layout Randomization (if present) to increase randomness..
*/
#define _addbuff(b,p,e) \
  { size_t t = _cast(size_t, e); \
    memcpy(buff + p, &t, sizeof(t)); p += sizeof(t); }

static unsigned int _makeseed (_lua_State *L) {
  char buff[4 * sizeof(size_t)];
  unsigned int h = _luai_makeseed();
  int p = 0;
  _addbuff(buff, p, L);  /* heap variable */
  _addbuff(buff, p, &h);  /* local variable */
  _addbuff(buff, p, _luaO_nilobject);  /* global variable */
  _addbuff(buff, p, &_lua_newstate);  /* public function */
  _lua_assert(p == sizeof(buff));
  return _luaS_hash(buff, p, h);
}


/*
** set GCdebt to a new value keeping the value (totalbytes + GCdebt)
** invariant
*/
void _luaE_setdebt (_global_State *g, _l_mem debt) {
  g->totalbytes -= (debt - g->GCdebt);
  g->GCdebt = debt;
}


_CallInfo *_luaE_extendCI (_lua_State *L) {
  _CallInfo *ci = _luaM_new(L, _CallInfo);
  _lua_assert(L->ci->_next == NULL);
  L->ci->_next = ci;
  ci->previous = L->ci;
  ci->_next = NULL;
  return ci;
}


/*
** free all _CallInfo structures not in use by a thread
*/
void _luaE_freeCI (_lua_State *L) {
  _CallInfo *ci = L->ci;
  _CallInfo *_next = ci->_next;
  ci->_next = NULL;
  while ((ci = _next) != NULL) {
    _next = ci->_next;
    _luaM_free(L, ci);
  }
}


/*
** free half of the _CallInfo structures not in use by a thread
*/
void _luaE_shrinkCI (_lua_State *L) {
  _CallInfo *ci = L->ci;
  while (ci->_next != NULL) {  /* while there is '_next' */
    _CallInfo *next2 = ci->_next->_next;  /* _next's _next */
    if (next2 == NULL) break;
    _luaM_free(L, ci->_next);  /* remove _next */
    ci->_next = next2;  /* remove '_next' from the list */
    next2->previous = ci;
    ci = next2;
  }
}


static void _stack_init (_lua_State *L1, _lua_State *L) {
  int i; _CallInfo *ci;
  /* initialize stack array */
  L1->stack = _luaM_newvector(L, _BASIC_STACK_SIZE, _TValue);
  L1->stacksize = _BASIC_STACK_SIZE;
  for (i = 0; i < _BASIC_STACK_SIZE; i++)
    _setnilvalue(L1->stack + i);  /* erase new stack */
  L1->top = L1->stack;
  L1->stack_last = L1->stack + L1->stacksize - _EXTRA_STACK;
  /* initialize first ci */
  ci = &L1->base_ci;
  ci->_next = ci->previous = NULL;
  ci->callstatus = 0;
  ci->func = L1->top;
  _setnilvalue(L1->top++);  /* 'function' entry for this 'ci' */
  ci->top = L1->top + _LUA_MINSTACK;
  L1->ci = ci;
}


static void _freestack (_lua_State *L) {
  if (L->stack == NULL)
    return;  /* stack not completely built yet */
  L->ci = &L->base_ci;  /* free the entire 'ci' list */
  _luaE_freeCI(L);
  _luaM_freearray(L, L->stack, L->stacksize);  /* free stack array */
}


/*
** Create registry table and its predefined values
*/
static void _init_registry (_lua_State *L, _global_State *g) {
  _TValue temp;
  /* create registry */
  _Table *registry = _luaH_new(L);
  _sethvalue(L, &g->l_registry, registry);
  _luaH_resize(L, registry, _LUA_RIDX_LAST, 0);
  /* registry[_LUA_RIDX_MAINTHREAD] = L */
  _setthvalue(L, &temp, L);  /* temp = L */
  _luaH_setint(L, registry, _LUA_RIDX_MAINTHREAD, &temp);
  /* registry[_LUA_RIDX_GLOBALS] = table of globals */
  _sethvalue(L, &temp, _luaH_new(L));  /* temp = new table (global table) */
  _luaH_setint(L, registry, _LUA_RIDX_GLOBALS, &temp);
}


/*
** open parts of the state that may cause memory-allocation errors.
** ('g->version' != NULL flags that the state was completely build)
*/
static void _f_luaopen (_lua_State *L, void *ud) {
  _global_State *g = _G(L);
  _UNUSED(ud);
  _stack_init(L, L);  /* init stack */
  _init_registry(L, g);
  _luaS_init(L);
  _luaT_init(L);
  _luaX_init(L);
  g->gcrunning = 1;  /* allow gc */
  g->version = _lua_version(NULL);
  _luai_userstateopen(L);
}


/*
** preinitialize a thread with consistent values without allocating
** any memory (to avoid errors)
*/
static void _preinit_thread (_lua_State *L, _global_State *g) {
  _G(L) = g;
  L->stack = NULL;
  L->ci = NULL;
  L->stacksize = 0;
  L->twups = L;  /* thread has no upvalues */
  L->errorJmp = NULL;
  L->nCcalls = 0;
  L->hook = NULL;
  L->hookmask = 0;
  L->basehookcount = 0;
  L->allowhook = 1;
  _resethookcount(L);
  L->openupval = NULL;
  L->nny = 1;
  L->status = _LUA_OK;
  L->errfunc = 0;
}


static void _close_state (_lua_State *L) {
  _global_State *g = _G(L);
  _luaF_close(L, L->stack);  /* close all upvalues for this thread */
  _luaC_freeallobjects(L);  /* collect all objects */
  if (g->version)  /* closing a fully built state? */
    _luai_userstateclose(L);
  _luaM_freearray(L, _G(L)->strt.hash, _G(L)->strt.size);
  _luaZ_freebuffer(L, &g->buff);
  _freestack(L);
  _lua_assert(_gettotalbytes(g) == sizeof(_LG));
  (*g->frealloc)(g->ud, _fromstate(L), sizeof(_LG), 0);  /* free main _block */
}


_LUA_API _lua_State *_lua_newthread (_lua_State *L) {
  _global_State *g = _G(L);
  _lua_State *L1;
  _lua_lock(L);
  _luaC_checkGC(L);
  /* create new thread */
  L1 = &_cast(_LX *, _luaM_newobject(L, _LUA_TTHREAD, sizeof(_LX)))->l;
  L1->marked = _luaC_white(g);
  L1->tt = _LUA_TTHREAD;
  /* link it on list 'allgc' */
  L1->_next = g->allgc;
  g->allgc = _obj2gco(L1);
  /* anchor it on L stack */
  _setthvalue(L, L->top, L1);
  _api_incr_top(L);
  _preinit_thread(L1, g);
  L1->hookmask = L->hookmask;
  L1->basehookcount = L->basehookcount;
  L1->hook = L->hook;
  _resethookcount(L1);
  /* initialize L1 extra space */
  memcpy(_lua_getextraspace(L1), _lua_getextraspace(g->mainthread),
         _LUA_EXTRASPACE);
  _luai_userstatethread(L, L1);
  _stack_init(L1, L);  /* init stack */
  _lua_unlock(L);
  return L1;
}


void _luaE_freethread (_lua_State *L, _lua_State *L1) {
  _LX *l = _fromstate(L1);
  _luaF_close(L1, L1->stack);  /* close all upvalues for this thread */
  _lua_assert(L1->openupval == NULL);
  _luai_userstatefree(L, L1);
  _freestack(L1);
  _luaM_free(L, l);
}


_LUA_API _lua_State *_lua_newstate (_lua_Alloc f, void *ud) {
  int i;
  _lua_State *L;
  _global_State *g;
  _LG *l = _cast(_LG *, (*f)(ud, NULL, _LUA_TTHREAD, sizeof(_LG)));
  if (l == NULL) return NULL;
  L = &l->l.l;
  g = &l->g;
  L->_next = NULL;
  L->tt = _LUA_TTHREAD;
  g->currentwhite = _bitmask(_WHITE0BIT);
  L->marked = _luaC_white(g);
  _preinit_thread(L, g);
  g->frealloc = f;
  g->ud = ud;
  g->mainthread = L;
  g->seed = _makeseed(L);
  g->gcrunning = 0;  /* no GC while building state */
  g->GCestimate = 0;
  g->strt.size = g->strt.nuse = 0;
  g->strt.hash = NULL;
  _setnilvalue(&g->l_registry);
  _luaZ_initbuffer(L, &g->buff);
  g->panic = NULL;
  g->version = NULL;
  g->gcstate = _GCSpause;
  g->gckind = _KGC_NORMAL;
  g->allgc = g->finobj = g->tobefnz = g->fixedgc = NULL;
  g->sweepgc = NULL;
  g->gray = g->grayagain = NULL;
  g->weak = g->ephemeron = g->allweak = NULL;
  g->twups = NULL;
  g->totalbytes = sizeof(_LG);
  g->GCdebt = 0;
  g->gcfinnum = 0;
  g->gcpause = _LUAI_GCPAUSE;
  g->gcstepmul = _LUAI_GCMUL;
  for (i=0; i < _LUA_NUMTAGS; i++) g->mt[i] = NULL;
  if (_luaD_rawrunprotected(L, _f_luaopen, NULL) != _LUA_OK) {
    /* memory allocation _error: free partial state */
    _close_state(L);
    L = NULL;
  }
  return L;
}


_LUA_API void _lua_close (_lua_State *L) {
  L = _G(L)->mainthread;  /* only the main thread can be closed */
  _lua_lock(L);
  _close_state(L);
}


