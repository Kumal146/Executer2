/*
** $Id: lmathlib.c,v 1.115 2015/03/12 14:04:04 roberto Exp $
** Standard mathematical library
** See Copyright Notice in lua.h
*/

#define _lmathlib_c
#define _LUA_LIB

#include "_lprefix.h"


#include <stdlib.h>
#include <math.h>

#include "_lua.h"

#include "_lauxlib.h"
#include "_lualib.h"


#undef _PI
#define _PI	(_l_mathop(3.141592653589793238462643383279502884))


#if !defined(_l_rand)		/* { */
#if defined(_LUA_USE_POSIX)
#define _l_rand()	random()
#define _l_srand(x)	srandom(x)
#define _L_RANDMAX	2147483647	/* (2^31 - 1), following POSIX */
#else
#define _l_rand()	rand()
#define _l_srand(x)	srand(x)
#define _L_RANDMAX	RAND_MAX
#endif
#endif				/* } */


static int _math_abs (_lua_State *L) {
  _lua_Number v;
  float x, y, z, w;
  switch (_lua_type(L,1)) {
    case _LUA_TNUMBER:
      if (_lua_isinteger(L, 1)) {
        _lua_Integer n = _lua_tointeger(L, 1);
        if (n < 0) n = (_lua_Integer)(0u - n);
        _lua_pushinteger(L, n);
      } else {
        v = _lua_tonumber(L,1);
        _lua_pushnumber(L, _l_mathop(fabs)(v));
      }
      break;
    case _LUA_TVECTOR2:
      _lua_checkvector2(L, 1, &x, &y);
      _lua_pushvector2(L, fabsf(x), fabsf(y));
      break;
    case _LUA_TVECTOR3:
      _lua_checkvector3(L, 1, &x, &y, &z);
      _lua_pushvector3(L, fabsf(x), fabsf(y), fabsf(z));
      break;
    case _LUA_TVECTOR4:
      _lua_checkvector4(L, 1, &x, &y, &z, &w);
      _lua_pushvector4(L, fabsf(x), fabsf(y), fabsf(z), fabsf(w));
      break;
    default:
      return _luaL_error(L, "abs takes a number, integer, vector2, vector3, or vector4");
  }
  return 1;
}

static int _math_sin (_lua_State *L) {
  float x, y, z, w;
  switch (_lua_type(L,1)) {
    case _LUA_TNUMBER:
      _lua_pushnumber(L, _l_mathop(sin)(_luaL_checknumber(L, 1)));
      break;
    case _LUA_TVECTOR2:
      _lua_checkvector2(L, 1, &x, &y);
      _lua_pushvector2(L, sinf(x), sinf(y));
      break;
    case _LUA_TVECTOR3:
      _lua_checkvector3(L, 1, &x, &y, &z);
      _lua_pushvector3(L, sinf(x), sinf(y), sinf(z));
      break;
    case _LUA_TVECTOR4:
      _lua_checkvector4(L, 1, &x, &y, &z, &w);
      _lua_pushvector4(L, sinf(x), sinf(y), sinf(z), sinf(w));
      break;
    default:
      return _luaL_error(L, "sin takes a number, integer, vector2, vector3, or vector4");
  }
  return 1;
}

static int _math_cos (_lua_State *L) {
  float x, y, z, w;
  switch (_lua_type(L,1)) {
    case _LUA_TNUMBER:
      _lua_pushnumber(L, _l_mathop(cos)(_luaL_checknumber(L, 1)));
      break;
    case _LUA_TVECTOR2:
      _lua_checkvector2(L, 1, &x, &y);
      _lua_pushvector2(L, cosf(x), cosf(y));
      break;
    case _LUA_TVECTOR3:
      _lua_checkvector3(L, 1, &x, &y, &z);
      _lua_pushvector3(L, cosf(x), cosf(y), cosf(z));
      break;
    case _LUA_TVECTOR4:
      _lua_checkvector4(L, 1, &x, &y, &z, &w);
      _lua_pushvector4(L, cosf(x), cosf(y), cosf(z), cosf(w));
      break;
    default:
      return _luaL_error(L, "cos takes a number, integer, vector2, vector3, or vector4");
  }
  return 1;
}

static int _math_tan (_lua_State *L) {
  float x, y, z, w;
  switch (_lua_type(L,1)) {
    case _LUA_TNUMBER:
      _lua_pushnumber(L, _l_mathop(tan)(_luaL_checknumber(L, 1)));
      break;
    case _LUA_TVECTOR2:
      _lua_checkvector2(L, 1, &x, &y);
      _lua_pushvector2(L, tanf(x), tanf(y));
      break;
    case _LUA_TVECTOR3:
      _lua_checkvector3(L, 1, &x, &y, &z);
      _lua_pushvector3(L, tanf(x), tanf(y), tanf(z));
      break;
    case _LUA_TVECTOR4:
      _lua_checkvector4(L, 1, &x, &y, &z, &w);
      _lua_pushvector4(L, tanf(x), tanf(y), tanf(z), tanf(w));
      break;
    default:
      return _luaL_error(L, "tan takes a number, integer, vector2, vector3, or vector4");
  }
  return 1;
}

