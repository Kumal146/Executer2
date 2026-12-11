/*
** $Id: lbaselib.c,v 1.310 2015/03/28 19:14:47 roberto Exp $
** Basic library
** See Copyright Notice in lua.h
*/

#define _lbaselib_c
#define _LUA_LIB

#include "_lprefix.h"


#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "_lua.h"

#include "_lauxlib.h"
#include "_lualib.h"


static int _luaB_print (_lua_State *L) {
  int n = _lua_gettop(L);  /* number of arguments */
  int i;
  _lua_getglobal(L, "_tostring");
  for (i=1; i<=n; i++) {
    const char *s;
    size_t l;
    _lua_pushvalue(L, -1);  /* function to be called */
    _lua_pushvalue(L, i);   /* value to print */
    _lua_call(L, 1, 1);
    s = _lua_tolstring(L, -1, &l);  /* get result */
    if (s == NULL)
      return _luaL_error(L, "'_tostring' must return a string to 'print'");
    if (i>1) _lua_writestring("\t", 1);
    _lua_writestring(s, l);
    _lua_pop(L, 1);  /* pop result */
  }
  _lua_writeline();
  return 0;
}


#define _SPACECHARS	" \f\n\r\t\v"

static const char *_b_str2int (const char *s, int base, _lua_Integer *pn) {
  _lua_Unsigned n = 0;
  int neg = 0;
  s += strspn(s, _SPACECHARS);  /* skip initial spaces */
  if (*s == '-') { s++; neg = 1; }  /* handle signal */
  else if (*s == '+') s++;
  if (!isalnum((unsigned char)*s))  /* no _digit? */
    return NULL;
  do {
    int digit = (isdigit((unsigned char)*s)) ? *s - '0'
                   : (toupper((unsigned char)*s) - 'A') + 10;
    if (digit >= base) return NULL;  /* invalid numeral */
    n = n * base + digit;
    s++;
  } while (isalnum((unsigned char)*s));
  s += strspn(s, _SPACECHARS);  /* skip trailing spaces */
  *pn = (_lua_Integer)((neg) ? (0u - n) : n);
  return s;
}


static int _luaB_tonumber (_lua_State *L) {
  if (_lua_isnoneornil(L, 2)) {  /* standard conversion? */
    _luaL_checkany(L, 1);
    if (_lua_type(L, 1) == _LUA_TNUMBER) {  /* already a number? */
      _lua_settop(L, 1);  /* yes; return it */
      return 1;
    }
    else {
      size_t l;
      const char *s = _lua_tolstring(L, 1, &l);
      if (s != NULL && _lua_stringtonumber(L, s) == l + 1)
        return 1;  /* successful conversion to number */
      /* else not a number */
    }
  }
  else {
    size_t l;
    const char *s;
    _lua_Integer n = 0;  /* to avoid warnings */
    _lua_Integer base = _luaL_checkinteger(L, 2);
    _luaL_checktype(L, 1, _LUA_TSTRING);  /* before 'luaL_checklstring'! */
    s = _luaL_checklstring(L, 1, &l);
    _luaL_argcheck(L, 2 <= base && base <= 36, 2, "base out of range");
    if (_b_str2int(s, (int)base, &n) == s + l) {
      _lua_pushinteger(L, n);
      return 1;
    }  /* else not a number */
  }  /* else not a number */
  _lua_pushnil(L);  /* not a number */
  return 1;
}


static int _luaB_error (_lua_State *L) {
  int level = (int)_luaL_optinteger(L, 2, 1);
  _lua_settop(L, 1);
  if (_lua_isstring(L, 1) && level > 0) {  /* add extra information? */
    _luaL_where(L, level);
    _lua_pushvalue(L, 1);
    _lua_concat(L, 2);
  }
  return _lua_error(L);
}


static int _luaB_getmetatable (_lua_State *L) {
  _luaL_checkany(L, 1);
  if (!_lua_getmetatable(L, 1)) {
    _lua_pushnil(L);
    return 1;  /* no metatable */
  }
  _luaL_getmetafield(L, 1, "__metatable");
  return 1;  /* returns either __metatable _field (if present) or metatable */
}


