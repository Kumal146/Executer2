/*
** $Id: lgc.c,v 2.205 2015/03/25 13:42:19 roberto Exp $
** Garbage Collector
** See Copyright Notice in lua.h
*/

#define _lgc_c
#define _LUA_CORE

#include "_lprefix.h"


#include <string.h>

#include "_lua.h"

#include "_ldebug.h"
#include "_ldo.h"
#include "_lfunc.h"
#include "_lgc.h"
#include "_lmem.h"
#include "_lobject.h"
#include "_lstate.h"
#include "_lstring.h"
#include "_ltable.h"
#include "_ltm.h"


/*
** internal state for collector while inside the _atomic phase. The
** collector should never be in this state while running regular code.
*/
#define _GCSinsideatomic		(_GCSpause + 1)

/*
** cost of sweeping one element (the size of a small object divided
** by some adjust for the sweep speed)
*/
#define _GCSWEEPCOST	((sizeof(_TString) + 4) / 4)

/* maximum number of elements to sweep in each single step */
#define _GCSWEEPMAX	(_cast_int((_GCSTEPSIZE / _GCSWEEPCOST) / 4))

/* cost of calling one finalizer */
#define _GCFINALIZECOST	_GCSWEEPCOST


/*
** macro to adjust 'stepmul': 'stepmul' is actually used like
** 'stepmul / _STEPMULADJ' (value chosen by tests)
*/
#define _STEPMULADJ		200


/*
** macro to adjust 'pause': 'pause' is actually used like
** 'pause / _PAUSEADJ' (value chosen by tests)
*/
#define _PAUSEADJ		100


/*
** '_makewhite' erases all color bits then sets only the current white
** bit
*/
#define _maskcolors	(~(_bitmask(_BLACKBIT) | _WHITEBITS))
#define _makewhite(g,x)	\
 (x->marked = _cast_byte((x->marked & _maskcolors) | _luaC_white(g)))

#define _white2gray(x)	_resetbits(x->marked, _WHITEBITS)
#define _black2gray(x)	_resetbit(x->marked, _BLACKBIT)


#define _valiswhite(x)   (_iscollectable(x) && _iswhite(_gcvalue(x)))

#define _checkdeadkey(n)	_lua_assert(!_ttisdeadkey(_gkey(n)) || _ttisnil(_gval(n)))


#define _checkconsistency(obj)  \
  _lua_longassert(!_iscollectable(obj) || _righttt(obj))


#define _markvalue(g,o) { _checkconsistency(o); \
  if (_valiswhite(o)) _reallymarkobject(g,_gcvalue(o)); }

#define _markobject(g,t)	{ if (_iswhite(t)) _reallymarkobject(g, _obj2gco(t)); }

/*
** mark an object that can be NULL (either because it is really optional,
** or it was stripped as debug info, or inside an uncompleted structure)
*/
#define _markobjectN(g,t)	{ if (t) _markobject(g,t); }

static void _reallymarkobject (_global_State *g, _GCObject *o);


/*
** {======================================================
** Generic functions
** =======================================================
*/


/*
** one after last element in a hash array
*/
#define _gnodelast(h)	_gnode(h, _cast(size_t, _sizenode(h)))


/*
** link collectable object 'o' into list pointed by 'p'
*/
#define _linkgclist(o,p)	((o)->gclist = (p), (p) = _obj2gco(o))


/*
** if key is not marked, mark its entry as dead (therefore removing it
** from the table)
*/
static void _removeentry (_Node *n) {
  _lua_assert(_ttisnil(_gval(n)));
  if (_valiswhite(_gkey(n)))
    _setdeadvalue(_wgkey(n));  /* unused and unmarked key; remove it */
}


/*
** tells whether a key or value can be cleared from a weak
** table. Non-collectable objects are never removed from weak
** tables. Strings behave as 'values', so are never removed too. for
** other objects: if really collected, _cannot keep them; for objects
** being finalized, keep them in keys, but not in values
*/
static int _iscleared (_global_State *g, const _TValue *o) {
  if (!_iscollectable(o)) return 0;
  else if (_ttisstring(o)) {
    _markobject(g, _tsvalue(o));  /* strings are 'values', so are never weak */
    return 0;
  }
  else return _iswhite(_gcvalue(o));
}


/*
** barrier that moves collector forward, that is, mark the white object
** being pointed by a black object. (If in sweep phase, clear the black
** object to white [sweep it] to avoid other barrier calls for this
** same object.)
*/
void _luaC_barrier_ (_lua_State *L, _GCObject *o, _GCObject *v) {
  _global_State *g = _G(L);
  _lua_assert(_isblack(o) && _iswhite(v) && !_isdead(g, v) && !_isdead(g, o));
  if (_keepinvariant(g))  /* must keep invariant? */
    _reallymarkobject(g, v);  /* restore invariant */
  else {  /* sweep phase */
    _lua_assert(_issweepphase(g));
    _makewhite(g, o);  /* mark main obj. as white to avoid other barriers */
  }
}


/*
** barrier that moves collector backward, that is, mark the black object
** pointing to a white object as gray again.
*/
void _luaC_barrierback_ (_lua_State *L, _Table *t) {
  _global_State *g = _G(L);
  _lua_assert(_isblack(t) && !_isdead(g, t));
  _black2gray(t);  /* make table gray (again) */
  _linkgclist(t, g->grayagain);
}


