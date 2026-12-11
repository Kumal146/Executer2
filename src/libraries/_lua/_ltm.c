/*
** $Id: ltm.c,v 2.34 2015/03/30 15:42:27 roberto Exp $
** Tag methods
** See Copyright Notice in lua.h
*/

#define _ltm_c
#define _LUA_CORE

#include "_lprefix.h"


#include <string.h>

#include "_lua.h"

#include "_ldebug.h"
#include "_ldo.h" 
#include "_lobject.h"
#include "_lstate.h"
#include "_lstring.h"
#include "_ltable.h"
#include "_ltm.h"
#include "_lvm.h"


static const char _udatatypename[] = "userdata";

_LUAI_DDEF const char *const _luaT_typenames_[_LUA_TOTALTAGS] = {
  "no value",
  "nil", "boolean", _udatatypename, "number",
  "vector2", "vector3", "vector4", "quat",
  "string", "table", "function", _udatatypename, "thread",
  "proto" /* this last case is used for tests only */
};


void _luaT_init (_lua_State *L) {
  static const char *const luaT_eventname[] = {  /* ORDER TM */
    "__index", "__newindex",
    "__gc", "__mode", "__len", "__eq",
    "__add", "__sub", "__mul", "__mod", "__pow",
    "__div", "__idiv",
    "__band", "__bor", "__bxor", "__shl", "__shr",
    "__unm", "__bnot", "__lt", "__le",
    "__concat", "__call"
  };
  int i;
  for (i=0; i<_TM_N; i++) {
    _G(L)->tmname[i] = _luaS_new(L, luaT_eventname[i]);
    _luaC_fix(L, _obj2gco(_G(L)->tmname[i]));  /* never collect these names */
  }
}


/*
** function to be used with macro "_fasttm": optimized for absence of
** tag methods
*/
const _TValue *_luaT_gettm (_Table *events, _TMS event, _TString *ename) {
  const _TValue *tm = _luaH_getstr(events, ename);
  _lua_assert(event <= _TM_EQ);
  if (_ttisnil(tm)) {  /* no tag method? */
    events->flags |= _cast_byte(1u<<event);  /* cache this fact */
    return NULL;
  }
  else return tm;
}


const _TValue *_luaT_gettmbyobj (_lua_State *L, const _TValue *o, _TMS event) {
  _Table *mt;
  switch (_ttnov(o)) {
    case _LUA_TTABLE:
      mt = _hvalue(o)->metatable;
      break;
    case _LUA_TUSERDATA:
      mt = _uvalue(o)->metatable;
      break;
    default:
      mt = _G(L)->mt[_ttnov(o)];
  }
  return (mt ? _luaH_getstr(mt, _G(L)->tmname[event]) : _luaO_nilobject);
}


void _luaT_callTM (_lua_State *L, const _TValue *f, const _TValue *p1,
                  const _TValue *p2, _TValue *p3, int hasres) {
  ptrdiff_t result = _savestack(L, p3);
  _setobj2s(L, L->top++, f);  /* push function (assume _EXTRA_STACK) */
  _setobj2s(L, L->top++, p1);  /* 1st argument */
  _setobj2s(L, L->top++, p2);  /* 2nd argument */
  if (!hasres)  /* no result? 'p3' is third argument */
    _setobj2s(L, L->top++, p3);  /* 3rd argument */
  /* metamethod may yield only when called from Lua code */
  _luaD_call(L, L->top - (4 - hasres), hasres, _isLua(L->ci));
  if (hasres) {  /* if has result, move it to its place */
    p3 = _restorestack(L, result);
    _setobjs2s(L, p3, --L->top);
  }
}


int _luaT_callbinTM (_lua_State *L, const _TValue *p1, const _TValue *p2,
                    _StkId res, _TMS event) {
  const _TValue *tm = _luaT_gettmbyobj(L, p1, event);  /* try first operand */
  if (_ttisnil(tm))
    tm = _luaT_gettmbyobj(L, p2, event);  /* try second operand */
  if (_ttisnil(tm)) return 0;
  _luaT_callTM(L, tm, p1, p2, res, 1);
  return 1;
}


