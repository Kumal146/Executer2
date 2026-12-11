/*
** $Id: lbitlib.c,v 1.28 2014/11/02 19:19:04 roberto Exp $
** Standard library for bitwise operations
** See Copyright Notice in lua.h
*/

#define _lbitlib_c
#define _LUA_LIB

#include "_lprefix.h"


#include "_lua.h"

#include "_lauxlib.h"
#include "_lualib.h"


#if defined(_LUA_COMPAT_BITLIB)		/* { */


/* number of bits to consider in a number */
#if !defined(_LUA_NBITS)
#define _LUA_NBITS	32
#endif


/*
** a _lua_Unsigned with its first _LUA_NBITS bits equal to 1. (Shift must
** be made in two parts to avoid problems when _LUA_NBITS is equal to the
** number of bits in a _lua_Unsigned.)
*/
#define _ALLONES		(~(((~(_lua_Unsigned)0) << (_LUA_NBITS - 1)) << 1))


/* macro to _trim extra bits */
#define _trim(x)		((x) & _ALLONES)


/* builds a number with 'n' ones (1 <= n <= _LUA_NBITS) */
#define _mask(n)		(~((_ALLONES << 1) << ((n) - 1)))



static _lua_Unsigned _andaux (_lua_State *L) {
  int i, n = lua_gettop(L);
  _lua_Unsigned r = ~(_lua_Unsigned)0;
  for (i = 1; i <= n; i++)
    r &= _luaL_checkunsigned(L, i);
  return _trim(r);
}


static int _b_and (_lua_State *L) {
  _lua_Unsigned r = _andaux(L);
  _lua_pushunsigned(L, r);
  return 1;
}


static int _b_test (_lua_State *L) {
  _lua_Unsigned r = _andaux(L);
  lua_pushboolean(L, r != 0);
  return 1;
}


static int _b_or (_lua_State *L) {
  int i, n = lua_gettop(L);
  _lua_Unsigned r = 0;
  for (i = 1; i <= n; i++)
    r |= _luaL_checkunsigned(L, i);
  _lua_pushunsigned(L, _trim(r));
  return 1;
}


static int _b_xor (_lua_State *L) {
  int i, n = lua_gettop(L);
  _lua_Unsigned r = 0;
  for (i = 1; i <= n; i++)
    r ^= _luaL_checkunsigned(L, i);
  _lua_pushunsigned(L, _trim(r));
  return 1;
}


static int _b_not (_lua_State *L) {
  _lua_Unsigned r = ~_luaL_checkunsigned(L, 1);
  _lua_pushunsigned(L, _trim(r));
  return 1;
}


static int _b_shift (_lua_State *L, _lua_Unsigned r, _lua_Integer i) {
  if (i < 0) {  /* shift right? */
    i = -i;
    r = _trim(r);
    if (i >= _LUA_NBITS) r = 0;
    else r >>= i;
  }
  else {  /* shift left */
    if (i >= _LUA_NBITS) r = 0;
    else r <<= i;
    r = _trim(r);
  }
  _lua_pushunsigned(L, r);
  return 1;
}


static int _b_lshift (_lua_State *L) {
  return _b_shift(L, _luaL_checkunsigned(L, 1), luaL_checkinteger(L, 2));
}


static int _b_rshift (_lua_State *L) {
  return _b_shift(L, _luaL_checkunsigned(L, 1), -luaL_checkinteger(L, 2));
}


static int _b_arshift (_lua_State *L) {
  _lua_Unsigned r = _luaL_checkunsigned(L, 1);
  _lua_Integer i = luaL_checkinteger(L, 2);
  if (i < 0 || !(r & ((_lua_Unsigned)1 << (_LUA_NBITS - 1))))
    return _b_shift(L, r, -i);
  else {  /* arithmetic shift for 'negative' number */
    if (i >= _LUA_NBITS) r = _ALLONES;
    else
      r = _trim((r >> i) | ~(_trim(~(_lua_Unsigned)0) >> i));  /* add signal bit */
    _lua_pushunsigned(L, r);
    return 1;
  }
}


static int _b_rot (_lua_State *L, _lua_Integer d) {
  _lua_Unsigned r = _luaL_checkunsigned(L, 1);
  int i = d & (_LUA_NBITS - 1);  /* i = d % _NBITS */
  r = _trim(r);
  if (i != 0)  /* avoid undefined shift of _LUA_NBITS when i == 0 */
    r = (r << i) | (r >> (_LUA_NBITS - i));
  _lua_pushunsigned(L, _trim(r));
  return 1;
}


static int _b_lrot (_lua_State *L) {
  return _b_rot(L, luaL_checkinteger(L, 2));
}


static int _b_rrot (_lua_State *L) {
  return _b_rot(L, -luaL_checkinteger(L, 2));
}


/*
** get _field and width arguments for _field-manipulation functions,
** checking whether they are valid.
** ('luaL_error' called without 'return' to avoid later warnings about
** 'width' being used uninitialized.)
*/
static int _fieldargs (_lua_State *L, int farg, int *width) {
  _lua_Integer f = luaL_checkinteger(L, farg);
  _lua_Integer w = luaL_optinteger(L, farg + 1, 1);
  _luaL_argcheck(L, 0 <= f, farg, "_field cannot be negative");
  _luaL_argcheck(L, 0 < w, farg + 1, "width must be positive");
  if (f + w > _LUA_NBITS)
    luaL_error(L, "trying to access non-existent bits");
  *width = (int)w;
  return (int)f;
}


static int _b_extract (_lua_State *L) {
  int w;
  _lua_Unsigned r = _trim(_luaL_checkunsigned(L, 1));
  int f = _fieldargs(L, 2, &w);
  r = (r >> f) & _mask(w);
  _lua_pushunsigned(L, r);
  return 1;
}


static int _b_replace (_lua_State *L) {
  int w;
  _lua_Unsigned r = _trim(_luaL_checkunsigned(L, 1));
  _lua_Unsigned v = _luaL_checkunsigned(L, 2);
  int f = _fieldargs(L, 3, &w);
  int m = _mask(w);
  v &= m;  /* erase bits outside given width */
  r = (r & ~(m << f)) | (v << f);
  _lua_pushunsigned(L, r);
  return 1;
}


static const _luaL_Reg _bitlib[] = {
  {"arshift", _b_arshift},
  {"band", _b_and},
  {"bnot", _b_not},
  {"bor", _b_or},
  {"bxor", _b_xor},
  {"btest", _b_test},
  {"extract", _b_extract},
  {"lrotate", _b_lrot},
  {"lshift", _b_lshift},
  {"replace", _b_replace},
  {"rrotate", _b_rrot},
  {"rshift", _b_rshift},
  {NULL, NULL}
};



_LUAMOD_API int _luaopen_bit32 (_lua_State *L) {
  _luaL_newlib(L, _bitlib);
  return 1;
}


#else					/* }{ */


_LUAMOD_API int _luaopen_bit32 (_lua_State *L) {
  return _luaL_error(L, "library 'bit32' has been deprecated");
}

#endif					/* } */