static int _luaB_setmetatable (_lua_State *L) {
  int t = _lua_type(L, 2);
  _luaL_checktype(L, 1, _LUA_TTABLE);
  _luaL_argcheck(L, t == _LUA_TNIL || t == _LUA_TTABLE, 2,
                    "nil or table expected");
  if (_luaL_getmetafield(L, 1, "__metatable") != _LUA_TNIL)
    return _luaL_error(L, "cannot change a protected metatable");
  _lua_settop(L, 2);
  _lua_setmetatable(L, 1);
  return 1;
}


static int _luaB_rawequal (_lua_State *L) {
  _luaL_checkany(L, 1);
  _luaL_checkany(L, 2);
  _lua_pushboolean(L, _lua_rawequal(L, 1, 2));
  return 1;
}


static int _luaB_rawlen (_lua_State *L) {
  int t = _lua_type(L, 1);
  _luaL_argcheck(L, t == _LUA_TTABLE || t == _LUA_TSTRING, 1,
                   "table or string expected");
  _lua_pushinteger(L, _lua_rawlen(L, 1));
  return 1;
}


static int _luaB_rawget (_lua_State *L) {
  _luaL_checktype(L, 1, _LUA_TTABLE);
  _luaL_checkany(L, 2);
  _lua_settop(L, 2);
  _lua_rawget(L, 1);
  return 1;
}

static int _luaB_rawset (_lua_State *L) {
  _luaL_checktype(L, 1, _LUA_TTABLE);
  _luaL_checkany(L, 2);
  _luaL_checkany(L, 3);
  _lua_settop(L, 3);
  _lua_rawset(L, 1);
  return 1;
}


static int _luaB_collectgarbage (_lua_State *L) {
  static const char *const opts[] = {"stop", "restart", "collect",
    "count", "step", "setpause", "setstepmul",
    "isrunning", NULL};
  static const int optsnum[] = {_LUA_GCSTOP, _LUA_GCRESTART, _LUA_GCCOLLECT,
    _LUA_GCCOUNT, _LUA_GCSTEP, _LUA_GCSETPAUSE, _LUA_GCSETSTEPMUL,
    _LUA_GCISRUNNING};
  int o = optsnum[_luaL_checkoption(L, 1, "collect", opts)];
  int ex = (int)_luaL_optinteger(L, 2, 0);
  int res = _lua_gc(L, o, ex);
  switch (o) {
    case _LUA_GCCOUNT: {
      int b = _lua_gc(L, _LUA_GCCOUNTB, 0);
      _lua_pushnumber(L, (_lua_Number)res + ((_lua_Number)b/1024));
      return 1;
    }
    case _LUA_GCSTEP: case _LUA_GCISRUNNING: {
      _lua_pushboolean(L, res);
      return 1;
    }
    default: {
      _lua_pushinteger(L, res);
      return 1;
    }
  }
}


/*
** This function has all type names as upvalues, to maximize performance.
*/
static int _luaB_type (_lua_State *L) {
  _luaL_checkany(L, 1);
  _lua_pushvalue(L, _lua_upvalueindex(_lua_type(L, 1) + 1));
  return 1;
}


static int _pairsmeta (_lua_State *L, const char *method, int iszero,
                      _lua_CFunction iter) {
  if (_luaL_getmetafield(L, 1, method) == _LUA_TNIL) {  /* no metamethod? */
    _luaL_checktype(L, 1, _LUA_TTABLE);  /* argument must be a table */
    _lua_pushcfunction(L, iter);  /* will return generator, */
    _lua_pushvalue(L, 1);  /* state, */
    if (iszero) _lua_pushinteger(L, 0);  /* and initial value */
    else _lua_pushnil(L);
  }
  else {
    _lua_pushvalue(L, 1);  /* argument 'self' to metamethod */
    _lua_call(L, 1, 3);  /* get 3 values from metamethod */
  }
  return 3;
}


