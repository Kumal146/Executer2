/*
** $Id: lvm.h,v 2.35 2015/02/20 14:27:53 roberto Exp $
** Lua virtual machine
** See Copyright Notice in lua.h
*/

#ifndef _lvm_h
#define _lvm_h


#include "_ldo.h"
#include "_lobject.h"
#include "_ltm.h"


#if !defined(LUA_NOCVTN2S)
#define _cvt2str(o)	(_ttisnumber(o) || _ttisvector2(o) || _ttisvector3(o) || _ttisvector4(o) || _ttisquat(o))
#else
#define _cvt2str(o)	0	/* no conversion from numbers to strings */
#endif


#if !defined(LUA_NOCVTS2N)
#define _cvt2num(o)	_ttisstring(o)
#else
#define _cvt2num(o)	0	/* no conversion from strings to numbers */
#endif


/*
** You can define _LUA_FLOORN2I if you want to convert floats to integers
** by flooring them (instead of raising an _error if they are not
** integral values)
*/
#if !defined(_LUA_FLOORN2I)
#define _LUA_FLOORN2I		0
#endif


#define _tonumber(o,n) \
	(_ttisfloat(o) ? (*(n) = _fltvalue(o), 1) : _luaV_tonumber_(o,n))

#define _tointeger(o,i) \
    (_ttisinteger(o) ? (*(i) = _ivalue(o), 1) : _luaV_tointeger(o,i,_LUA_FLOORN2I))

#define _intop(op,v1,v2) _l_castU2S(_l_castS2U(v1) op _l_castS2U(v2))

#define _luaV_rawequalobj(t1,t2)		_luaV_equalobj(NULL,t1,t2)


_LUAI_FUNC int _luaV_equalobj (_lua_State *L, const _TValue *t1, const _TValue *t2);
_LUAI_FUNC int _luaV_lessthan (_lua_State *L, const _TValue *l, const _TValue *r);
_LUAI_FUNC int _luaV_lessequal (_lua_State *L, const _TValue *l, const _TValue *r);
_LUAI_FUNC int _luaV_tonumber_ (const _TValue *obj, _lua_Number *n);
_LUAI_FUNC int _luaV_tointeger (const _TValue *obj, _lua_Integer *p, int mode);
_LUAI_FUNC void _luaV_gettable (_lua_State *L, const _TValue *t, _TValue *key,
                                            _StkId val);
_LUAI_FUNC void _luaV_settable (_lua_State *L, const _TValue *t, _TValue *key,
                                            _StkId val);
_LUAI_FUNC void _luaV_finishOp (_lua_State *L);
_LUAI_FUNC void _luaV_execute (_lua_State *L);
_LUAI_FUNC void _luaV_concat (_lua_State *L, int total);
_LUAI_FUNC _lua_Integer _luaV_div (_lua_State *L, _lua_Integer x, _lua_Integer y);
_LUAI_FUNC _lua_Integer _luaV_mod (_lua_State *L, _lua_Integer x, _lua_Integer y);
_LUAI_FUNC _lua_Integer _luaV_shiftl (_lua_Integer x, _lua_Integer y);
_LUAI_FUNC void _luaV_objlen (_lua_State *L, _StkId ra, const _TValue *rb);

#endif
