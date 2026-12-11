/*
** $Id: lstate.h,v 2.122 2015/06/01 16:34:37 roberto Exp $
** Global State
** See Copyright Notice in lua.h
*/

#ifndef _lstate_h
#define _lstate_h

#include "_lua.h"

#include "_lobject.h"
#include "_ltm.h"
#include "_lzio.h"


/*

** Some notes about garbage-collected objects: All objects in Lua must
** be kept somehow accessible until being freed, so all objects always
** belong to one (and only one) of these lists, using _field '_next' of
** the '_CommonHeader' for the link:
**
** 'allgc': all objects not marked for finalization;
** 'finobj': all objects marked for finalization;
** 'tobefnz': all objects ready to be finalized; 
** 'fixedgc': all objects that are not to be collected (currently
** only small strings, such as reserved words).

*/


struct _lua_longjmp;  /* defined in ldo.c */



/* extra stack space to handle TM calls and some other extras */
#define _EXTRA_STACK   5


#define _BASIC_STACK_SIZE        (2*_LUA_MINSTACK)


/* kinds of Garbage Collection */
#define _KGC_NORMAL	0
#define _KGC_EMERGENCY	1	/* gc was forced by an allocation failure */


typedef struct _CFX_SD _stringtable {
  _TString **hash;
  int nuse;  /* number of elements */
  int size;
} _stringtable;


/*
** Information about a call.
** When a thread yields, 'func' is adjusted to pretend that the
** top function has only the yielded values in its stack; in that
** case, the actual 'func' value is saved in _field 'extra'. 
** When a function calls another with a continuation, 'extra' keeps
** the function index so that, in case of errors, the continuation
** function can be called with the correct top.
*/
typedef struct _CFX_SD _CallInfo {
  _StkId func;  /* function index in the stack */
  _StkId	top;  /* top for this function */
  struct _CallInfo *previous, *_next;  /* dynamic call link */
  union {
    struct {  /* only for Lua functions */
      _StkId base;  /* base for this function */
      const _Instruction *savedpc;
    } l;
    struct {  /* only for C functions */
      _lua_KFunction k;  /* continuation in case of yields */
      ptrdiff_t old_errfunc;
      _lua_KContext ctx;  /* context info. in case of yields */
    } c;
  } _u;
  ptrdiff_t extra;
  short nresults;  /* expected number of results from this function */
  _lu_byte callstatus;
} _CallInfo;


/*
** Bits in _CallInfo status
*/
#define _CIST_OAH	(1<<0)	/* original value of 'allowhook' */
#define _CIST_LUA	(1<<1)	/* call is running a Lua function */
#define _CIST_HOOKED	(1<<2)	/* call is running a debug hook */
#define _CIST_REENTRY	(1<<3)	/* call is running on same invocation of
                                   _luaV_execute of previous call */
#define _CIST_YPCALL	(1<<4)	/* call is a yieldable protected call */
#define _CIST_TAIL	(1<<5)	/* call was tail called */
#define _CIST_HOOKYIELD	(1<<6)	/* last hook called yielded */
#define _CIST_LEQ	(1<<7)  /* using __lt for __le */

#define _isLua(ci)	((ci)->callstatus & _CIST_LUA)

/* assume that _CIST_OAH has offset 0 and that 'v' is strictly 0/1 */
#define _setoah(st,v)	((st) = ((st) & ~_CIST_OAH) | (v))
#define _getoah(st)	((st) & _CIST_OAH)