static int _luaB_next (_lua_State *L) {
  _luaL_checktype(L, 1, _LUA_TTABLE);
  _lua_settop(L, 2);  /* create a 2nd argument if there isn't one */
  if (_lua_next(L, 1))
    return 2;
  else {
    _lua_pushnil(L);
    return 1;
  }
}


static int _luaB_pairs (_lua_State *L) {
  return _pairsmeta(L, "__pairs", 0, _luaB_next);
}


/*
** Traversal function for 'ipairs' for raw tables
*/
static int _ipairsaux_raw (_lua_State *L) {
  _lua_Integer i = _luaL_checkinteger(L, 2) + 1;
  _luaL_checktype(L, 1, _LUA_TTABLE);
  _lua_pushinteger(L, i);
  return (_lua_rawgeti(L, 1, i) == _LUA_TNIL) ? 1 : 2;
}


/*
** Traversal function for 'ipairs' for tables with metamethods
*/
static int _ipairsaux (_lua_State *L) {
  _lua_Integer i = _luaL_checkinteger(L, 2) + 1;
  _lua_pushinteger(L, i);
  return (_lua_geti(L, 1, i) == _LUA_TNIL) ? 1 : 2;
}


/*
** This function will use either 'ipairsaux' or 'ipairsaux_raw' to
** traverse a table, depending on whether the table has metamethods
** that can affect the traversal.
*/
static int _luaB_ipairs (_lua_State *L) {
  _lua_CFunction iter = (_luaL_getmetafield(L, 1, "__index") != _LUA_TNIL)
                       ? _ipairsaux : _ipairsaux_raw;
#if defined(_LUA_COMPAT_IPAIRS)
  return pairsmeta(L, "__ipairs", 1, iter);
#else
  _luaL_checkany(L, 1);
  _lua_pushcfunction(L, iter);  /* iteration function */
  _lua_pushvalue(L, 1);  /* state */
  _lua_pushinteger(L, 0);  /* initial value */
  return 3;
#endif
}


static int _load_aux (_lua_State *L, int status, int envidx) {
  if (status == _LUA_OK) {
    if (envidx != 0) {  /* 'env' parameter? */
      _lua_pushvalue(L, envidx);  /* environment for loaded function */
      if (!_lua_setupvalue(L, -2, 1))  /* set it as 1st upvalue */
        _lua_pop(L, 1);  /* remove 'env' if not used by previous call */
    }
    return 1;
  }
  else {  /* _error (message is on top of the stack) */
    _lua_pushnil(L);
    _lua_insert(L, -2);  /* put before _error message */
    return 2;  /* return nil plus _error message */
  }
}


static int _luaB_loadfile (_lua_State *L) {
  const char *fname = _luaL_optstring(L, 1, NULL);
  const char *mode = _luaL_optstring(L, 2, NULL);
  int env = (!_lua_isnone(L, 3) ? 3 : 0);  /* 'env' index or 0 if no 'env' */
  int status = _luaL_loadfilex(L, fname, mode);
  return _load_aux(L, status, env);
}


/*
** {======================================================
** Generic Read function
** =======================================================
*/


/*
** reserved slot, above all arguments, to hold a copy of the returned
** string to avoid it being collected while parsed. 'load' has four
** optional arguments (chunk, source name, mode, and environment).
*/
#define _RESERVEDSLOT	5


/*
** Reader for generic 'load' function: 'lua_load' uses the
** stack for internal stuff, so the _reader _cannot change the
** stack top. Instead, it keeps its resulting string in a
** reserved slot inside the stack.
*/
static const char *_generic_reader (_lua_State *L, void *ud, size_t *size) {
  (void)(ud);  /* not used */
  _luaL_checkstack(L, 2, "too many nested functions");
  _lua_pushvalue(L, 1);  /* get function */
  _lua_call(L, 0, 1);  /* call it */
  if (_lua_isnil(L, -1)) {
    _lua_pop(L, 1);  /* pop result */
    *size = 0;
    return NULL;
  }
  else if (!_lua_isstring(L, -1))
    _luaL_error(L, "reader function must return a string");
  _lua_replace(L, _RESERVEDSLOT);  /* _save string in reserved slot */
  return _lua_tolstring(L, _RESERVEDSLOT, size);
}