static float _addf(float x, float y) { return x + y; }
static float _subf(float x, float y) { return x - y; }
static float _mulf(float x, float y) { return x * y; }
static float _divf(float x, float y) { return x / y; }

#define _PW2(f)      r.x = f(nb.x, nc.x); r.y = f(nb.y, nc.y);
#define _SCALAR2(f)  r.x = f(nb.x, nc); r.y = f(nb.y, nc);
#define _SCALAR2B(f) r.x = f(nc, nb.x); r.y = f(nc, nb.y);
#define _PW3(f)      r.x = f(nb.x, nc.x); r.y = f(nb.y, nc.y); r.z = f(nb.z, nc.z);
#define _SCALAR3(f)  r.x = f(nb.x, nc); r.y = f(nb.y, nc); r.z = f(nb.z, nc);
#define _SCALAR3B(f) r.x = f(nc, nb.x); r.y = f(nc, nb.y); r.z = f(nc, nb.z);
#define _PW4(f)      r.x = f(nb.x, nc.x); r.y = f(nb.y, nc.y); r.z = f(nb.z, nc.z);  r.w = f(nb.w, nc.w);
#define _SCALAR4(f)  r.x = f(nb.x, nc); r.y = f(nb.y, nc); r.z = f(nb.z, nc);  r.w = f(nb.w, nc);
#define _SCALAR4B(f) r.x = f(nc, nb.x); r.y = f(nc, nb.y); r.z = f(nc, nb.z);  r.w = f(nc, nb.w);