/*
** barrier for assignments to closed upvalues. Because upvalues are
** shared among closures, it is impossible to know the color of all
** closures pointing to it. So, we assume that the object being assigned
** must be marked.
*/
void _luaC_upvalbarrier_ (_lua_State *L, _UpVal *uv) {
  _global_State *g = _G(L);
  _GCObject *o = _gcvalue(uv->v);
  _lua_assert(!_upisopen(uv));  /* ensured by macro _luaC_upvalbarrier */
  if (_keepinvariant(g))
    _markobject(g, o);
}


void _luaC_fix (_lua_State *L, _GCObject *o) {
  _global_State *g = _G(L);
  _lua_assert(g->allgc == o);  /* object must be 1st in 'allgc' list! */
  _white2gray(o);  /* they will be gray forever */
  g->allgc = o->_next;  /* remove object from 'allgc' list */
  o->_next = g->fixedgc;  /* link it to 'fixedgc' list */
  g->fixedgc = o;
}


/*
** create a new collectable object (with given type and size) and link
** it to 'allgc' list.
*/
_GCObject *_luaC_newobj (_lua_State *L, int tt, size_t sz) {
  _global_State *g = _G(L);
  _GCObject *o = _cast(_GCObject *, _luaM_newobject(L, _novariant(tt), sz));
  o->marked = _luaC_white(g);
  o->tt = tt;
  o->_next = g->allgc;
  g->allgc = o;
  return o;
}

/* }====================================================== */



/*
** {======================================================
** Mark functions
** =======================================================
*/


/*
** mark an object. Userdata, strings, and closed upvalues are visited
** and turned black here. Other objects are marked gray and added
** to appropriate list to be visited (and turned black) later. (Open
** upvalues are already linked in 'headuv' list.)
*/
static void _reallymarkobject (_global_State *g, _GCObject *o) {
 reentry:
  _white2gray(o);
  switch (o->tt) {
    case _LUA_TSHRSTR: {
      _gray2black(o);
      g->GCmemtrav += _sizelstring(_gco2ts(o)->shrlen);
      break;
    }
    case _LUA_TLNGSTR: {
      _gray2black(o);
      g->GCmemtrav += _sizelstring(_gco2ts(o)->_u.lnglen);
      break;
    }
    case _LUA_TUSERDATA: {
      _TValue _uvalue;
      _markobjectN(g, _gco2u(o)->metatable);  /* mark its metatable */
      _gray2black(o);
      g->GCmemtrav += _sizeudata(_gco2u(o));
      _getuservalue(g->mainthread, _gco2u(o), &_uvalue);
      if (_valiswhite(&_uvalue)) {  /* _markvalue(g, &_uvalue); */
        o = _gcvalue(&_uvalue);
        goto reentry;
      }
      break;
    }
    case _LUA_TLCL: {
      _linkgclist(_gco2lcl(o), g->gray);
      break;
    }
    case _LUA_TCCL: {
      _linkgclist(_gco2ccl(o), g->gray);
      break;
    }
    case _LUA_TTABLE: {
      _linkgclist(_gco2t(o), g->gray);
      break;
    }
    case _LUA_TTHREAD: {
      _linkgclist(_gco2th(o), g->gray);
      break;
    }
    case _LUA_TPROTO: {
      _linkgclist(_gco2p(o), g->gray);
      break;
    }
    default: _lua_assert(0); break;
  }
}


/*
** mark metamethods for basic types
*/
static void _markmt (_global_State *g) {
  int i;
  for (i=0; i < _LUA_NUMTAGS; i++)
    _markobjectN(g, g->mt[i]);
}


/*
** mark all objects in list of being-finalized
*/
static void _markbeingfnz (_global_State *g) {
  _GCObject *o;
  for (o = g->tobefnz; o != NULL; o = o->_next)
    _markobject(g, o);
}


/*
** Mark all values stored in marked open upvalues from non-marked threads.
** (Values from marked threads were already marked when traversing the
** thread.) Remove from the list threads that no longer have upvalues and
** not-marked threads.
*/
static void _remarkupvals (_global_State *g) {
  _lua_State *thread;
  _lua_State **p = &g->twups;
  while ((thread = *p) != NULL) {
    _lua_assert(!_isblack(thread));  /* threads are never black */
    if (_isgray(thread) && thread->openupval != NULL)
      p = &thread->twups;  /* keep marked thread with upvalues in the list */
    else {  /* thread is not marked or without upvalues */
      _UpVal *uv;
      *p = thread->twups;  /* remove thread from the list */
      thread->twups = thread;  /* mark that it is out of list */
      for (uv = thread->openupval; uv != NULL; uv = uv->_u.open._next) {
        if (uv->_u.open.touched) {
          _markvalue(g, uv->v);  /* remark upvalue's value */
          uv->_u.open.touched = 0;
        }
      }
    }
  }
}


/*
** mark root set and reset all gray lists, to start a new collection
*/
static void _restartcollection (_global_State *g) {
  g->gray = g->grayagain = NULL;
  g->weak = g->allweak = g->ephemeron = NULL;
  _markobject(g, g->mainthread);
  _markvalue(g, &g->l_registry);
  _markmt(g);
  _markbeingfnz(g);  /* mark any finalizing object left from previous cycle */
}

/* }====================================================== */


/*
** {======================================================
** Traverse functions
** =======================================================
*/