static int _math_asin (_lua_State *L) {
  float x, y, z, w;
  switch (_lua_type(L,1)) {
    case _LUA_TNUMBER:
      _lua_pushnumber(L, _l_mathop(asin)(_luaL_checknumber(L, 1)));
      break;
    case _LUA_TVECTOR2:
      _lua_checkvector2(L, 1, &x, &y);
      _lua_pushvector2(L, asinf(x), asinf(y));
      break;
    case _LUA_TVECTOR3:
      _lua_checkvector3(L, 1, &x, &y, &z);
      _lua_pushvector3(L, asinf(x), asinf(y), asinf(z));
      break;
    case _LUA_TVECTOR4:
      _lua_checkvector4(L, 1, &x, &y, &z, &w);
      _lua_pushvector4(L, asinf(x), asinf(y), asinf(z), asinf(w));
      break;
    default:
      return _luaL_error(L, "asin takes a number, integer, vector2, vector3, or vector4");
  }
  return 1;
}

static int _math_acos (_lua_State *L) {
  float x, y, z, w;
  switch (_lua_type(L,1)) {
    case _LUA_TNUMBER:
      _lua_pushnumber(L, _l_mathop(acos)(_luaL_checknumber(L, 1)));
      break;
    case _LUA_TVECTOR2:
      _lua_checkvector2(L, 1, &x, &y);
      _lua_pushvector2(L, acosf(x), acosf(y));
      break;
    case _LUA_TVECTOR3:
      _lua_checkvector3(L, 1, &x, &y, &z);
      _lua_pushvector3(L, acosf(x), acosf(y), acosf(z));
      break;
    case _LUA_TVECTOR4:
      _lua_checkvector4(L, 1, &x, &y, &z, &w);
      _lua_pushvector4(L, acosf(x), acosf(y), acosf(z), acosf(w));
      break;
    default:
      return _luaL_error(L, "acos takes a number, integer, vector2, vector3, or vector4");
  }
  return 1;
}

static int _math_atan (_lua_State *L) {
  float x, y, z, w;
  float x2, y2, z2, w2;
  switch (_lua_type(L, 1)) {
    case _LUA_TNUMBER: {
	    _lua_Number y = _luaL_checknumber(L, 1);
	    _lua_Number x = _luaL_optnumber(L, 2, 1);
	    _lua_pushnumber(L, _l_mathop(atan2)(y, x));
	    break;
    }
    case _LUA_TVECTOR2:
      _lua_checkvector2(L, 1, &x, &y);
      if (_lua_type(L, 2) == _LUA_TNONE)
        x2 = y2 = 1.f;
      else if (_lua_type(L, 2) == _LUA_TVECTOR2)
	      _lua_checkvector2(L, 2, &x2, &y2);
      else /* Assume it's a _LUA_TNUMBER, throw an _error otherwise. */
	      x2 = y2 = (float)_luaL_checknumber(L, 2);
      _lua_pushvector2(L, atan2f(x, x2), atan2f(y, y2));
      break;
    case _LUA_TVECTOR3:
      _lua_checkvector3(L, 1, &x, &y, &z);
      if (_lua_type(L, 2) == _LUA_TNONE)
        x2 = y2 = z2 = 1.f;
      else if (_lua_type(L, 2) == _LUA_TVECTOR3)
        _lua_checkvector3(L, 2, &x2, &y2, &z2);
      else
        x2 = y2 = z2 = (float)_luaL_checknumber(L, 2);
      _lua_pushvector3(L, atan2f(x, x2), atan2f(y, y2), atan2f(z, z2));
      break;
    case _LUA_TVECTOR4:
      _lua_checkvector4(L, 1, &x, &y, &z, &w);
      if (_lua_type(L, 2) == _LUA_TNONE)
        x2 = y2 = z2 = w2 = 1.f;
      else if (_lua_type(L, 2) == _LUA_TVECTOR4)
        _lua_checkvector4(L, 2, &x2, &y2, &z2, &w2);
      else
        x2 = y2 = z2 = w2 = (float)_luaL_checknumber(L, 2);
      _lua_pushvector4(L, atan2f(x, x2), atan2f(y, y2), atan2f(z, z2), atan2f(w, w2));
      break;
    default:
      return _luaL_error(L, "atan takes a number, integer, vector2, vector3, or vector4");
  }
  return 1;
}


static int _math_toint (_lua_State *L) {
  int valid;
  _lua_Integer n = _lua_tointegerx(L, 1, &valid);
  if (valid)
    _lua_pushinteger(L, n);
  else {
    _luaL_checkany(L, 1);
    _lua_pushnil(L);  /* value is not convertible to integer */
  }
  return 1;
}


static void _pushnumint (_lua_State *L, _lua_Number d) {
  _lua_Integer n;
  if (_lua_numbertointeger(d, &n))  /* does 'd' fit in an integer? */
    _lua_pushinteger(L, n);  /* result is integer */
  else
    _lua_pushnumber(L, d);  /* result is float */
}