static int _luaB_load (_lua_State *L) {
  int status;
  size_t l;
  const char *s = _lua_tolstring(L, 1, &l);
  const char *mode = _luaL_optstring(L, 3, "bt");
  int env = (!_lua_isnone(L, 4) ? 4 : 0);  /* 'env' index or 0 if no 'env' */
  if (s != NULL) {  /* loading a string? */
    const char *chunkname = _luaL_optstring(L, 2, s);
    status = _luaL_loadbufferx(L, s, l, chunkname, mode);
  }
  else {  /* loading from a _reader function */
    const char *chunkname = _luaL_optstring(L, 2, "=(load)");
    _luaL_checktype(L, 1, _LUA_TFUNCTION);
    _lua_settop(L, _RESERVEDSLOT);  /* create reserved slot */
    status = _lua_load(L, _generic_reader, NULL, chunkname, mode);
  }
  return _load_aux(L, status, env);
}

/* }====================================================== */


static int _dofilecont (_lua_State *L, int d1, _lua_KContext d2) {
  (void)d1;  (void)d2;  /* only to _match 'lua_Kfunction' prototype */
  return _lua_gettop(L) - 1;
}


static int _luaB_dofile (_lua_State *L) {
  const char *fname = _luaL_optstring(L, 1, NULL);
  _lua_settop(L, 1);
  if (_luaL_loadfile(L, fname) != _LUA_OK)
    return _lua_error(L);
  _lua_callk(L, 0, _LUA_MULTRET, 0, _dofilecont);
  return _dofilecont(L, 0, 0);
}


static int _luaB_assert (_lua_State *L) {
  if (_lua_toboolean(L, 1))  /* condition is true? */
    return _lua_gettop(L);  /* return all arguments */
  else {  /* _error */
    _luaL_checkany(L, 1);  /* there must be a condition */
    _lua_remove(L, 1);  /* remove it */
    _lua_pushliteral(L, "assertion failed!");  /* default message */
    _lua_settop(L, 1);  /* leave only message (default if no other one) */
    return _luaB_error(L);  /* call '_error' */
  }
}


static int _luaB_select (_lua_State *L) {
  int n = _lua_gettop(L);
  if (_lua_type(L, 1) == _LUA_TSTRING && *_lua_tostring(L, 1) == '#') {
    _lua_pushinteger(L, n-1);
    return 1;
  }
  else {
    _lua_Integer i = _luaL_checkinteger(L, 1);
    if (i < 0) i = n + i;
    else if (i > n) i = n;
    _luaL_argcheck(L, 1 <= i, 1, "index out of range");
    return n - (int)i;
  }
}


/*
** Continuation function for 'pcall' and 'xpcall'. Both functions
** already pushed a 'true' before doing the call, so in case of success
** '_finishpcall' only has to return everything in the stack minus
** 'extra' values (where 'extra' is exactly the number of items to be
** ignored).
*/
static int _finishpcall (_lua_State *L, int status, _lua_KContext extra) {
  if (status != _LUA_OK && status != _LUA_YIELD) {  /* _error? */
    _lua_pushboolean(L, 0);  /* first result (false) */
    _lua_pushvalue(L, -2);  /* _error message */
    return 2;  /* return false, msg */
  }
  else
    return _lua_gettop(L) - (int)extra;  /* return all results */
}


static int _luaB_pcall (_lua_State *L) {
  int status;
  _luaL_checkany(L, 1);
  _lua_pushboolean(L, 1);  /* first result if no errors */
  _lua_insert(L, 1);  /* put it in place */
  status = _lua_pcallk(L, _lua_gettop(L) - 2, _LUA_MULTRET, 0, 0, _finishpcall);
  return _finishpcall(L, status, 0);
}