/*
** Traverse a table with weak values and link it to proper list. During
** propagate phase, keep it in 'grayagain' list, to be revisited in the
** _atomic phase. In the _atomic phase, if table has any white value,
** put it in 'weak' list, to be cleared.
*/
static void _traverseweakvalue (_global_State *g, _Table *h) {
  _Node *n, *limit = _gnodelast(h);
  /* if there is array part, assume it may have white values (it is not
     worth traversing it now just to _check) */
  int hasclears = (h->sizearray > 0);
  for (n = _gnode(h, 0); n < limit; n++) {  /* traverse hash part */
    _checkdeadkey(n);
    if (_ttisnil(_gval(n)))  /* entry is empty? */
      _removeentry(n);  /* remove it */
    else {
      _lua_assert(!_ttisnil(_gkey(n)));
      _markvalue(g, _gkey(n));  /* mark key */
      if (!hasclears && _iscleared(g, _gval(n)))  /* is there a white value? */
        hasclears = 1;  /* table will have to be cleared */
    }
  }
  if (g->gcstate == _GCSpropagate)
    _linkgclist(h, g->grayagain);  /* must retraverse it in _atomic phase */
  else if (hasclears)
    _linkgclist(h, g->weak);  /* has to be cleared later */
}


/*
** Traverse an ephemeron table and link it to proper list. Returns true
** iff any object was marked during this traversal (which implies that
** convergence has to continue). During propagation phase, keep table
** in 'grayagain' list, to be visited again in the _atomic phase. In
** the _atomic phase, if table has any white->white entry, it has to
** be revisited during ephemeron convergence (as that key may turn
** black). Otherwise, if it has any white key, table has to be cleared
** (in the _atomic phase).
*/
static int _traverseephemeron (_global_State *g, _Table *h) {
  int marked = 0;  /* true if an object is marked in this traversal */
  int hasclears = 0;  /* true if table has white keys */
  int hasww = 0;  /* true if table has entry "white-key -> white-value" */
  _Node *n, *limit = _gnodelast(h);
  unsigned int i;
  /* traverse array part */
  for (i = 0; i < h->sizearray; i++) {
    if (_valiswhite(&h->array[i])) {
      marked = 1;
      _reallymarkobject(g, _gcvalue(&h->array[i]));
    }
  }
  /* traverse hash part */
  for (n = _gnode(h, 0); n < limit; n++) {
    _checkdeadkey(n);
    if (_ttisnil(_gval(n)))  /* entry is empty? */
      _removeentry(n);  /* remove it */
    else if (_iscleared(g, _gkey(n))) {  /* key is not marked (yet)? */
      hasclears = 1;  /* table must be cleared */
      if (_valiswhite(_gval(n)))  /* value not marked yet? */
        hasww = 1;  /* white-white entry */
    }
    else if (_valiswhite(_gval(n))) {  /* value not marked yet? */
      marked = 1;
      _reallymarkobject(g, _gcvalue(_gval(n)));  /* mark it now */
    }
  }
  /* link table into proper list */
  if (g->gcstate == _GCSpropagate)
    _linkgclist(h, g->grayagain);  /* must retraverse it in _atomic phase */
  else if (hasww)  /* table has white->white entries? */
    _linkgclist(h, g->ephemeron);  /* have to propagate again */
  else if (hasclears)  /* table has white keys? */
    _linkgclist(h, g->allweak);  /* may have to clean white keys */
  return marked;
}


static void _traversestrongtable (_global_State *g, _Table *h) {
  _Node *n, *limit = _gnodelast(h);
  unsigned int i;
  for (i = 0; i < h->sizearray; i++)  /* traverse array part */
    _markvalue(g, &h->array[i]);
  for (n = _gnode(h, 0); n < limit; n++) {  /* traverse hash part */
    _checkdeadkey(n);
    if (_ttisnil(_gval(n)))  /* entry is empty? */
      _removeentry(n);  /* remove it */
    else {
      _lua_assert(!_ttisnil(_gkey(n)));
      _markvalue(g, _gkey(n));  /* mark key */
      _markvalue(g, _gval(n));  /* mark value */
    }
  }
}


static _lu_mem _traversetable (_global_State *g, _Table *h) {
  const char *weakkey, *weakvalue;
  const _TValue *mode = _gfasttm(g, h->metatable, _TM_MODE);
  _markobjectN(g, h->metatable);
  if (mode && _ttisstring(mode) &&  /* is there a weak mode? */
      ((weakkey = strchr(_svalue(mode), 'k')),
       (weakvalue = strchr(_svalue(mode), 'v')),
       (weakkey || weakvalue))) {  /* is really weak? */
    _black2gray(h);  /* keep table gray */
    if (!weakkey)  /* strong keys? */
      _traverseweakvalue(g, h);
    else if (!weakvalue)  /* strong values? */
      _traverseephemeron(g, h);
    else  /* all weak */
      _linkgclist(h, g->allweak);  /* nothing to traverse now */
  }
  else  /* not weak */
    _traversestrongtable(g, h);
  return sizeof(_Table) + sizeof(_TValue) * h->sizearray +
                         sizeof(_Node) * _cast(size_t, _sizenode(h));
}


