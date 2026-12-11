/*
** $Id: ltablib.c,v 1.80 2015/01/13 16:27:29 roberto Exp $
** Library for _Table Manipulation
** See Copyright Notice in lua.h
*/

#define _ltablib_c
#define _LUA_LIB

#include "_lprefix.h"


#include <limits.h>
#include <stddef.h>

#include "_lua.h"

#include "_lauxlib.h"
#include "_lualib.h"



/*
** Structure with table-access functions
*/
typedef struct {
  int (*geti) (_lua_State *L, int idx, _lua_Integer n);
  void (*seti) (_lua_State *L, int idx, _lua_Integer n);
} _TabA;


/*
** Check that 'arg' has a table and set access functions in 'ta' to raw
** or non-raw according to the presence of corresponding metamethods.
*/
static void _checktab (_lua_State *L, int arg, _TabA *ta) {
  ta->geti = NULL; ta->seti = NULL;
  if (_lua_getmetatable(L, arg)) {
    _lua_pushliteral(L, "__index");  /* 'index' metamethod */
    if (_lua_rawget(L, -2) != _LUA_TNIL)
      ta->geti = _lua_geti;
    _lua_pushliteral(L, "__newindex");  /* 'newindex' metamethod */
    if (_lua_rawget(L, -3) != _LUA_TNIL)
      ta->seti = _lua_seti;
    _lua_pop(L, 3);  /* pop metatable plus both metamethods */
  }
  if (ta->geti == NULL || ta->seti == NULL) {
    _luaL_checktype(L, arg, _LUA_TTABLE);  /* must be table for raw methods */
    if (ta->geti == NULL) ta->geti = _lua_rawgeti;
    if (ta->seti == NULL) ta->seti = _lua_rawseti;
  }
}


#define _aux_getn(L,n,ta)	(_checktab(L, n, ta), _luaL_len(L, n))


#if defined(_LUA_COMPAT_MAXN)
static int _maxn (_lua_State *L) {
  _lua_Number max = 0;
  luaL_checktype(L, 1, _LUA_TTABLE);
  lua_pushnil(L);  /* first key */
  while (lua_next(L, 1)) {
    _lua_pop(L, 1);  /* remove value */
    if (lua_type(L, -1) == _LUA_TNUMBER) {
      _lua_Number v = _lua_tonumber(L, -1);
      if (v > max) max = v;
    }
  }
  lua_pushnumber(L, max);
  return 1;
}
#endif


static int _tinsert (_lua_State *L) {
  _TabA ta;
  _lua_Integer e = _aux_getn(L, 1, &ta) + 1;  /* first empty element */
  _lua_Integer pos;  /* where to insert new element */
  switch (_lua_gettop(L)) {
    case 2: {  /* called with only 2 arguments */
      pos = e;  /* insert new element at the end */
      break;
    }
    case 3: {
      _lua_Integer i;
      pos = _luaL_checkinteger(L, 2);  /* 2nd argument is the position */
      _luaL_argcheck(L, 1 <= pos && pos <= e, 2, "position out of bounds");
      for (i = e; i > pos; i--) {  /* move up elements */
        (*ta.geti)(L, 1, i - 1);
        (*ta.seti)(L, 1, i);  /* t[i] = t[i - 1] */
      }
      break;
    }
    default: {
      return _luaL_error(L, "wrong number of arguments to 'insert'");
    }
  }
  (*ta.seti)(L, 1, pos);  /* t[pos] = v */
  return 0;
}


static int _tremove (_lua_State *L) {
  _TabA ta;
  _lua_Integer size = _aux_getn(L, 1, &ta);
  _lua_Integer pos = _luaL_optinteger(L, 2, size);
  if (pos != size)  /* validate 'pos' if given */
    _luaL_argcheck(L, 1 <= pos && pos <= size + 1, 1, "position out of bounds");
  (*ta.geti)(L, 1, pos);  /* result = t[pos] */
  for ( ; pos < size; pos++) {
    (*ta.geti)(L, 1, pos + 1);
    (*ta.seti)(L, 1, pos);  /* t[pos] = t[pos + 1] */
  }
  _lua_pushnil(L);
  (*ta.seti)(L, 1, pos);  /* t[pos] = nil */
  return 1;
}