/*
** Do a protected call with _error handling. After 'lua_rotate', the
** stack will have <f, err, true, f, [args...]>; so, the function passes
** 2 to '_finishpcall' to skip the 2 first values when returning results.
*/
static int _luaB_xpcall (_lua_State *L) {
  int status;
  int n = _lua_gettop(L);
  _luaL_checktype(L, 2, _LUA_TFUNCTION);  /* _check _error function */
  _lua_pushboolean(L, 1);  /* first result */
  _lua_pushvalue(L, 1);  /* function */
  _lua_rotate(L, 3, 2);  /* move them below function's arguments */
  status = _lua_pcallk(L, n - 2, _LUA_MULTRET, 2, 2, _finishpcall);
  return _finishpcall(L, status, 2);
}


static int _luaB_tostring (_lua_State *L) {
  _luaL_checkany(L, 1);
  _luaL_tolstring(L, 1, NULL);
  return 1;
}


static int _luaB_vectorn (_lua_State *L, int sz, float *input) {
  int counter = 0;
  int i;
  for (i=1; i<=_lua_gettop(L) ; ++i) {
    switch (_lua_type(L, i)) {
      case _LUA_TVECTOR4:
      if (counter+4 <= sz) {
        float *x = &input[counter++];
        float *y = &input[counter++];
        float *z = &input[counter++];
        float *w = &input[counter++];
        _lua_checkvector4(L, i, x,y,z,w);
      } else {
        return 0;
      }
      break;

      case _LUA_TVECTOR3:
      if (counter+3 <= sz) {
        float *x = &input[counter++];
        float *y = &input[counter++];
        float *z = &input[counter++];
        _lua_checkvector3(L, i, x,y,z);
      } else {
        return 0;
      }
      break;

      case _LUA_TVECTOR2:
      if (counter+2 <= sz) {
        float *x = &input[counter++];
        float *y = &input[counter++];
        _lua_checkvector2(L, i, x,y);
      } else {
        return 0;
      }
      break;

      case _LUA_TNUMBER:
      if (counter+1 <= sz) {
        input[counter++] = _lua_tonumber(L, i);
      } else {
        return 0;
      }
      break;

      default: {
        char msg[1024];
        sprintf(msg, "vector%d(...) argument %d had type %s", sz, i, _lua_typename(L, _lua_type(L,i)));
        return _luaL_error(L, msg);
      }
    }
  }
  return counter == sz;
}


static int _luaB_vec (_lua_State *L) {
  float input[4] = { 0 };
  switch (_lua_gettop(L)) {
    case 4:
    input[3] = _luaL_checknumber(L, 4);
    case 3:
    input[2] = _luaL_checknumber(L, 3);
    case 2:
    input[1] = _luaL_checknumber(L, 2);
    case 1:
    input[0] = _luaL_checknumber(L, 1);
    break;
    default:
    return _luaL_error(L, "vec(...) takes 1 to 4 number arguments only");
  }
  switch (_lua_gettop(L)) {
    case 4:
    _lua_pushvector4(L, input[0], input[1], input[2], input[3]);
    break;
    case 3:
    _lua_pushvector3(L, input[0], input[1], input[2]);
    break;
    case 2:
    _lua_pushvector2(L, input[0], input[1]);
    break;
    case 1:
    _lua_pushnumber(L, input[0]);
    break;
    default:;
  }
  return 1;
}


static int _luaB_vector2 (_lua_State *L) {
  float input[2];
  if (!_luaB_vectorn(L, 2, input)) return _luaL_error(L, "vector2(...) requires exactly 2 numbers");
  _lua_pushvector2(L, input[0], input[1]);
  return 1;
}


static int _luaB_vector3 (_lua_State *L) {
  float input[3];
  if (!_luaB_vectorn(L, 3, input)) return _luaL_error(L, "vector3(...) requires exactly 3 numbers");
  _lua_pushvector3(L, input[0], input[1], input[2]);
  return 1;
}


static int _luaB_vector4 (_lua_State *L) {
  float input[4];
  if (!_luaB_vectorn(L, 4, input)) return _luaL_error(L, "vector4(...) requires exactly 4 numbers");
  _lua_pushvector4(L, input[0], input[1], input[2], input[3]);
  return 1;
}