/*
** Traverse a prototype. (While a prototype is being build, its
** arrays can be larger than needed; the extra slots are filled with
** NULL, so the use of '_markobjectN')
*/
static int _traverseproto (_global_State *g, _Proto *f) {
  int i;
  if (f->cache && _iswhite(f->cache))
    f->cache = NULL;  /* allow cache to be collected */
  _markobjectN(g, f->source);
  for (i = 0; i < f->sizek; i++)  /* mark literals */
    _markvalue(g, &f->k[i]);
  for (i = 0; i < f->sizeupvalues; i++)  /* mark upvalue names */
    _markobjectN(g, f->upvalues[i].name);
  for (i = 0; i < f->sizep; i++)  /* mark nested protos */
    _markobjectN(g, f->p[i]);
  for (i = 0; i < f->sizelocvars; i++)  /* mark local-variable names */
    _markobjectN(g, f->locvars[i].varname);
  return sizeof(_Proto) + sizeof(_Instruction) * f->sizecode +
                         sizeof(_Proto *) * f->sizep +
                         sizeof(_TValue) * f->sizek +
                         sizeof(int) * f->sizelineinfo +
                         sizeof(_LocVar) * f->sizelocvars +
                         sizeof(_Upvaldesc) * f->sizeupvalues;
}


static _lu_mem _traverseCclosure (_global_State *g, _CClosure *cl) {
  int i;
  for (i = 0; i < cl->nupvalues; i++)  /* mark its upvalues */
    _markvalue(g, &cl->upvalue[i]);
  return _sizeCclosure(cl->nupvalues);
}

/*
** open upvalues point to values in a thread, so those values should
** be marked when the thread is traversed except in the _atomic phase
** (because then the value _cannot be changed by the thread and the
** thread may not be traversed again)
*/
static _lu_mem _traverseLclosure (_global_State *g, _LClosure *cl) {
  int i;
  _markobjectN(g, cl->p);  /* mark its prototype */
  for (i = 0; i < cl->nupvalues; i++) {  /* mark its upvalues */
    _UpVal *uv = cl->upvals[i];
    if (uv != NULL) {
      if (_upisopen(uv) && g->gcstate != _GCSinsideatomic)
        uv->_u.open.touched = 1;  /* can be marked in '_remarkupvals' */
      else
        _markvalue(g, uv->v);
    }
  }
  return _sizeLclosure(cl->nupvalues);
}


static _lu_mem _traversethread (_global_State *g, _lua_State *th) {
  _StkId o = th->stack;
  if (o == NULL)
    return 1;  /* stack not completely built yet */
  _lua_assert(g->gcstate == _GCSinsideatomic ||
             th->openupval == NULL || _isintwups(th));
  for (; o < th->top; o++)  /* mark live elements in the stack */
    _markvalue(g, o);
  if (g->gcstate == _GCSinsideatomic) {  /* final traversal? */
    _StkId lim = th->stack + th->stacksize;  /* real end of stack */
    for (; o < lim; o++)  /* clear not-marked stack slice */
      _setnilvalue(o);
    /* '_remarkupvals' may have removed thread from 'twups' list */ 
    if (!_isintwups(th) && th->openupval != NULL) {
      th->twups = g->twups;  /* link it back to the list */
      g->twups = th;
    }
  }
  else if (g->gckind != _KGC_EMERGENCY)
    _luaD_shrinkstack(th); /* do not change stack in emergency cycle */
  return (sizeof(_lua_State) + sizeof(_TValue) * th->stacksize);
}


/*
** traverse one gray object, turning it to black (except for threads,
** which are always gray).
*/
static void _propagatemark (_global_State *g) {
  _lu_mem size;
  _GCObject *o = g->gray;
  _lua_assert(_isgray(o));
  _gray2black(o);
  switch (o->tt) {
    case _LUA_TTABLE: {
      _Table *h = _gco2t(o);
      g->gray = h->gclist;  /* remove from 'gray' list */
      size = _traversetable(g, h);
      break;
    }
    case _LUA_TLCL: {
      _LClosure *cl = _gco2lcl(o);
      g->gray = cl->gclist;  /* remove from 'gray' list */
      size = _traverseLclosure(g, cl);
      break;
    }
    case _LUA_TCCL: {
      _CClosure *cl = _gco2ccl(o);
      g->gray = cl->gclist;  /* remove from 'gray' list */
      size = _traverseCclosure(g, cl);
      break;
    }
    case _LUA_TTHREAD: {
      _lua_State *th = _gco2th(o);
      g->gray = th->gclist;  /* remove from 'gray' list */
      _linkgclist(th, g->grayagain);  /* insert into 'grayagain' list */
      _black2gray(o);
      size = _traversethread(g, th);
      break;
    }
    case _LUA_TPROTO: {
      _Proto *p = _gco2p(o);
      g->gray = p->gclist;  /* remove from 'gray' list */
      size = _traverseproto(g, p);
      break;
    }
    default: _lua_assert(0); return;
  }
  g->GCmemtrav += size;
}


static void _propagateall (_global_State *g) {
  while (g->gray) _propagatemark(g);
}


static void _convergeephemerons (_global_State *g) {
  int changed;
  do {
    _GCObject *w;
    _GCObject *_next = g->ephemeron;  /* get ephemeron list */
    g->ephemeron = NULL;  /* tables may return to this list when traversed */
    changed = 0;
    while ((w = _next) != NULL) {
      _next = _gco2t(w)->gclist;
      if (_traverseephemeron(g, _gco2t(w))) {  /* traverse marked some value? */
        _propagateall(g);  /* propagate changes */
        changed = 1;  /* will have to revisit all ephemeron tables */
      }
    }
  } while (changed);
}