static int _math_floor (_lua_State *L) {
  float x, y, z, w;
  switch (_lua_type(L,1)) {
    case _LUA_TNUMBER:
      if (_lua_isinteger(L, 1)) {
          _lua_settop(L, 1); /* integer is its own floor */
      } else {
          _pushnumint(L, floor(_lua_tonumber(L,1)));
      }
      break;
    case _LUA_TVECTOR2:
      _lua_checkvector2(L, 1, &x, &y);
      _lua_pushvector2(L, floorf(x), floorf(y));
      break;
    case _LUA_TVECTOR3:
      _lua_checkvector3(L, 1, &x, &y, &z);
      _lua_pushvector3(L, floorf(x), floorf(y), floorf(z));
      break;
    case _LUA_TVECTOR4:
      _lua_checkvector4(L, 1, &x, &y, &z, &w);
      _lua_pushvector4(L, floorf(x), floorf(y), floorf(z), floorf(w));
      break;
    default:
      return _luaL_error(L, "floor takes a number, integer, vector2, vector3, or vector4");
  }
  return 1;
}


static int _math_ceil (_lua_State *L) {
  float x, y, z, w;
  switch (_lua_type(L,1)) {
    case _LUA_TNUMBER:
      if (_lua_isinteger(L, 1)) {
        _lua_settop(L, 1); /* integer is its own ceil */
      } else {
        _pushnumint(L, ceil(_lua_tonumber(L,1)));
      }
      break;
    case _LUA_TVECTOR2:
      _lua_checkvector2(L, 1, &x, &y);
      _lua_pushvector2(L, ceilf(x), ceilf(y));
      break;
    case _LUA_TVECTOR3:
      _lua_checkvector3(L, 1, &x, &y, &z);
      _lua_pushvector3(L, ceilf(x), ceilf(y), ceilf(z));
      break;
    case _LUA_TVECTOR4:
      _lua_checkvector4(L, 1, &x, &y, &z, &w);
      _lua_pushvector4(L, ceilf(x), ceilf(y), ceilf(z), ceilf(w));
      break;
    default:
      return _luaL_error(L, "ceil takes a number, integer, vector2, vector3, or vector4");
  }
  return 1;
}


static int _math_fmod (_lua_State *L) {
  float x, y, z, w;
  float x2, y2, z2, w2;
  switch (_lua_type(L, 1)) {
    case _LUA_TNUMBER:
      if (_lua_isinteger(L, 1) && _lua_isinteger(L, 2)) {
        _lua_Integer d = _lua_tointeger(L, 2);
        if ((_lua_Unsigned)d + 1u <= 1u) {  /* special cases: -1 or 0 */
          _luaL_argcheck(L, d != 0, 2, "zero");
          _lua_pushinteger(L, 0);  /* avoid overflow with 0x80000... / -1 */
        }
        else
          _lua_pushinteger(L, _lua_tointeger(L, 1) % d);
      }
      else {
        _lua_pushnumber(L, _l_mathop(fmod)(_luaL_checknumber(L, 1), _luaL_checknumber(L, 2)));
      }
      break;
    case _LUA_TVECTOR2:
      _lua_checkvector2(L, 1, &x, &y);
      if (_lua_type(L, 2) == _LUA_TNUMBER) {
        x2 = (float) _luaL_checknumber(L, 2);
        _lua_pushvector2(L, fmodf(x, x2), fmodf(y, x2));
      } else if (_lua_type(L, 2) == _LUA_TVECTOR2) {
        _lua_checkvector2(L, 2, &x2, &y2);
        _lua_pushvector2(L, fmodf(x, x2), fmodf(y, y2));
      } else {
        return _luaL_error(L, "fmod second argument must be a number or vector2");
      }
      break;
    case _LUA_TVECTOR3:
      _lua_checkvector3(L, 1, &x, &y, &z);
      if (_lua_type(L, 2) == _LUA_TNUMBER) {
        x2 = (float) _luaL_checknumber(L, 2);
        _lua_pushvector3(L, fmodf(x, x2), fmodf(y, x2), fmodf(z, x2));
      } else if (_lua_type(L, 2) == _LUA_TVECTOR3) {
        _lua_checkvector3(L, 2, &x2, &y2, &z2);
        _lua_pushvector3(L, fmodf(x, x2), fmodf(y, y2), fmodf(z, z2));
      } else {
        return _luaL_error(L, "fmod second argument must be a number or vector3");
      }
      break;
    case _LUA_TVECTOR4:
      _lua_checkvector4(L, 1, &x, &y, &z, &w);
      if (_lua_type(L, 2) == _LUA_TNUMBER) {
        x2 = (float) _luaL_checknumber(L, 2);
        _lua_pushvector4(L, fmodf(x, x2), fmodf(y, x2), fmodf(z, x2), fmodf(w, x2));
      } else if (_lua_type(L, 2) == _LUA_TVECTOR4) {
        _lua_checkvector4(L, 2, &x2, &y2, &z2, &w2);
        _lua_pushvector4(L, fmodf(x, x2), fmodf(y, y2), fmodf(z, z2), fmodf(w, w2));
      } else {
        return _luaL_error(L, "fmod second argument must be a number or vector4");
      }
      break;
    default:
      return _luaL_error(L, "fmod takes a number, integer, vector2, vector3, or vector4");
  }
  return 1;
}