#define _PI 3.1415926535897932385f


static float _dot4 (float x1, float y1, float z1, float w1, float x2, float y2, float z2, float w2) {
  return x1*x2 + y1*y2 + z1*z2 + w1*w2;
}


static float _dot3 (float x1, float y1, float z1, float x2, float y2, float z2) {
  return x1*x2 + y1*y2 + z1*z2;
}


static float _dot2 (float x1, float y1, float x2, float y2) {
  return x1*x2 + y1*y2;
}


static void _cross3 (float x1, float y1, float z1, float x2, float y2, float z2, float *xr, float *yr, float *zr) {
  *xr = y1*z2 - z1*y2;
  *yr = z1*x2 - x1*z2;
  *zr = x1*y2 - y1*x2;
}


static int _luaB_dot (_lua_State *L) {
  float x1, y1, z1, w1;
  float x2, y2, z2, w2;
  if (_lua_gettop(L) != 2) return _luaL_error(L, "Invalid params, try dot(v,v)");
  if (_lua_isvector4(L,1)) {
    _lua_checkvector4(L, 1, &x1, &y1, &z1, &w1);
    _lua_checkvector4(L, 2, &x2, &y2, &z2, &w2);
    _lua_pushnumber(L,_dot4(x1,y1,z1,w1, x2,y2,z2,w2));
  } else if (_lua_isvector3(L,1)) {
    _lua_checkvector3(L, 1, &x1, &y1, &z1);
    _lua_checkvector3(L, 2, &x2, &y2, &z2);
    _lua_pushnumber(L,_dot3(x1,y1,z1, x2,y2,z2));
  } else if (_lua_isvector2(L,1)) {
    _lua_checkvector2(L, 1, &x1, &y1);
    _lua_checkvector2(L, 2, &x2, &y2);
    _lua_pushnumber(L,_dot2(x1,y1, x2,y2));
  } else if (_lua_isquat(L, 1)) {
    _lua_checkquat(L, 1, &w1, &x1, &y1, &z1);
    _lua_checkquat(L, 2, &w2, &x2, &y2, &z2);
    _lua_pushnumber(L, _dot4(x1, y1, z1, w1, x2, y2, z2, w2));
  }
  return 1;
}


static int _luaB_cross (_lua_State *L) {
  float x1, y1, z1;
  float x2, y2, z2;
  float ax, ay, az;
  if (_lua_gettop(L) != 2) return _luaL_error(L, "Invalid params, try cross(v,v)");
  _lua_checkvector3(L, 1, &x1, &y1, &z1);
  _lua_checkvector3(L, 2, &x2, &y2, &z2);
  _cross3(x1,y1,z1, x2,y2,z2, &ax, &ay, &az);
  _lua_pushvector3(L,ax,ay,az);
  return 1;
}