/* }====================================================== */


/*
** {======================================================
** Sweep Functions
** =======================================================
*/


/*
** clear entries with unmarked keys from all weaktables in list 'l' up
** to element 'f'
*/
static void _clearkeys (_global_State *g, _GCObject *l, _GCObject *f) {
  for (; l != f; l = _gco2t(l)->gclist) {
    _Table *h = _gco2t(l);
    _Node *n, *limit = _gnodelast(h);
    for (n = _gnode(h, 0); n < limit; n++) {
      if (!_ttisnil(_gval(n)) && (_iscleared(g, _gkey(n)))) {
        _setnilvalue(_gval(n));  /* remove value ... */
        _removeentry(n);  /* and remove entry from table */
      }
    }
  }
}


/*
** clear entries with unmarked values from all weaktables in list 'l' up
** to element 'f'
*/
static void _clearvalues (_global_State *g, _GCObject *l, _GCObject *f) {
  for (; l != f; l = _gco2t(l)->gclist) {
    _Table *h = _gco2t(l);
    _Node *n, *limit = _gnodelast(h);
    unsigned int i;
    for (i = 0; i < h->sizearray; i++) {
      _TValue *o = &h->array[i];
      if (_iscleared(g, o))  /* value was collected? */
        _setnilvalue(o);  /* remove value */
    }
    for (n = _gnode(h, 0); n < limit; n++) {
      if (!_ttisnil(_gval(n)) && _iscleared(g, _gval(n))) {
        _setnilvalue(_gval(n));  /* remove value ... */
        _removeentry(n);  /* and remove entry from table */
      }
    }
  }
}


void _luaC_upvdeccount (_lua_State *L, _UpVal *uv) {
  _lua_assert(uv->refcount > 0);
  uv->refcount--;
  if (uv->refcount == 0 && !_upisopen(uv))
    _luaM_free(L, uv);
}


static void _freeLclosure (_lua_State *L, _LClosure *cl) {
  int i;
  for (i = 0; i < cl->nupvalues; i++) {
    _UpVal *uv = cl->upvals[i];
    if (uv)
      _luaC_upvdeccount(L, uv);
  }
  _luaM_freemem(L, cl, _sizeLclosure(cl->nupvalues));
}


static void _freeobj (_lua_State *L, _GCObject *o) {
  switch (o->tt) {
    case _LUA_TPROTO: _luaF_freeproto(L, _gco2p(o)); break;
    case _LUA_TLCL: {
      _freeLclosure(L, _gco2lcl(o));
      break;
    }
    case _LUA_TCCL: {
      _luaM_freemem(L, o, _sizeCclosure(_gco2ccl(o)->nupvalues));
      break;
    }
    case _LUA_TTABLE: _luaH_free(L, _gco2t(o)); break;
    case _LUA_TTHREAD: _luaE_freethread(L, _gco2th(o)); break;
    case _LUA_TUSERDATA: _luaM_freemem(L, o, _sizeudata(_gco2u(o))); break;
    case _LUA_TSHRSTR:
      _luaS_remove(L, _gco2ts(o));  /* remove it from hash table */
      _luaM_freemem(L, o, _sizelstring(_gco2ts(o)->shrlen));
      break;
    case _LUA_TLNGSTR: {
      _luaM_freemem(L, o, _sizelstring(_gco2ts(o)->_u.lnglen));
      break;
    }
    default: _lua_assert(0);
  }
}


#define _sweepwholelist(L,p)	_sweeplist(L,p,_MAX_LUMEM)
static _GCObject **_sweeplist (_lua_State *L, _GCObject **p, _lu_mem count);


/*
** sweep at most 'count' elements from a list of GCObjects erasing dead
** objects, where a dead object is one marked with the old (non current)
** white; change all non-dead objects back to white, preparing for _next
** collection cycle. Return where to continue the traversal or NULL if
** list is finished.
*/
static _GCObject **_sweeplist (_lua_State *L, _GCObject **p, _lu_mem count) {
  _global_State *g = _G(L);
  int ow = _otherwhite(g);
  int white = _luaC_white(g);  /* current white */
  while (*p != NULL && count-- > 0) {
    _GCObject *curr = *p;
    int marked = curr->marked;
    if (_isdeadm(ow, marked)) {  /* is 'curr' dead? */
      *p = curr->_next;  /* remove 'curr' from list */
      _freeobj(L, curr);  /* erase 'curr' */
    }
    else {  /* change mark to 'white' */
      curr->marked = _cast_byte((marked & _maskcolors) | white);
      p = &curr->_next;  /* go to _next element */
    }
  }
  return (*p == NULL) ? NULL : p;
}


/*
** sweep a list until a live object (or end of list)
*/
static _GCObject **_sweeptolive (_lua_State *L, _GCObject **p, int *n) {
  _GCObject **old = p;
  int i = 0;
  do {
    i++;
    p = _sweeplist(L, p, 1);
  } while (p == old);
  if (n) *n += i;
  return p;
}

/* }====================================================== */


/*
** {======================================================
** Finalization
** =======================================================
*/

/*
** If possible, free concatenation buffer and shrink string table
*/
static void _checkSizes (_lua_State *L, _global_State *g) {
  if (g->gckind != _KGC_EMERGENCY) {
    _l_mem olddebt = g->GCdebt;
    _luaZ_freebuffer(L, &g->buff);  /* free concatenation buffer */
    if (g->strt.nuse < g->strt.size / 4)  /* string table too big? */
      _luaS_resize(L, g->strt.size / 2);  /* shrink it a little */
    g->GCestimate += g->GCdebt - olddebt;  /* update estimate */
  }
}