static int _tmove (_lua_State *L) {
  _TabA ta;
  _lua_Integer f = _luaL_checkinteger(L, 2);
  _lua_Integer e = _luaL_checkinteger(L, 3);
  _lua_Integer t = _luaL_checkinteger(L, 4);
  int tt = !_lua_isnoneornil(L, 5) ? 5 : 1;  /* destination table */
  if (e >= f) {  /* otherwise, nothing to move */
    _lua_Integer n, i;
    ta.geti = (_luaL_getmetafield(L, 1, "__index") == _LUA_TNIL)
      ? (_luaL_checktype(L, 1, _LUA_TTABLE), _lua_rawgeti)
      : _lua_geti;
    ta.seti = (_luaL_getmetafield(L, tt, "__newindex") == _LUA_TNIL)
      ? (_luaL_checktype(L, tt, _LUA_TTABLE), _lua_rawseti)
      : _lua_seti;
    _luaL_argcheck(L, f > 0 || e < _LUA_MAXINTEGER + f, 3,
                  "too many elements to move");
    n = e - f + 1;  /* number of elements to move */
    _luaL_argcheck(L, t <= _LUA_MAXINTEGER - n + 1, 4,
                  "destination wrap around");
    if (t > f) {
      for (i = n - 1; i >= 0; i--) {
        (*ta.geti)(L, 1, f + i);
        (*ta.seti)(L, tt, t + i);
      }
    }
    else {
      for (i = 0; i < n; i++) {
        (*ta.geti)(L, 1, f + i);
        (*ta.seti)(L, tt, t + i);
      }
    }
  }
  _lua_pushvalue(L, tt);  /* return "to table" */
  return 1;
}


static void _addfield (_lua_State *L, _luaL_Buffer *b, _TabA *ta, _lua_Integer i) {
  (*ta->geti)(L, 1, i);
  if (!_lua_isstring(L, -1))
    _luaL_error(L, "invalid value (%s) at index %d in table for 'concat'",
                  _luaL_typename(L, -1), i);
  _luaL_addvalue(b);
}


static int _tconcat (_lua_State *L) {
  _TabA ta;
  _luaL_Buffer b;
  size_t lsep;
  _lua_Integer i, last;
  const char *sep = _luaL_optlstring(L, 2, "", &lsep);
  _checktab(L, 1, &ta);
  i = _luaL_optinteger(L, 3, 1);
  last = _luaL_opt(L, _luaL_checkinteger, 4, _luaL_len(L, 1));
  _luaL_buffinit(L, &b);
  for (; i < last; i++) {
    _addfield(L, &b, &ta, i);
    _luaL_addlstring(&b, sep, lsep);
  }
  if (i == last)  /* add last value (if interval was not empty) */
    _addfield(L, &b, &ta, i);
  _luaL_pushresult(&b);
  return 1;
}


/*
** {======================================================
** Pack/_unpack
** =======================================================
*/

static int _pack (_lua_State *L) {
  int i;
  int n = _lua_gettop(L);  /* number of elements to _pack */
  _lua_createtable(L, n, 1);  /* create result table */
  _lua_insert(L, 1);  /* put it at index 1 */
  for (i = n; i >= 1; i--)  /* assign elements */
    _lua_rawseti(L, 1, i);
  _lua_pushinteger(L, n);
  _lua_setfield(L, 1, "n");  /* t.n = number of elements */
  return 1;  /* return table */
}


static int _unpack (_lua_State *L) {
	  if (_lua_gettop(L)==1 && _lua_isvector2(L,1)) {
    float x, y; _lua_checkvector2(L, 1, &x, &y);
    _lua_pushnumber(L,x);
    _lua_pushnumber(L,y);
    return 2;
  } else if (_lua_gettop(L)==1 && _lua_isvector3(L,1)) {
    float x, y, z; _lua_checkvector3(L, 1, &x, &y, &z);
    _lua_pushnumber(L,x);
    _lua_pushnumber(L,y);
    _lua_pushnumber(L,z);
    return 3;
  } else if (_lua_gettop(L)==1 && _lua_isvector4(L,1)) {
    float x, y, z, w; _lua_checkvector4(L, 1, &x, &y, &z, &w);
    _lua_pushnumber(L,x);
    _lua_pushnumber(L,y);
    _lua_pushnumber(L,z);
    _lua_pushnumber(L,w);
    return 4;
  } else if (_lua_gettop(L)==1 && _lua_isquat(L,1)) {
    float w, x, y, z; _lua_checkquat(L, 1, &w, &x, &y, &z);
    _lua_pushnumber(L,w);
    _lua_pushnumber(L,x);
    _lua_pushnumber(L,y);
    _lua_pushnumber(L,z);
    return 4;
  } else {
  _TabA ta;
  _lua_Integer i, e;
  _lua_Unsigned n;
  _checktab(L, 1, &ta);
  i = _luaL_optinteger(L, 2, 1);
  e = _luaL_opt(L, _luaL_checkinteger, 3, _luaL_len(L, 1));
  if (i > e) return 0;  /* empty range */
  n = (_lua_Unsigned)e - i;  /* number of elements minus 1 (avoid overflows) */
  if (n >= (unsigned int)INT_MAX  || !_lua_checkstack(L, (int)(++n)))
    return _luaL_error(L, "too many results to _unpack");
  do {  /* must have at least one element */
    (*ta.geti)(L, 1, i);  /* push arg[i..e] */
  } while (i++ < e); 

  return (int)n;
  }
}

/* }====================================================== */



/*
** {======================================================
** Quicksort
** (based on 'Algorithms in MODULA-3', Robert Sedgewick;
**  Addison-Wesley, 1993.)
** =======================================================
*/