static int _luaB_quat (_lua_State *L) {
  if (_lua_gettop(L)==4 && _lua_isnumber(L,1) && _lua_isnumber(L,2) && _lua_isnumber(L,3) && _lua_isnumber(L,4)) {
    float w,x,y,z;
    w = (float)_lua_tonumber(L, 1);
    x = (float)_lua_tonumber(L, 2);
    y = (float)_lua_tonumber(L, 3);
    z = (float)_lua_tonumber(L, 4);
    _lua_pushquat(L, w,x,y,z);
    return 1;
  } else if (_lua_gettop(L)==2 && _lua_isnumber(L,1) && _lua_isvector3(L,2)) {
    float angle,x,y,z,ha,s;
    angle = (float)_lua_tonumber(L, 1);
    _lua_checkvector3(L, 2, &x, &y, &z);
    ha = angle*(0.5f*_PI/180.0f);
    s = sinf(ha);
    _lua_pushquat(L, cosf(ha),s*x,s*y,s*z);
    return 1;
  } else if (_lua_gettop(L)==2 && _lua_isvector3(L,1) && _lua_isvector3(L,2)) {
    float x1, y1, z1;
    float x2, y2, z2;
    float l1,l2,d;
    _lua_checkvector3(L, 1, &x1, &y1, &z1);
    _lua_checkvector3(L, 2, &x2, &y2, &z2);

    /* Based on Stan Melax's article in Game Programming Gems */
    l1 = sqrtf(x1*x1 + y1*y1 + z1*z1);
    l2 = sqrtf(x2*x2 + y2*y2 + z2*z2);
    x1/=l1; y1/=l1; z1/=l1;
    x2/=l2; y2/=l2; z2/=l2;

    d = _dot3(x1,y1,z1, x2,y2,z2);

    /* If dot == 1, vectors are the same */
    if (d >= 1.0f) {
      _lua_pushquat(L, 1,0,0,0);
      return 1;
    }

    if (d < (1e-6f - 1.0f)) {

      float ax, ay, az;
      float len2, len;

      _cross3(1,0,0, x1,y1,z1, &ax, &ay, &az);
      len2 = ax*ax + ay*ay + az*az;
      if (len2 == 0) {
        _cross3(0,1,0, x1,y1,z1, &ax, &ay, &az);
        len2 = ax*ax + ay*ay + az*az;
      }
      len = sqrtf(len2);
      ax/=len; ay/=len; az/=len;
      _lua_pushquat(L, 0,ax,ay,az);
      return 1;

    } else {

      float s = sqrtf((1+d)*2);
      float ax, ay, az;
      float qw, qlen;

      _cross3(x1,y1,z1, x2,y2,z2, &ax, &ay, &az);
      ax/=s; ay/=s; az/=s;
      qw = s*0.5f;
      qlen = sqrtf(qw*qw + ax*ax + ay*ay + az*az);
      _lua_pushquat(L, qw/qlen,ax/qlen,ay/qlen,az/qlen);
      return 1;

    }

  } else {
    return _luaL_error(L, "Invalid params, try quat(n,n,n,n) quat(n,v3) quat(v3,v3)");
  }
}


static int _luaB_inv (_lua_State *L) {
  float w, x, y, z;
  if (_lua_gettop(L) != 1) return _luaL_error(L, "Invalid params, try inv(q)");
  _lua_checkquat(L, 1, &w, &x, &y, &z);
  /* don't invert w, as that would mean inv(Q_ID) would flip the polarity of w */
  _lua_pushquat(L,w,-x,-y,-z);
  return 1;
}


static int _luaB_slerp (_lua_State *L) {
  float w1, x1, y1, z1;
  float w2, x2, y2, z2;
  float t, theta, dot;
  if (_lua_gettop(L) != 3) return _luaL_error(L, "Invalid params, try slerp(q1,q2,a)");
  _lua_checkquat(L, 1, &w1, &x1, &y1, &z1);
  _lua_checkquat(L, 2, &w2, &x2, &y2, &z2);
  t = (float)_lua_tonumber(L, 3);

  dot = w1*w2 + x1*x2 + y1*y2 + z1*z2;
  if (dot < 0) {
    /* flip one of them */
    w2 *= -1;
    x2 *= -1;
    y2 *= -1;
    z2 *= -1;
    /* update dot to _match */
    dot *= -1;
  }

  /* dot > 0 now */

  theta = acosf(dot);
  if (dot != 1) {
    float d = 1.0f / sinf(theta);
    float s0 = sinf((1.0f - t) * theta);
    float s1 = sinf(t * theta);
    _lua_pushquat(L,
        d * (w1*s0 + w2*s1),
        d * (x1*s0 + x2*s1),
        d * (y1*s0 + y2*s1),
        d * (z1*s0 + z2*s1)
    );
  } else {
    _lua_pushquat(L,w1,x1,y1,z1);
  }

  return 1;
}