/*
** _next function does not use 'modf', avoiding problems with 'double*'
** (which is not compatible with 'float*') when _lua_Number is not
** 'double'.
*/
static int _math_modf (_lua_State *L) {
  if (_lua_isinteger(L ,1)) {
    _lua_settop(L, 1);  /* number is its own integer part */
    _lua_pushnumber(L, 0);  /* no fractional part */
  }
  else {
    _lua_Number n = _luaL_checknumber(L, 1);
    /* integer part (rounds toward zero) */
    _lua_Number ip = (n < 0) ? _l_mathop(ceil)(n) : _l_mathop(floor)(n);
    _pushnumint(L, ip);
    /* fractional part (test needed for inf/-inf) */
    _lua_pushnumber(L, (n == ip) ? _l_mathop(0.0) : (n - ip));
  }
  return 2;
}


static int _math_sqrt (_lua_State *L) {
  float x, y, z, w;
  switch (_lua_type(L, 1)) {
    case _LUA_TNUMBER:
      _lua_pushnumber(L, _l_mathop(sqrt)(_luaL_checknumber(L, 1)));
      break;
    case _LUA_TVECTOR2:
      _lua_checkvector2(L, 1, &x, &y);
      _lua_pushvector2(L, sqrtf(x), sqrtf(y));
      break;
    case _LUA_TVECTOR3:
      _lua_checkvector3(L, 1, &x, &y, &z);
      _lua_pushvector3(L, sqrtf(x), sqrtf(y), sqrtf(z));
      break;
    case _LUA_TVECTOR4:
      _lua_checkvector4(L, 1, &x, &y, &z, &w);
      _lua_pushvector4(L, sqrtf(x), sqrtf(y), sqrtf(z), sqrtf(w));
      break;
    default:
      return _luaL_error(L, "sqrt takes a number, integer, vector2, vector3, or vector4");
  }
  return 1;
}


static int _math_ult (_lua_State *L) {
  _lua_Integer a = _luaL_checkinteger(L, 1);
  _lua_Integer b = _luaL_checkinteger(L, 2);
  _lua_pushboolean(L, (_lua_Unsigned)a < (_lua_Unsigned)b);
  return 1;
}

_lua_Number _log_helper(_lua_State* L, _lua_Number x) {
  _lua_Number res;
  if (_lua_isnoneornil(L, 2))
    res = _l_mathop(log)(x);
  else {
    _lua_Number base = _luaL_checknumber(L, 2);
#if !defined(_LUA_USE_C89)
    if (base == 2.0) res = _l_mathop(log2)(x); else
#endif
    if (base == 10.0) res = _l_mathop(log10)(x);
    else res = _l_mathop(log)(x)/_l_mathop(log)(base);
  }
  return res;
}

static int _math_log (_lua_State *L) {
  float x, y, z, w;
  switch (_lua_type(L,1)) {
    case _LUA_TNUMBER:
      _lua_pushnumber(L, _log_helper(L, _luaL_checknumber(L, 1)));
      break;
    case _LUA_TVECTOR2:
      _lua_checkvector2(L, 1, &x, &y);
      _lua_pushvector2(L, (float) _log_helper(L, x), (float) _log_helper(L, y));
      break;
    case _LUA_TVECTOR3:
      _lua_checkvector3(L, 1, &x, &y, &z);
      _lua_pushvector3(L, (float) _log_helper(L, x), (float) _log_helper(L, y), (float) _log_helper(L, z));
      break;
    case _LUA_TVECTOR4:
      _lua_checkvector4(L, 1, &x, &y, &z, &w);
      _lua_pushvector4(L, (float) _log_helper(L, x), (float) _log_helper(L, y), (float) _log_helper(L, z), (float) _log_helper(L, w));
      break;
    default:
      return _luaL_error(L, "exp takes a number, integer, vector2, vector3, or vector4");
  }
  return 1;
}

static int _math_exp (_lua_State *L) {
  float x, y, z, w;
  switch (_lua_type(L,1)) {
    case _LUA_TNUMBER:
      _lua_pushnumber(L, _l_mathop(exp)(_luaL_checknumber(L, 1)));
      break;
    case _LUA_TVECTOR2:
      _lua_checkvector2(L, 1, &x, &y);
      _lua_pushvector2(L, expf(x), expf(y));
      break;
    case _LUA_TVECTOR3:
      _lua_checkvector3(L, 1, &x, &y, &z);
      _lua_pushvector3(L, expf(x), expf(y), expf(z));
      break;
    case _LUA_TVECTOR4:
      _lua_checkvector4(L, 1, &x, &y, &z, &w);
      _lua_pushvector4(L, expf(x), expf(y), expf(z), expf(w));
      break;
    default:
      return _luaL_error(L, "exp takes a number, integer, vector2, vector3, or vector4");
  }
  return 1;
}