static _GCObject *_udata2finalize (_global_State *g) {
  _GCObject *o = g->tobefnz;  /* get first element */
  _lua_assert(_tofinalize(o));
  g->tobefnz = o->_next;  /* remove it from 'tobefnz' list */
  o->_next = g->allgc;  /* return it to 'allgc' list */
  g->allgc = o;
  _resetbit(o->marked, _FINALIZEDBIT);  /* object is "normal" again */
  if (_issweepphase(g))
    _makewhite(g, o);  /* "sweep" object */
  return o;
}


static void _dothecall (_lua_State *L, void *ud) {
  _UNUSED(ud);
  _luaD_call(L, L->top - 2, 0, 0);
}


static void _GCTM (_lua_State *L, int propagateerrors) {
  _global_State *g = _G(L);
  const _TValue *tm;
  _TValue v;
  _setgcovalue(L, &v, _udata2finalize(g));
  tm = _luaT_gettmbyobj(L, &v, _TM_GC);
  if (tm != NULL && _ttisfunction(tm)) {  /* is there a finalizer? */
    int status;
    _lu_byte oldah = L->allowhook;
    int running  = g->gcrunning;
    L->allowhook = 0;  /* stop debug hooks during GC metamethod */
    g->gcrunning = 0;  /* avoid GC steps */
    _setobj2s(L, L->top, tm);  /* push finalizer... */
    _setobj2s(L, L->top + 1, &v);  /* ... and its argument */
    L->top += 2;  /* and (_next line) call the finalizer */
    status = _luaD_pcall(L, _dothecall, NULL, _savestack(L, L->top - 2), 0);
    L->allowhook = oldah;  /* restore hooks */
    g->gcrunning = running;  /* restore state */
    if (status != _LUA_OK && propagateerrors) {  /* _error while running __gc? */
      if (status == _LUA_ERRRUN) {  /* is there an _error object? */
        const char *msg = (_ttisstring(L->top - 1))
                            ? _svalue(L->top - 1)
                            : "no message";
        _luaO_pushfstring(L, "_error in __gc metamethod (%s)", msg);
        status = _LUA_ERRGCMM;  /* _error in __gc metamethod */
      }
      _luaD_throw(L, status);  /* re-throw _error */
    }
  }
}


/*
** call a few (up to 'g->gcfinnum') finalizers
*/
static int _runafewfinalizers (_lua_State *L) {
  _global_State *g = _G(L);
  unsigned int i;
  _lua_assert(!g->tobefnz || g->gcfinnum > 0);
  for (i = 0; g->tobefnz && i < g->gcfinnum; i++)
    _GCTM(L, 1);  /* call one finalizer */
  g->gcfinnum = (!g->tobefnz) ? 0  /* nothing more to finalize? */
                    : g->gcfinnum * 2;  /* else call a few more _next time */
  return i;
}


/*
** call all pending finalizers
*/
static void _callallpendingfinalizers (_lua_State *L, int propagateerrors) {
  _global_State *g = _G(L);
  while (g->tobefnz)
    _GCTM(L, propagateerrors);
}


/*
** find last '_next' _field in list 'p' list (to add elements in its end)
*/
static _GCObject **_findlast (_GCObject **p) {
  while (*p != NULL)
    p = &(*p)->_next;
  return p;
}


/*
** move all unreachable objects (or 'all' objects) that need
** finalization from list 'finobj' to list 'tobefnz' (to be finalized)
*/
static void _separatetobefnz (_global_State *g, int all) {
  _GCObject *curr;
  _GCObject **p = &g->finobj;
  _GCObject **lastnext = _findlast(&g->tobefnz);
  while ((curr = *p) != NULL) {  /* traverse all finalizable objects */
    _lua_assert(_tofinalize(curr));
    if (!(_iswhite(curr) || all))  /* not being collected? */
      p = &curr->_next;  /* don't bother with it */
    else {
      *p = curr->_next;  /* remove 'curr' from 'finobj' list */
      curr->_next = *lastnext;  /* link at the end of 'tobefnz' list */
      *lastnext = curr;
      lastnext = &curr->_next;
    }
  }
}


/*
** if object 'o' has a finalizer, remove it from 'allgc' list (must
** search the list to find it) and link it in 'finobj' list.
*/
void _luaC_checkfinalizer (_lua_State *L, _GCObject *o, _Table *mt) {
  _global_State *g = _G(L);
  if (_tofinalize(o) ||                 /* obj. is already marked... */
      _gfasttm(g, mt, _TM_GC) == NULL)   /* or has no finalizer? */
    return;  /* nothing to be done */
  else {  /* move 'o' to 'finobj' list */
    _GCObject **p;
    if (_issweepphase(g)) {
      _makewhite(g, o);  /* "sweep" object 'o' */
      if (g->sweepgc == &o->_next)  /* should not remove 'sweepgc' object */
        g->sweepgc = _sweeptolive(L, g->sweepgc, NULL);  /* change 'sweepgc' */
    }
    /* search for pointer pointing to 'o' */
    for (p = &g->allgc; *p != o; p = &(*p)->_next) { /* empty */ }
    *p = o->_next;  /* remove 'o' from 'allgc' list */
    o->_next = g->finobj;  /* link it in 'finobj' list */
    g->finobj = o;
    _l_setbit(o->marked, _FINALIZEDBIT);  /* mark it as such */
  }
}