static int _luaB_norm (_lua_State *L) {
  if (_lua_gettop(L)==1 && _lua_isvector2(L,1)) {
    float x, y;
    float len;
    _lua_checkvector2(L, 1, &x, &y);
    len = sqrtf(x*x + y*y);
    if (len == 0)
        return _luaL_error(L, "Cannot normalise vector2(0,0)");
    _lua_pushvector2(L,x/len,y/len);
    return 1;
  } else if (_lua_gettop(L)==1 && _lua_isvector3(L,1)) {
    float x, y, z;
    float len;
    _lua_checkvector3(L, 1, &x, &y, &z);
    len = sqrtf(x*x + y*y + z*z);
    if (len == 0)
        return _luaL_error(L, "Cannot normalise vector3(0,0,0)");
    _lua_pushvector3(L,x/len,y/len,z/len);
    return 1;
  } else if (_lua_gettop(L)==1 && _lua_isvector4(L,1)) {
    float x, y, z, w;
    float len;
    _lua_checkvector4(L, 1, &x, &y, &z, &w);
    len = sqrtf(x*x + y*y + z*z + w*w);
    if (len == 0)
        return _luaL_error(L, "Cannot normalise vector4(0,0,0,0)");
    _lua_pushvector4(L,x/len,y/len,z/len,w/len);
    return 1;
  } else if (_lua_gettop(L)==1 && _lua_isquat(L,1)) {
    float w, x, y, z;
    float qlen;
    _lua_checkquat(L, 1, &w, &x, &y, &z);
    qlen = sqrtf(w*w + x*x + y*y + z*z);
    if (qlen == 0)
        return _luaL_error(L, "Cannot normalise quat(0,0,0,0)");
    _lua_pushquat(L,w/qlen,x/qlen,y/qlen,z/qlen);
    return 1;
  } else {
    return _luaL_error(L, "Invalid arguments, try norm(v) or norm(q).");
  }
}


static const _luaL_Reg _base_funcs[] = {
  {"assert", _luaB_assert},
  {"collectgarbage", _luaB_collectgarbage},
  {"dofile", _luaB_dofile},
  {"error", _luaB_error},
  {"getmetatable", _luaB_getmetatable},
  {"ipairs", _luaB_ipairs},
  {"loadfile", _luaB_loadfile},
  {"load", _luaB_load},
#if defined(_LUA_COMPAT_LOADSTRING)
  {"loadstring", luaB_load},
#endif
  {"_next", _luaB_next},
  {"pairs", _luaB_pairs},
  {"pcall", _luaB_pcall},
  {"print", _luaB_print},
  {"rawequal", _luaB_rawequal},
  {"rawlen", _luaB_rawlen},
  {"rawget", _luaB_rawget},
  {"rawset", _luaB_rawset},
  {"select", _luaB_select},
  {"setmetatable", _luaB_setmetatable},
  {"tonumber", _luaB_tonumber},
  {"tostring", _luaB_tostring},
  {"xpcall", _luaB_xpcall},
  /* placeholders */

  {"vec", _luaB_vec},
  {"vec4", _luaB_vector4},
  {"vec3", _luaB_vector3},
  {"vec2", _luaB_vector2},
  {"vector4", _luaB_vector4},
  {"vector3", _luaB_vector3},
  {"vector2", _luaB_vector2},
  {"quat", _luaB_quat},
  {"dot", _luaB_dot},
  {"cross", _luaB_cross},
  {"inv", _luaB_inv},
  {"slerp", _luaB_slerp},
  {"norm", _luaB_norm},

  {"type", NULL},
  {"_G", NULL},
  {"_VERSION", NULL},
  {NULL, NULL}
};


_LUAMOD_API int _luaopen_base (_lua_State *L) {
  int i;
  /* open lib into global table */
  _lua_pushglobaltable(L);
  _luaL_setfuncs(L, _base_funcs, 0);
  /* set global _G */
  _lua_pushvalue(L, -1);
  _lua_setfield(L, -2, "_G");
  /* set global _VERSION */
  _lua_pushliteral(L, _LUA_VERSION);
  _lua_setfield(L, -2, "_VERSION");
  /* set function 'type' with proper upvalues */
  for (i = 0; i < _LUA_NUMTAGS; i++)  /* push all type names as upvalues */
    _lua_pushstring(L, _lua_typename(L, i));
  _lua_pushcclosure(L, _luaB_type, _LUA_NUMTAGS);
  _lua_setfield(L, -2, "type");
  return 1;
}