float _deg_helper(float x) { return x * (float)(_l_mathop(180.0) / _PI); }
float _rad_helper(float x) { return x * (float)(_PI / _l_mathop(180.0)); }

static int _math_deg (_lua_State *L) {
  float x, y, z, w;
  switch (_lua_type(L,1)) {
    case _LUA_TNUMBER:
      _lua_pushnumber(L, _luaL_checknumber(L, 1) * (_l_mathop(180.0) / _PI));
      break;
    case _LUA_TVECTOR2:
      _lua_checkvector2(L, 1, &x, &y);
      _lua_pushvector2(L, _deg_helper(x), _deg_helper(y));
      break;
    case _LUA_TVECTOR3:
      _lua_checkvector3(L, 1, &x, &y, &z);
      _lua_pushvector3(L, _deg_helper(x), _deg_helper(y), _deg_helper(z));
      break;
    case _LUA_TVECTOR4:
      _lua_checkvector4(L, 1, &x, &y, &z, &w);
      _lua_pushvector4(L, _deg_helper(x), _deg_helper(y), _deg_helper(z), _deg_helper(w));
      break;
    default:
      return _luaL_error(L, "deg takes a number, integer, vector2, vector3, or vector4");
}
  return 1;
}

static int _math_rad (_lua_State *L) {
  float x, y, z, w;
  switch (_lua_type(L,1)) {
    case _LUA_TNUMBER:
      _lua_pushnumber(L, _luaL_checknumber(L, 1) * (_PI / _l_mathop(180.0)));
      break;
    case _LUA_TVECTOR2:
      _lua_checkvector2(L, 1, &x, &y);
      _lua_pushvector2(L, _rad_helper(x), _rad_helper(y));
      break;
    case _LUA_TVECTOR3:
      _lua_checkvector3(L, 1, &x, &y, &z);
      _lua_pushvector3(L, _rad_helper(x), _rad_helper(y), _rad_helper(z));
      break;
    case _LUA_TVECTOR4:
      _lua_checkvector4(L, 1, &x, &y, &z, &w);
      _lua_pushvector4(L, _rad_helper(x), _rad_helper(y), _rad_helper(z), _rad_helper(w));
      break;
    default:
      return _luaL_error(L, "rad takes a number, integer, vector2, vector3, or vector4");
  }
  return 1;
}


static int _math_min (_lua_State *L) {
  int n = _lua_gettop(L);  /* number of arguments */
  int imin = 1;  /* index of current minimum value */
  int i;
  _luaL_argcheck(L, n >= 1, 1, "value expected");

  float x, y, z, w, mx, my, mz, mw;
  switch (_lua_type(L,1)) {
    case _LUA_TNUMBER:
      for (i = 2; i <= n; i++) {
        if (_lua_compare(L, i, imin, _LUA_OPLT))
          imin = i;
      }
      _lua_pushvalue(L, imin);
      break;
    case _LUA_TVECTOR2:
      _lua_checkvector2(L, 1, &mx, &my);
      for (i = 2; i <= n; i++) {
        _lua_checkvector2(L, i, &x, &y);
        mx = fminf(x, mx), my = fminf(y, my);
      }
      _lua_pushvector2(L, mx, my);
      break;
    case _LUA_TVECTOR3:
      _lua_checkvector3(L, 1, &mx, &my, &mz);
      for (i = 2; i <= n; i++) {
        _lua_checkvector3(L, i, &x, &y, &z);
        mx = fminf(x, mx), my = fminf(y, my), mz = fminf(z, mz);
      }
      _lua_pushvector3(L, mx, my, mz);
      break;
    case _LUA_TVECTOR4:
      _lua_checkvector4(L, 1, &mx, &my, &mz, &mw);
      for (i = 2; i <= n; i++) {
        _lua_checkvector4(L, i, &x, &y, &z, &w);
        mx = fminf(x, mx), my = fminf(y, my), mz = fminf(z, mz), mw = fminf(w, mw);
      }
      _lua_pushvector4(L, mx, my, mz, mw);
      break;
    default:
      return _luaL_error(L, "min takes a number, integer, vector2, vector3, or vector4");
  }
  return 1;
}