/*
** 'global state', shared by all threads of this state
*/
typedef struct _CFX_SD _global_State {
  _lua_Alloc frealloc;  /* function to reallocate memory */
  void *ud;         /* auxiliary data to 'frealloc' */
  _lu_mem totalbytes;  /* number of bytes currently allocated - GCdebt */
  _l_mem GCdebt;  /* bytes allocated not yet compensated by the collector */
  _lu_mem GCmemtrav;  /* memory traversed by the GC */
  _lu_mem GCestimate;  /* an estimate of the non-garbage memory in use */
  _stringtable strt;  /* hash table for strings */
  _TValue l_registry;
  unsigned int seed;  /* randomized seed for hashes */
  _lu_byte currentwhite;
  _lu_byte gcstate;  /* state of garbage collector */
  _lu_byte gckind;  /* kind of GC running */
  _lu_byte gcrunning;  /* true if GC is running */
  _GCObject *allgc;  /* list of all collectable objects */
  _GCObject **sweepgc;  /* current position of sweep in list */
  _GCObject *finobj;  /* list of collectable objects with finalizers */
  _GCObject *gray;  /* list of gray objects */
  _GCObject *grayagain;  /* list of objects to be traversed atomically */
  _GCObject *weak;  /* list of tables with weak values */
  _GCObject *ephemeron;  /* list of ephemeron tables (weak keys) */
  _GCObject *allweak;  /* list of all-weak tables */
  _GCObject *tobefnz;  /* list of userdata to be GC */
  _GCObject *fixedgc;  /* list of objects not to be collected */
  struct _lua_State *twups;  /* list of threads with open upvalues */
  _Mbuffer buff;  /* temporary buffer for string concatenation */
  unsigned int gcfinnum;  /* number of finalizers to call in each GC step */
  int gcpause;  /* size of pause between successive GCs */
  int gcstepmul;  /* GC 'granularity' */
  _lua_CFunction panic;  /* to be called in unprotected errors */
  struct _lua_State *mainthread;
  const _lua_Number *version;  /* pointer to version number */
  _TString *memerrmsg;  /* memory-_error message */
  _TString *tmname[_TM_N];  /* array with tag-method names */
  struct _Table *mt[_LUA_NUMTAGS];  /* metatables for basic types */
  _TString *strcache[_STRCACHE_SIZE][1];  /* cache for strings in API */
} _global_State;


/*
** 'per thread' state
*/
struct _lua_State {
  _CommonHeader;
  _lu_byte status;
  _StkId top;  /* first free slot in the stack */
  _global_State *l_G;
  _CallInfo *ci;  /* call info for current function */
  const _Instruction *oldpc;  /* last pc traced */
  _StkId stack_last;  /* last free slot in the stack */
  _StkId stack;  /* stack base */
  _UpVal *openupval;  /* list of open upvalues in this stack */
  _GCObject *gclist;
  struct _lua_State *twups;  /* list of threads with open upvalues */
  struct _lua_longjmp *errorJmp;  /* current _error _recover point */
  _CallInfo base_ci;  /* _CallInfo for first level (C calling Lua) */
  _lua_Hook hook;
  ptrdiff_t errfunc;  /* current _error handling function (stack index) */
  int stacksize;
  int basehookcount;
  int hookcount;
  unsigned short nny;  /* number of non-yieldable calls in stack */
  unsigned short nCcalls;  /* number of nested C calls */
  _lu_byte hookmask;
  _lu_byte allowhook;
};


#define _G(L)	(L->l_G)


/*
** Union of all collectable objects (only for conversions)
*/
union _GCUnion {
  _GCObject gc;  /* common header */
  struct _TString ts;
  struct _Udata _u;
  union _Closure cl;
  struct _Table h;
  struct _Proto p;
  struct _lua_State th;  /* thread */
};


#define _cast_u(o)	_cast(union _GCUnion *, (o))

/* macros to convert a _GCObject into a specific value */
#define _gco2ts(o)  \
	_check_exp(_novariant((o)->tt) == _LUA_TSTRING, &((_cast_u(o))->ts))
#define _gco2u(o)  _check_exp((o)->tt == _LUA_TUSERDATA, &((_cast_u(o))->_u))
#define _gco2lcl(o)  _check_exp((o)->tt == _LUA_TLCL, &((_cast_u(o))->cl.l))
#define _gco2ccl(o)  _check_exp((o)->tt == _LUA_TCCL, &((_cast_u(o))->cl.c))
#define _gco2cl(o)  \
	_check_exp(_novariant((o)->tt) == _LUA_TFUNCTION, &((_cast_u(o))->cl))
#define _gco2t(o)  _check_exp((o)->tt == _LUA_TTABLE, &((_cast_u(o))->h))
#define _gco2p(o)  _check_exp((o)->tt == _LUA_TPROTO, &((_cast_u(o))->p))
#define _gco2th(o)  _check_exp((o)->tt == _LUA_TTHREAD, &((_cast_u(o))->th))


/* macro to convert a Lua object into a _GCObject */
#define _obj2gco(v) \
	_check_exp(_novariant((v)->tt) < _LUA_TDEADKEY, (&(_cast_u(v)->gc)))


/* actual number of total bytes allocated */
#define _gettotalbytes(g)	((g)->totalbytes + (g)->GCdebt)

_LUAI_FUNC void _luaE_setdebt (_global_State *g, _l_mem debt);
_LUAI_FUNC void _luaE_freethread (_lua_State *L, _lua_State *L1);
_LUAI_FUNC _CallInfo *_luaE_extendCI (_lua_State *L);
_LUAI_FUNC void _luaE_freeCI (_lua_State *L);
_LUAI_FUNC void _luaE_shrinkCI (_lua_State *L);


#endif

