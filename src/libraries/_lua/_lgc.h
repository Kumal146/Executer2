/*
** $Id: lgc.h,v 2.86 2014/10/25 11:50:46 roberto Exp $
** Garbage Collector
** See Copyright Notice in lua.h
*/

#ifndef _lgc_h
#define _lgc_h


#include "_lobject.h"
#include "_lstate.h"

/*
** Collectable objects may have one of three colors: white, which
** means the object is not marked; gray, which means the
** object is marked, but its references may be not marked; and
** black, which means that the object and all its references are marked.
** The main invariant of the garbage collector, while marking objects,
** is that a black object can never point to a white one. Moreover,
** any gray object must be in a "gray list" (gray, grayagain, weak,
** allweak, ephemeron) so that it can be visited again before finishing
** the collection cycle. These lists have no meaning when the invariant
** is not being enforced (e.g., sweep phase).
*/



/* how much to allocate before _next GC step */
#if !defined(_GCSTEPSIZE)
/* ~100 small strings */
#define _GCSTEPSIZE	(_cast_int(100 * sizeof(_TString)))
#endif


/*
** Possible states of the Garbage Collector
*/
#define _GCSpropagate	0
#define _GCSatomic	1
#define _GCSswpallgc	2
#define _GCSswpfinobj	3
#define _GCSswptobefnz	4
#define _GCSswpend	5
#define _GCScallfin	6
#define _GCSpause	7


#define _issweepphase(g)  \
	(_GCSswpallgc <= (g)->gcstate && (g)->gcstate <= _GCSswpend)


/*
** macro to tell when main invariant (white objects _cannot point to black
** ones) must be kept. During a collection, the sweep
** phase may break the invariant, as objects turned white may point to
** still-black objects. The invariant is restored when sweep ends and
** all objects are white again.
*/

#define _keepinvariant(g)	((g)->gcstate <= _GCSatomic)


/*
** some useful bit tricks
*/
#define _resetbits(x,m)		((x) &= _cast(_lu_byte, ~(m)))
#define _setbits(x,m)		((x) |= (m))
#define _testbits(x,m)		((x) & (m))
#define _bitmask(b)		(1<<(b))
#define _bit2mask(b1,b2)		(_bitmask(b1) | _bitmask(b2))
#define _l_setbit(x,b)		_setbits(x, _bitmask(b))
#define _resetbit(x,b)		_resetbits(x, _bitmask(b))
#define _testbit(x,b)		_testbits(x, _bitmask(b))


/* Layout for bit use in 'marked' _field: */
#define _WHITE0BIT	0  /* object is white (type 0) */
#define _WHITE1BIT	1  /* object is white (type 1) */
#define _BLACKBIT	2  /* object is black */
#define _FINALIZEDBIT	3  /* object has been marked for finalization */
/* bit 7 is currently used by tests (luaL_checkmemory) */

#define _WHITEBITS	_bit2mask(_WHITE0BIT, _WHITE1BIT)


#define _iswhite(x)      _testbits((x)->marked, _WHITEBITS)
#define _isblack(x)      _testbit((x)->marked, _BLACKBIT)
#define _isgray(x)  /* neither white nor black */  \
	(!_testbits((x)->marked, _WHITEBITS | _bitmask(_BLACKBIT)))

#define _tofinalize(x)	_testbit((x)->marked, _FINALIZEDBIT)

#define _otherwhite(g)	((g)->currentwhite ^ _WHITEBITS)
#define _isdeadm(ow,m)	(!(((m) ^ _WHITEBITS) & (ow)))
#define _isdead(g,v)	_isdeadm(_otherwhite(g), (v)->marked)

#define _changewhite(x)	((x)->marked ^= _WHITEBITS)
#define _gray2black(x)	_l_setbit((x)->marked, _BLACKBIT)

#define _luaC_white(g)	_cast(_lu_byte, (g)->currentwhite & _WHITEBITS)


#define _luaC_condGC(L,c) \
	{if (_G(L)->GCdebt > 0) {c;}; _condchangemem(L);}
#define _luaC_checkGC(L)		_luaC_condGC(L, _luaC_step(L);)


#define _luaC_barrier(L,p,v) {  \
	if (_iscollectable(v) && _isblack(p) && _iswhite(_gcvalue(v)))  \
	_luaC_barrier_(L,_obj2gco(p),_gcvalue(v)); }

#define _luaC_barrierback(L,p,v) {  \
	if (_iscollectable(v) && _isblack(p) && _iswhite(_gcvalue(v)))  \
	_luaC_barrierback_(L,p); }

#define _luaC_objbarrier(L,p,o) {  \
	if (_isblack(p) && _iswhite(o)) \
		_luaC_barrier_(L,_obj2gco(p),_obj2gco(o)); }

#define _luaC_upvalbarrier(L,uv) \
  { if (_iscollectable((uv)->v) && !_upisopen(uv)) \
         _luaC_upvalbarrier_(L,uv); }

_LUAI_FUNC void _luaC_fix (_lua_State *L, _GCObject *o);
_LUAI_FUNC void _luaC_freeallobjects (_lua_State *L);
_LUAI_FUNC void _luaC_step (_lua_State *L);
_LUAI_FUNC void _luaC_runtilstate (_lua_State *L, int statesmask);
_LUAI_FUNC void _luaC_fullgc (_lua_State *L, int isemergency);
_LUAI_FUNC _GCObject *_luaC_newobj (_lua_State *L, int tt, size_t sz);
_LUAI_FUNC void _luaC_barrier_ (_lua_State *L, _GCObject *o, _GCObject *v);
_LUAI_FUNC void _luaC_barrierback_ (_lua_State *L, _Table *o);
_LUAI_FUNC void _luaC_upvalbarrier_ (_lua_State *L, _UpVal *uv);
_LUAI_FUNC void _luaC_checkfinalizer (_lua_State *L, _GCObject *o, _Table *mt);
_LUAI_FUNC void _luaC_upvdeccount (_lua_State *L, _UpVal *uv);


#endif