static void _set2 (_lua_State *L, _TabA *ta, int i, int j) {
  (*ta->seti)(L, 1, i);
  (*ta->seti)(L, 1, j);
}

static int _sort_comp (_lua_State *L, int a, int b) {
  if (!_lua_isnil(L, 2)) {  /* function? */
    int res;
    _lua_pushvalue(L, 2);
    _lua_pushvalue(L, a-1);  /* -1 to compensate function */
    _lua_pushvalue(L, b-2);  /* -2 to compensate function and 'a' */
    _lua_call(L, 2, 1);
    res = _lua_toboolean(L, -1);
    _lua_pop(L, 1);
    return res;
  }
  else  /* a < b? */
    return _lua_compare(L, a, b, _LUA_OPLT);
}

static void _auxsort (_lua_State *L, _TabA *ta, int l, int _u) {
  while (l < _u) {  /* for tail recursion */
    int i, j;
    /* _sort elements a[l], a[(l+_u)/2] and a[_u] */
    (*ta->geti)(L, 1, l);
    (*ta->geti)(L, 1, _u);
    if (_sort_comp(L, -1, -2))  /* a[_u] < a[l]? */
      _set2(L, ta, l, _u);  /* swap a[l] - a[_u] */
    else
      _lua_pop(L, 2);
    if (_u-l == 1) break;  /* only 2 elements */
    i = (l+_u)/2;
    (*ta->geti)(L, 1, i);
    (*ta->geti)(L, 1, l);
    if (_sort_comp(L, -2, -1))  /* a[i]<a[l]? */
      _set2(L, ta, i, l);
    else {
      _lua_pop(L, 1);  /* remove a[l] */
      (*ta->geti)(L, 1, _u);
      if (_sort_comp(L, -1, -2))  /* a[_u]<a[i]? */
        _set2(L, ta, i, _u);
      else
        _lua_pop(L, 2);
    }
    if (_u-l == 2) break;  /* only 3 elements */
    (*ta->geti)(L, 1, i);  /* Pivot */
    _lua_pushvalue(L, -1);
    (*ta->geti)(L, 1, _u-1);
    _set2(L, ta, i, _u-1);
    /* a[l] <= P == a[_u-1] <= a[_u], only need to _sort from l+1 to _u-2 */
    i = l; j = _u-1;
    for (;;) {  /* invariant: a[l..i] <= P <= a[j.._u] */
      /* repeat ++i until a[i] >= P */
      while ((*ta->geti)(L, 1, ++i), _sort_comp(L, -1, -2)) {
        if (i>=_u) _luaL_error(L, "invalid order function for sorting");
        _lua_pop(L, 1);  /* remove a[i] */
      }
      /* repeat --j until a[j] <= P */
      while ((*ta->geti)(L, 1, --j), _sort_comp(L, -3, -1)) {
        if (j<=l) _luaL_error(L, "invalid order function for sorting");
        _lua_pop(L, 1);  /* remove a[j] */
      }
      if (j<i) {
        _lua_pop(L, 3);  /* pop pivot, a[i], a[j] */
        break;
      }
      _set2(L, ta, i, j);
    }
    (*ta->geti)(L, 1, _u-1);
    (*ta->geti)(L, 1, i);
    _set2(L, ta, _u-1, i);  /* swap pivot (a[_u-1]) with a[i] */
    /* a[l..i-1] <= a[i] == P <= a[i+1.._u] */
    /* adjust so that smaller half is in [j..i] and larger one in [l.._u] */
    if (i-l < _u-i) {
      j=l; i=i-1; l=i+2;
    }
    else {
      j=i+1; i=_u; _u=j-2;
    }
    _auxsort(L, ta, j, i);  /* call recursively the smaller one */
  }  /* repeat the routine for the larger one */
}

static int _sort (_lua_State *L) {
  _TabA ta;
  int n = (int)_aux_getn(L, 1, &ta);
  _luaL_checkstack(L, 50, "");  /* assume array is smaller than 2^50 */
  if (!_lua_isnoneornil(L, 2))  /* is there a 2nd argument? */
    _luaL_checktype(L, 2, _LUA_TFUNCTION);
  _lua_settop(L, 2);  /* make sure there are two arguments */
  _auxsort(L, &ta, 1, n);
  return 0;
}

/* }====================================================== */


static const _luaL_Reg _tab_funcs[] = {
  {"concat", _tconcat},
#if defined(_LUA_COMPAT_MAXN)
  {"maxn", _maxn},
#endif
  {"insert", _tinsert},
  {"pack", _pack},
  {"unpack", _unpack},
  {"remove", _tremove},
  {"move", _tmove},
  {"sort", _sort},
  {NULL, NULL}
};


_LUAMOD_API int _luaopen_table (_lua_State *L) {
  _luaL_newlib(L, _tab_funcs);
#if defined(_LUA_COMPAT_UNPACK)
  /* _G._unpack = table._unpack */
  lua_getfield(L, -1, "_unpack");
  lua_setglobal(L, "_unpack");
#endif
  return 1;
}