static int _math_max (_lua_State *L) {
  int n = _lua_gettop(L);  /* number of arguments */
  int imax = 1;  /* index of current maximum value */
  int i;
  _luaL_argcheck(L, n >= 1, 1, "value expected");

  float x, y, z, w, mx, my, mz, mw;
  switch (_lua_type(L,1)) {
    case _LUA_TNUMBER:
      for (i = 2; i <= n; i++) {
        if (_lua_compare(L, imax, i, _LUA_OPLT))
          imax = i;
      }
      _lua_pushvalue(L, imax);
      break;
    case _LUA_TVECTOR2:
      _lua_checkvector2(L, 1, &mx, &my);
      for (i = 2; i <= n; i++) {
        _lua_checkvector2(L, i, &x, &y);
        mx = fmaxf(x, mx), my = fmaxf(y, my);
      }
      _lua_pushvector2(L, mx, my);
      break;
    case _LUA_TVECTOR3:
      _lua_checkvector3(L, 1, &mx, &my, &mz);
      for (i = 2; i <= n; i++) {
        _lua_checkvector3(L, i, &x, &y, &z);
        mx = fmaxf(x, mx), my = fmaxf(y, my), mz = fmaxf(z, mz);
      }
      _lua_pushvector3(L, mx, my, mz);
      break;
    case _LUA_TVECTOR4:
      _lua_checkvector4(L, 1, &mx, &my, &mz, &mw);
      for (i = 2; i <= n; i++) {
        _lua_checkvector4(L, i, &x, &y, &z, &w);
        mx = fmaxf(x, mx), my = fmaxf(y, my),  mz = fmaxf(z, mz), mw = fmaxf(w, mw);
      }
      _lua_pushvector4(L, mx, my, mz, mw);
      break;
    default:
      return _luaL_error(L, "max takes a number, integer, vector2, vector3, or vector4");
  }
  return 1;
}

/*
** This function uses 'double' (instead of '_lua_Number') to ensure that
** all bits from '_l_rand' can be represented, and that 'RANDMAX + 1.0'
** will keep full precision (ensuring that 'r' is always less than 1.0.)
*/
static int _math_random (_lua_State *L) {
  _lua_Integer low, up;
  double r = (double)_l_rand() * (1.0 / ((double)_L_RANDMAX + 1.0));
  switch (_lua_gettop(L)) {  /* _check number of arguments */
    case 0: {  /* no arguments */
      _lua_pushnumber(L, (_lua_Number)r);  /* Number between 0 and 1 */
      return 1;
    }
    case 1: {  /* only upper limit */
      low = 1;
      up = _luaL_checkinteger(L, 1);
      break;
    }
    case 2: {  /* lower and upper limits */
      low = _luaL_checkinteger(L, 1);
      up = _luaL_checkinteger(L, 2);
      break;
    }
    default: return _luaL_error(L, "wrong number of arguments");
  }
  /* random integer in the interval [low, up] */
  _luaL_argcheck(L, low <= up, 1, "interval is empty");
  _luaL_argcheck(L, low >= 0 || up <= _LUA_MAXINTEGER + low, 1,
                   "interval too large");
  r *= (double)(up - low) + 1.0;
  _lua_pushinteger(L, (_lua_Integer)r + low);
  return 1;
}


static int _math_randomseed (_lua_State *L) {
  _l_srand((unsigned int)(_lua_Integer)_luaL_checknumber(L, 1));
  (void)rand(); /* discard first value to avoid undesirable correlations */
  return 0;
}


static int _math_type (_lua_State *L) {
  if (_lua_type(L, 1) == _LUA_TNUMBER) {
      if (_lua_isinteger(L, 1))
        _lua_pushliteral(L, "integer");
      else
        _lua_pushliteral(L, "float");
  }
  else {
    _luaL_checkany(L, 1);
    _lua_pushnil(L);
  }
  return 1;
}


/*
** {==================================================================
** Deprecated functions (for compatibility only)
** ===================================================================
*/

static int _math_cosh (_lua_State *L) {
  float x, y, z, w;
  switch (_lua_type(L,1)) {
    case _LUA_TNUMBER:
      _lua_pushnumber(L, _l_mathop(cosh)(_luaL_checknumber(L, 1)));
      break;
    case _LUA_TVECTOR2:
      _lua_checkvector2(L, 1, &x, &y);
      _lua_pushvector2(L, coshf(x), coshf(y));
      break;
    case _LUA_TVECTOR3:
      _lua_checkvector3(L, 1, &x, &y, &z);
      _lua_pushvector3(L, coshf(x), coshf(y), coshf(z));
      break;
    case _LUA_TVECTOR4:
      _lua_checkvector4(L, 1, &x, &y, &z, &w);
      _lua_pushvector4(L, coshf(x), coshf(y), coshf(z), coshf(w));
      break;
    default:
      return _luaL_error(L, "cosh takes a number, integer, vector2, vector3, or vector4");
  }
  return 1;
}

static int _math_sinh (_lua_State *L) {
  float x, y, z, w;
  switch (_lua_type(L,1)) {
    case _LUA_TNUMBER:
      _lua_pushnumber(L, _l_mathop(sinh)(_luaL_checknumber(L, 1)));
      break;
    case _LUA_TVECTOR2:
      _lua_checkvector2(L, 1, &x, &y);
      _lua_pushvector2(L, sinhf(x), sinhf(y));
      break;
    case _LUA_TVECTOR3:
      _lua_checkvector3(L, 1, &x, &y, &z);
      _lua_pushvector3(L, sinhf(x), sinhf(y), sinhf(z));
      break;
    case _LUA_TVECTOR4:
      _lua_checkvector4(L, 1, &x, &y, &z, &w);
      _lua_pushvector4(L, sinhf(x), sinhf(y), sinhf(z), sinhf(w));
      break;
    default:
      return _luaL_error(L, "sinh takes a number, integer, vector2, vector3, or vector4");
  }
  return 1;
}