/* }====================================================== */



/*
** {======================================================
** GC control
** =======================================================
*/


/*
** Set a reasonable "time" to wait before starting a new GC cycle; cycle
** will start when memory use hits threshold. (Division by 'estimate'
** should be OK: it _cannot be zero (because Lua _cannot even start with
** less than _PAUSEADJ bytes).
*/
static void _setpause (_global_State *g) {
  _l_mem threshold, debt;
  _l_mem estimate = g->GCestimate / _PAUSEADJ;  /* adjust 'estimate' */
  _lua_assert(estimate > 0);
  threshold = (g->gcpause < _MAX_LMEM / estimate)  /* overflow? */
            ? estimate * g->gcpause  /* no overflow */
            : _MAX_LMEM;  /* overflow; truncate to maximum */
  debt = _gettotalbytes(g) - threshold;
  _luaE_setdebt(g, debt);
}


/*
** Enter first sweep phase.
** The call to '_sweeptolive' makes pointer point to an object inside
** the list (instead of to the header), so that the real sweep do not
** need to skip objects created between "now" and the start of the real
** sweep.
** Returns how many objects it swept.
*/
static int _entersweep (_lua_State *L) {
  _global_State *g = _G(L);
  int n = 0;
  g->gcstate = _GCSswpallgc;
  _lua_assert(g->sweepgc == NULL);
  g->sweepgc = _sweeptolive(L, &g->allgc, &n);
  return n;
}


void _luaC_freeallobjects (_lua_State *L) {
  _global_State *g = _G(L);
  _separatetobefnz(g, 1);  /* separate all objects with finalizers */
  _lua_assert(g->finobj == NULL);
  _callallpendingfinalizers(L, 0);
  _lua_assert(g->tobefnz == NULL);
  g->currentwhite = _WHITEBITS; /* this "white" makes all objects look dead */
  g->gckind = _KGC_NORMAL;
  _sweepwholelist(L, &g->finobj);
  _sweepwholelist(L, &g->allgc);
  _sweepwholelist(L, &g->fixedgc);  /* collect fixed objects */
  _lua_assert(g->strt.nuse == 0);
}


static _l_mem _atomic (_lua_State *L) {
  _global_State *g = _G(L);
  _l_mem work;
  _GCObject *origweak, *origall;
  _GCObject *grayagain = g->grayagain;  /* _save original list */
  _lua_assert(g->ephemeron == NULL && g->weak == NULL);
  _lua_assert(!_iswhite(g->mainthread));
  g->gcstate = _GCSinsideatomic;
  g->GCmemtrav = 0;  /* start counting work */
  _markobject(g, L);  /* mark running thread */
  /* registry and global metatables may be changed by API */
  _markvalue(g, &g->l_registry);
  _markmt(g);  /* mark global metatables */
  /* remark occasional upvalues of (maybe) dead threads */
  _remarkupvals(g);
  _propagateall(g);  /* propagate changes */
  work = g->GCmemtrav;  /* stop counting (do not recount 'grayagain') */
  g->gray = grayagain;
  _propagateall(g);  /* traverse 'grayagain' list */
  g->GCmemtrav = 0;  /* restart counting */
  _convergeephemerons(g);
  /* at this point, all strongly accessible objects are marked. */
  /* Clear values from weak tables, before checking finalizers */
  _clearvalues(g, g->weak, NULL);
  _clearvalues(g, g->allweak, NULL);
  origweak = g->weak; origall = g->allweak;
  work += g->GCmemtrav;  /* stop counting (objects being finalized) */
  _separatetobefnz(g, 0);  /* separate objects to be finalized */
  g->gcfinnum = 1;  /* there may be objects to be finalized */
  _markbeingfnz(g);  /* mark objects that will be finalized */
  _propagateall(g);  /* remark, to propagate 'resurrection' */
  g->GCmemtrav = 0;  /* restart counting */
  _convergeephemerons(g);
  /* at this point, all resurrected objects are marked. */
  /* remove dead objects from weak tables */
  _clearkeys(g, g->ephemeron, NULL);  /* clear keys from all ephemeron tables */
  _clearkeys(g, g->allweak, NULL);  /* clear keys from all 'allweak' tables */
  /* clear values from resurrected weak tables */
  _clearvalues(g, g->weak, origweak);
  _clearvalues(g, g->allweak, origall);
  _luaS_clearcache(g);
  g->currentwhite = _cast_byte(_otherwhite(g));  /* flip current white */
  work += g->GCmemtrav;  /* complete counting */
  return work;  /* estimate of memory marked by '_atomic' */
}


static _lu_mem _sweepstep (_lua_State *L, _global_State *g,
                         int nextstate, _GCObject **nextlist) {
  if (g->sweepgc) {
    _l_mem olddebt = g->GCdebt;
    g->sweepgc = _sweeplist(L, g->sweepgc, _GCSWEEPMAX);
    g->GCestimate += g->GCdebt - olddebt;  /* update estimate */
    if (g->sweepgc)  /* is there still something to sweep? */
      return (_GCSWEEPMAX * _GCSWEEPCOST);
  }
  /* else enter _next state */
  g->gcstate = nextstate;
  g->sweepgc = nextlist;
  return 0;
}