void _luaT_trybinTM (_lua_State *L, const _TValue *p1, const _TValue *p2,
                    _StkId res, _TMS event) {
	_TMS op = event;
	const _StkId rb = p1;
	const _StkId rc = p2;
	_StkId ra = res;

  if (_ttisvector2(rb) && _ttisvector2(rc)) {
    _lua_Float4 nb = _v2value(rb), nc = _v2value(rc);
    _lua_Float4 r;
    switch (op) {
      case _TM_ADD: _PW2(_addf); break;
      case _TM_SUB: _PW2(_subf); break;
      case _TM_MUL: _PW2(_mulf); break;
      case _TM_DIV:
        if (nc.x==0.0 || nc.y==0.0) {
          _luaG_runerror(L, "division by zero");
        }
        _PW2(_divf);
        break;
      case _TM_MOD: _PW2(fmodf); break;
      case _TM_POW: _PW2(powf); break;
      case _TM_UNM: r.x = -nb.x; r.y = -nb.y; break;
      default: _lua_assert(0); break;
    }
    _setv2value(ra, r);

	return;
  }
  else if (_ttisvector3(rb) && _ttisvector3(rc)) {
    _lua_Float4 nb = _v3value(rb), nc = _v3value(rc);
    _lua_Float4 r;
    switch (op) {
      case _TM_ADD: _PW3(_addf); break;
      case _TM_SUB: _PW3(_subf); break;
      case _TM_MUL: _PW3(_mulf); break;
      case _TM_DIV:
        if (nc.x==0.0 || nc.y==0.0 || nc.z==0.0) {
          _luaG_runerror(L, "division by zero");
        }
        _PW3(_divf);
        break;
      case _TM_MOD: _PW3(fmodf); break;
      case _TM_POW: _PW3(powf); break;
      case _TM_UNM: r.x = -nb.x; r.y = -nb.y; r.z = -nb.z; break;
      default: _lua_assert(0); break;
    }
    _setv3value(ra, r);

	return;
  }
  else if (_ttisvector4(rb) && _ttisvector4(rc)) {
    _lua_Float4 nb = _v4value(rb), nc = _v4value(rc);
    _lua_Float4 r;
    switch (op) {
      case _TM_ADD: _PW4(_addf); break;
      case _TM_SUB: _PW4(_subf); break;
      case _TM_MUL: _PW4(_mulf); break;
      case _TM_DIV:
        if (nc.x==0.0 || nc.y==0.0 || nc.z==0.0 || nc.w==0.0) {
          _luaG_runerror(L, "division by zero");
        }
        _PW4(_divf);
        break;
      case _TM_MOD: _PW4(fmodf); break;
      case _TM_POW: _PW4(powf); break;
      case _TM_UNM: r.x = -nb.x; r.y = -nb.y; r.z = -nb.z; r.w = -nb.w; break;
      default: _lua_assert(0); break;
    }
    _setv4value(ra, r);

	return;
  }
  else if (_ttisvector2(rb) && _ttisnumber(rc)) {
    _lua_Float4 nb = _v2value(rb);
    float nc = (float)_nvalue(rc);
    _lua_Float4 r;
    switch (op) {
      case _TM_MUL: _SCALAR2(_mulf); break;
      case _TM_ADD: _SCALAR2(_addf); break;
      case _TM_SUB: _SCALAR2(_subf); break;
      case _TM_DIV:
        if (nc==0.0) {
          _luaG_runerror(L, "division by zero");
        }
        _SCALAR2(_divf);
        break;
      case _TM_MOD: _SCALAR2(fmodf); break;
      case _TM_POW: _SCALAR2(powf); break;
      default: _luaG_runerror(L, "Cannot use that op with vector2 and number");
    }
    _setv2value(ra, r);

	return;
  }
  else if (_ttisvector3(rb) && _ttisnumber(rc)) {
    _lua_Float4 nb = _v3value(rb);
    float nc = (float)_nvalue(rc);
    _lua_Float4 r;
    switch (op) {
      case _TM_MUL: _SCALAR3(_mulf); break;
      case _TM_ADD: _SCALAR3(_addf); break;
      case _TM_SUB: _SCALAR3(_subf); break;
      case _TM_DIV:
        if (nc==0.0) {
          _luaG_runerror(L, "division by zero");
        }
        _SCALAR3(_divf);
        break;
      case _TM_MOD: _SCALAR3(fmodf); break;
      case _TM_POW: _SCALAR3(powf); break;
      default: _luaG_runerror(L, "Cannot use that op with vector3 and number");
    }
    _setv3value(ra, r);

	return;
  }
  else if (_ttisvector4(rb) && _ttisnumber(rc)) {
    _lua_Float4 nb = _v4value(rb);
    float nc = (float)_nvalue(rc);
    _lua_Float4 r;
    switch (op) {
      case _TM_MUL: _SCALAR4(_mulf); break;
      case _TM_ADD: _SCALAR4(_addf); break;
      case _TM_SUB: _SCALAR4(_subf); break;
      case _TM_DIV:
        if (nc==0.0) {
          _luaG_runerror(L, "division by zero");
        }
        _SCALAR4(_divf);
        break;
      case _TM_MOD: _SCALAR4(fmodf); break;
      case _TM_POW: _SCALAR4(powf); break;
      default: _luaG_runerror(L, "Cannot use that op with vector4 and number");
    }
    _setv4value(ra, r);

	return;
  }
  else if (_ttisnumber(rb) && _ttisvector2(rc)) {
    _lua_Float4 nb = _v2value(rc);
    float nc = (float)_nvalue(rb);
    _lua_Float4 r;
    switch (op) {
      case _TM_MUL: _SCALAR2B(_mulf); break;
      case _TM_ADD: _SCALAR2B(_addf); break;
      case _TM_SUB: _SCALAR2B(_subf); break;
      case _TM_DIV:
        if (nb.x==0.0 || nb.y==0.0) {
          _luaG_runerror(L, "division by zero");
        }
        _SCALAR2B(_divf);
        break;
      case _TM_POW: _SCALAR2B(powf); break;
      default: _luaG_runerror(L, "Cannot use that op with number and vector2");
    }
    _setv2value(ra, r);

	return;
  }
  else if (_ttisnumber(rb) && _ttisvector3(rc)) {
    _lua_Float4 nb = _v3value(rc);
    float nc = (float)_nvalue(rb);
    _lua_Float4 r;
    switch (op) {
      case _TM_MUL: _SCALAR3B(_mulf); break;
      case _TM_ADD: _SCALAR3B(_addf); break;
      case _TM_SUB: _SCALAR3B(_subf); break;
      case _TM_DIV:
        if (nb.x==0.0 || nb.y==0.0 || nb.z==0.0) {
          _luaG_runerror(L, "division by zero");
        }
        _SCALAR3B(_divf);
        break;
      case _TM_POW: _SCALAR3B(powf); break;
      default: _luaG_runerror(L, "Cannot use that op with number and vector3");
    }
    _setv3value(ra, r);

	return;
  }
  else if (_ttisnumber(rb) && _ttisvector4(rc)) {
    _lua_Float4 nb = _v4value(rc);
    float nc = (float)_nvalue(rb);
    _lua_Float4 r;
    switch (op) {
      case _TM_MUL: _SCALAR4B(_mulf); break;
      case _TM_ADD: _SCALAR4B(_addf); break;
      case _TM_SUB: _SCALAR4B(_subf); break;
      case _TM_DIV:
        if (nb.x==0.0 || nb.y==0.0 || nb.z==0.0 || nb.w==0.0) {
          _luaG_runerror(L, "division by zero");
        }
        _SCALAR4B(_divf);
        break;
      case _TM_POW: _SCALAR4B(powf); break;
      default: _luaG_runerror(L, "Cannot use that op with number and vector4");
    }
    _setv4value(ra, r);

	return;
  }
  else if (_ttisquat(rb) && _ttisquat(rc)) {
    _lua_Float4 nb = _qvalue(rb), nc = _qvalue(rc);
    _lua_Float4 r;
    switch (op) {
      case _TM_MUL:
      r.w = nb.w*nc.w - nb.x*nc.x - nb.y*nc.y - nb.z*nc.z;
      r.x = nb.w*nc.x + nb.x*nc.w + nb.y*nc.z - nb.z*nc.y;
      r.y = nb.w*nc.y + nb.y*nc.w + nb.z*nc.x - nb.x*nc.z;
      r.z = nb.w*nc.z + nb.z*nc.w + nb.x*nc.y - nb.y*nc.x;
      break;
      default: _luaG_runerror(L, "Cannot use that op with quat and quat");
    }
    _setqvalue(ra, r);

	return;
  }
  else if (_ttisquat(rb) && _ttisvector3(rc)) {
    _lua_Float4 nb = _qvalue(rb), nc = _v3value(rc);
    _lua_Float4 r;
    switch (op) {
      case _TM_MUL: {
        float a=nb.w, b=nb.x, c=nb.y, d=nb.z;
        float mat[3][3] = { /* row major */
            { a*a+b*b-c*c-d*d, 2*b*c-2*a*d    , 2*b*d+2*a*c         },
            { 2*b*c+2*a*d    , a*a-b*b+c*c-d*d, 2*c*d-2*a*b         },
            { 2*b*d-2*a*c    , 2*c*d+2*a*b    , a*a-b*b-c*c+d*d },
        };
        r.x = mat[0][0]*nc.x + mat[0][1]*nc.y + mat[0][2]*nc.z;
        r.y = mat[1][0]*nc.x + mat[1][1]*nc.y + mat[1][2]*nc.z;
        r.z = mat[2][0]*nc.x + mat[2][1]*nc.y + mat[2][2]*nc.z;
      }
      break;
      default: _luaG_runerror(L, "Cannot use that op with quat and vector3");
    }
    _setv3value(ra, r);

	return;
  }

  if (!_luaT_callbinTM(L, p1, p2, res, event)) {
    switch (event) {
      case _TM_CONCAT:
        _luaG_concaterror(L, p1, p2);
      /* call never returns, but to avoid warnings: *//* FALLTHROUGH */
      case _TM_BAND: case _TM_BOR: case _TM_BXOR:
      case _TM_SHL: case _TM_SHR: case _TM_BNOT: {
        _lua_Number dummy;
        if (_tonumber(p1, &dummy) && _tonumber(p2, &dummy))
          _luaG_tointerror(L, p1, p2);
        else
          _luaG_opinterror(L, p1, p2, "perform bitwise operation on");
      }
      /* calls never return, but to avoid warnings: *//* FALLTHROUGH */
      default:
        _luaG_opinterror(L, p1, p2, "perform arithmetic on");
    }
  }
}


int _luaT_callorderTM (_lua_State *L, const _TValue *p1, const _TValue *p2,
                      _TMS event) {
  if (!_luaT_callbinTM(L, p1, p2, L->top, event))
    return -1;  /* no metamethod */
  else
    return !_l_isfalse(L->top);
}