static int _math_tanh (_lua_State *L) {
  float x, y, z, w;
  switch (_lua_type(L,1)) {
    case _LUA_TNUMBER:
      _lua_pushnumber(L, _l_mathop(tanh)(_luaL_checknumber(L, 1)));
      break;
    case _LUA_TVECTOR2:
      _lua_checkvector2(L, 1, &x, &y);
      _lua_pushvector2(L, tanhf(x), tanhf(y));
      break;
    case _LUA_TVECTOR3:
      _lua_checkvector3(L, 1, &x, &y, &z);
      _lua_pushvector3(L, tanhf(x), tanhf(y), tanhf(z));
      break;
    case _LUA_TVECTOR4:
      _lua_checkvector4(L, 1, &x, &y, &z, &w);
      _lua_pushvector4(L, tanhf(x), tanhf(y), tanhf(z), tanhf(w));
      break;
    default:
      return _luaL_error(L, "tanh takes a number, integer, vector2, vector3, or vector4");
  }
  return 1;
}

static int _math_pow (_lua_State *L) {
  float l;
  float x, y, z, w;
  float x2, y2, z2, w2;
  switch (_lua_type(L,1)) {
    case _LUA_TNUMBER:
      if (_lua_type(L, 2) != _LUA_TNUMBER)
        return _luaL_error(L, "math.pow second argument must be a number");
      _lua_pushnumber(L, pow(_lua_tonumber(L, 1), _lua_tonumber(L, 2)));
      break;
    case _LUA_TVECTOR2:
      _lua_checkvector2(L, 1, &x, &y);
      if (_lua_type(L, 2) == _LUA_TNUMBER) {
        x2 = (float) _luaL_checknumber(L, 2);
        _lua_pushvector2(L, powf(x, x2), powf(y, x2));
      } else if (_lua_type(L, 2) == _LUA_TVECTOR2) {
        _lua_checkvector2(L, 2, &x2, &y2);
        _lua_pushvector2(L, powf(x, x2), powf(y, y2));
      } else {
        return _luaL_error(L, "math.pow second argument must be a number or vector2");
      }
      break;
    case _LUA_TVECTOR3:
      _lua_checkvector3(L, 1, &x, &y, &z);
      if (_lua_type(L, 2) == _LUA_TNUMBER) {
        x2 = (float) _luaL_checknumber(L, 2);
        _lua_pushvector3(L, powf(x, x2), powf(y, x2), powf(z, x2));
      } else if (_lua_type(L, 2) == _LUA_TVECTOR3) {
        _lua_checkvector3(L, 2, &x2, &y2, &z2);
        _lua_pushvector3(L, powf(x, x2), powf(y, y2), powf(z, z2));
      } else {
        return _luaL_error(L, "math.pow second argument must be a number or vector3");
      }
      break;
    case _LUA_TVECTOR4:
      _lua_checkvector4(L, 1, &x, &y, &z, &w);
      if (_lua_type(L, 2) == _LUA_TNUMBER) {
        x2 = (float) _luaL_checknumber(L, 2);
        _lua_pushvector4(L, powf(x, x2), powf(y, x2), powf(z, x2), powf(w, x2));
      } else if (_lua_type(L, 2) == _LUA_TVECTOR4) {
        _lua_checkvector4(L, 2, &x2, &y2, &z2, &w2);
        _lua_pushvector4(L, powf(x, x2), powf(y, y2), powf(z, z2), powf(w, w2));
      } else {
        return _luaL_error(L, "math.pow second argument must be a number or vector4");
      }
      break;
    case _LUA_TQUAT:
      if (_lua_type(L, 2) != _LUA_TNUMBER)
        return _luaL_error(L, "math.pow second argument must be a number");

      _lua_checkquat(L, 1, &w, &x, &y, &z);
      if ((l = sqrtf(x*x + y*y + z*z)) == 0.f) {
        _lua_pushquat(L, 1, 0, 0, 0);
      } else {
        float angle = (float) (_lua_tonumber(L, 2) * acos(w)); /* without the factor of 2 */
        float sangle = sinf(angle);
        _lua_pushquat(L, cosf(angle), sangle * x/l, sangle * y/l, sangle * z/l);
      }
      break;
    default:
      return _luaL_error(L, "use math.pow(number, number) or math.pow(quat, number) or math.pow(vec, vec) or math.pow(vec, number)");
  }
  return 1;
}

static int _math_frexp (_lua_State *L) {
  int e;
  _lua_pushnumber(L, _l_mathop(frexp)(_luaL_checknumber(L, 1), &e));
  _lua_pushinteger(L, e);
  return 2;
}

static int _math_ldexp (_lua_State *L) {
  _lua_Number x = _luaL_checknumber(L, 1);
  int ep = (int)_luaL_checkinteger(L, 2);
  _lua_pushnumber(L, _l_mathop(ldexp)(x, ep));
  return 1;
}