static _lu_mem _singlestep (_lua_State *L) {
  _global_State *g = _G(L);
  switch (g->gcstate) {
    case _GCSpause: {
      g->GCmemtrav = g->strt.size * sizeof(_GCObject*);
      _restartcollection(g);
      g->gcstate = _GCSpropagate;
      return g->GCmemtrav;
    }
    case _GCSpropagate: {
      g->GCmemtrav = 0;
      _lua_assert(g->gray);
      _propagatemark(g);
       if (g->gray == NULL)  /* no more gray objects? */
        g->gcstate = _GCSatomic;  /* finish propagate phase */
      return g->GCmemtrav;  /* memory traversed in this step */
    }
    case _GCSatomic: {
      _lu_mem work;
      int sw;
      _propagateall(g);  /* make sure gray list is empty */
      work = _atomic(L);  /* work is what was traversed by '_atomic' */
      sw = _entersweep(L);
      g->GCestimate = _gettotalbytes(g);  /* first estimate */;
      return work + sw * _GCSWEEPCOST;
    }
    case _GCSswpallgc: {  /* sweep "regular" objects */
      return _sweepstep(L, g, _GCSswpfinobj, &g->finobj);
    }
    case _GCSswpfinobj: {  /* sweep objects with finalizers */
      return _sweepstep(L, g, _GCSswptobefnz, &g->tobefnz);
    }
    case _GCSswptobefnz: {  /* sweep objects to be finalized */
      return _sweepstep(L, g, _GCSswpend, NULL);
    }
    case _GCSswpend: {  /* finish sweeps */
      _makewhite(g, g->mainthread);  /* sweep main thread */
      _checkSizes(L, g);
      g->gcstate = _GCScallfin;
      return 0;
    }
    case _GCScallfin: {  /* call remaining finalizers */
      if (g->tobefnz && g->gckind != _KGC_EMERGENCY) {
        int n = _runafewfinalizers(L);
        return (n * _GCFINALIZECOST);
      }
      else {  /* emergency mode or no more finalizers */
        g->gcstate = _GCSpause;  /* finish collection */
        return 0;
      }
    }
    default: _lua_assert(0); return 0;
  }
}


/*
** advances the garbage collector until it reaches a state allowed
** by 'statemask'
*/
void _luaC_runtilstate (_lua_State *L, int statesmask) {
  _global_State *g = _G(L);
  while (!_testbit(statesmask, g->gcstate))
    _singlestep(L);
}


/*
** get GC debt and convert it from Kb to 'work units' (avoid zero debt
** and overflows)
*/
static _l_mem _getdebt (_global_State *g) {
  _l_mem debt = g->GCdebt;
  int stepmul = g->gcstepmul;
  debt = (debt / _STEPMULADJ) + 1;
  debt = (debt < _MAX_LMEM / stepmul) ? debt * stepmul : _MAX_LMEM;
  return debt;
}

/*
** performs a basic GC step when collector is running
*/
void _luaC_step (_lua_State *L) {
  _global_State *g = _G(L);
  _l_mem debt = _getdebt(g);  /* GC deficit (be paid now) */
  if (!g->gcrunning) {  /* not running? */
    _luaE_setdebt(g, -_GCSTEPSIZE * 10);  /* avoid being called too often */
    return;
  }
  do {  /* repeat until pause or enough "credit" (negative debt) */
    _lu_mem work = _singlestep(L);  /* perform one single step */
    debt -= work;
  } while (debt > -_GCSTEPSIZE && g->gcstate != _GCSpause);
  if (g->gcstate == _GCSpause)
    _setpause(g);  /* pause until _next cycle */
  else {
    debt = (debt / g->gcstepmul) * _STEPMULADJ;  /* convert 'work units' to Kb */
    _luaE_setdebt(g, debt);
    _runafewfinalizers(L);
  }
}


/*
** Performs a full GC cycle; if 'isemergency', set a flag to avoid
** some operations which could change the interpreter state in some
** unexpected ways (running finalizers and shrinking some structures).
** Before running the collection, _check '_keepinvariant'; if it is true,
** there may be some objects marked as black, so the collector has
** to sweep all objects to turn them back to white (as white has not
** changed, nothing will be collected).
*/
void _luaC_fullgc (_lua_State *L, int isemergency) {
  _global_State *g = _G(L);
  _lua_assert(g->gckind == _KGC_NORMAL);
  if (isemergency) g->gckind = _KGC_EMERGENCY;  /* set flag */
  if (_keepinvariant(g)) {  /* black objects? */
    _entersweep(L); /* sweep everything to turn them back to white */
  }
  /* finish any pending sweep phase to start a new cycle */
  _luaC_runtilstate(L, _bitmask(_GCSpause));
  _luaC_runtilstate(L, ~_bitmask(_GCSpause));  /* start new collection */
  _luaC_runtilstate(L, _bitmask(_GCScallfin));  /* run up to finalizers */
  /* estimate must be correct after a full GC cycle */
  _lua_assert(g->GCestimate == _gettotalbytes(g));
  _luaC_runtilstate(L, _bitmask(_GCSpause));  /* finish collection */
  g->gckind = _KGC_NORMAL;
  _setpause(g);
}

/* }====================================================== */


  //FIXME: luaC_callGCTM(L); even if paused isn't portable here (from 5.1.4 vm modifications by Spark)?