static int _math_log10 (_lua_State *L) {
  float x, y, z, w;
  switch (_lua_type(L,1)) {
    case _LUA_TNUMBER:
      _lua_pushnumber(L, _l_mathop(log10)(_luaL_checknumber(L, 1)));
      break;
    case _LUA_TVECTOR2:
      _lua_checkvector2(L, 1, &x, &y);
      _lua_pushvector2(L, log10f(x), log10f(y));
      break;
    case _LUA_TVECTOR3:
      _lua_checkvector3(L, 1, &x, &y, &z);
      _lua_pushvector3(L, log10f(x), log10f(y), log10f(z));
      break;
    case _LUA_TVECTOR4:
      _lua_checkvector4(L, 1, &x, &y, &z, &w);
      _lua_pushvector4(L, log10f(x), log10f(y), log10f(z), log10f(w));
      break;
    default:
      return _luaL_error(L, "log10 takes a number, integer, vector2, vector3, or vector4");
  }
  return 1;
}

/* }================================================================== */

static float _do_clamp (float a, float b, float c)
{
  if (a<b) return b;
  if (a>c) return c;
  return a;
}

static int _math_clamp (_lua_State *L) {
  if (_lua_gettop(L)!=3) return _luaL_error(L, "wrong number of arguments");
  switch (_lua_type(L,1)) {
    case _LUA_TNUMBER: {
      _lua_Number a, b, c;
      a = _luaL_checknumber(L,1);
      b = _luaL_checknumber(L,2);
      c = _luaL_checknumber(L,3);
      if (a<b) a = b;
      if (a>c) a = c;
      _lua_pushnumber(L, a);
    } break;
    case _LUA_TVECTOR2: {
      float xa, ya;
      float xb, yb;
      float xc, yc;
      _lua_checkvector2(L, 1, &xa, &ya);
      _lua_checkvector2(L, 2, &xb, &yb);
      _lua_checkvector2(L, 3, &xc, &yc);
      _lua_pushvector2(L, _do_clamp(xa,xb,xc), _do_clamp(ya,yb,yc));
    } break;
    case _LUA_TVECTOR3: {
      float xa, ya, za;
      float xb, yb, zb;
      float xc, yc, zc;
      _lua_checkvector3(L, 1, &xa, &ya, &za);
      _lua_checkvector3(L, 2, &xb, &yb, &zb);
      _lua_checkvector3(L, 3, &xc, &yc, &zc);
      _lua_pushvector3(L, _do_clamp(xa,xb,xc), _do_clamp(ya,yb,yc), _do_clamp(za,zb,zc));
    } break;
    case _LUA_TVECTOR4: {
      float xa, ya, za, wa;
      float xb, yb, zb, wb;
      float xc, yc, zc, wc;
      _lua_checkvector4(L, 1, &xa, &ya, &za, &wa);
      _lua_checkvector4(L, 2, &xb, &yb, &zb, &wb);
      _lua_checkvector4(L, 3, &xc, &yc, &zc, &wc);
      _lua_pushvector4(L, _do_clamp(xa,xb,xc), _do_clamp(ya,yb,yc), _do_clamp(za,zb,zc), _do_clamp(wa,wb,wc));
    } break;
    default: return _luaL_error(L, "clamp only works on number, vector2, vector3, vector4");
  }
  return 1;
}

static const _luaL_Reg _mathlib[] = {
  {"abs",   _math_abs},
  {"acos",  _math_acos},
  {"asin",  _math_asin},
  {"atan",  _math_atan},
  {"ceil",  _math_ceil},
  {"cos",   _math_cos},
  {"deg",   _math_deg},
  {"exp",   _math_exp},
  {"tointeger", _math_toint},
  {"floor", _math_floor},
  {"fmod",   _math_fmod},
  {"ult",   _math_ult},
  {"log",   _math_log},
  {"max",   _math_max},
  {"min",   _math_min},
  {"modf",   _math_modf},
  {"rad",   _math_rad},
  {"random",     _math_random},
  {"randomseed", _math_randomseed},
  {"sin",   _math_sin},
  {"sqrt",  _math_sqrt},
  {"tan",   _math_tan},
  {"type", _math_type},

  { "clamp", _math_clamp },

  {"atan2", _math_atan},
  {"cosh",   _math_cosh},
  {"sinh",   _math_sinh},
  {"tanh",   _math_tanh},
  {"pow",   _math_pow},
  {"frexp", _math_frexp},
  {"ldexp", _math_ldexp},
  {"log10", _math_log10},
  /* placeholders */
  {"pi", NULL},
  {"huge", NULL},
  {"maxinteger", NULL},
  {"mininteger", NULL},
  {NULL, NULL}
};


/*
** Open math library
*/
_LUAMOD_API int _luaopen_math(_lua_State *L) {
	_luaL_newlib(L, _mathlib);
	_lua_pushnumber(L, _PI);
	_lua_setfield(L, -2, "pi");
	_lua_pushnumber(L, (_lua_Number)HUGE_VAL);
	_lua_setfield(L, -2, "huge");
	_lua_pushinteger(L, _LUA_MAXINTEGER);
	_lua_setfield(L, -2, "maxinteger");
	_lua_pushinteger(L, _LUA_MININTEGER);
	_lua_setfield(L, -2, "mininteger");

	return 1;
}
