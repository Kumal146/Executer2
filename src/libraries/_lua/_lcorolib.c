/*
** $Id: lcorolib.c,v 1.9 2014/11/02 19:19:04 roberto Exp $
** Coroutine Library
** See Copyright Notice in lua.h
*/

#define _lcorolib_c
#define _LUA_LIB

#include "_lprefix.h"


#include <stdlib.h>

#include "_lua.h"

#include "_lauxlib.h"
#include "_lualib.h"


static _lua_State *_getco (_lua_State *L) {
  _lua_State *co = _lua_tothread(L, 1);
  _luaL_argcheck(L, co, 1, "thread expected");
  return co;
}


static int _auxresume (_lua_State *L, _lua_State *co, int narg) {
  int status;
  if (!_lua_checkstack(co, narg)) {
    _lua_pushliteral(L, "too many arguments to resume");
    return -1;  /* _error flag */
  }
  if (_lua_status(co) == _LUA_OK && _lua_gettop(co) == 0) {
    _lua_pushliteral(L, "cannot resume dead coroutine");
    return -1;  /* _error flag */
  }
  _lua_xmove(L, co, narg);
  status = _lua_resume(co, L, narg);
  if (status == _LUA_OK || status == _LUA_YIELD) {
    int nres = _lua_gettop(co);
    if (!_lua_checkstack(L, nres + 1)) {
      _lua_pop(co, nres);  /* remove results anyway */
      _lua_pushliteral(L, "too many results to resume");
      return -1;  /* _error flag */
    }
    _lua_xmove(co, L, nres);  /* move yielded values */
    return nres;
  }
  else {
    _lua_xmove(co, L, 1);  /* move _error message */
    return -1;  /* _error flag */
  }
}


static int _luaB_coresume (_lua_State *L) {
  _lua_State *co = _getco(L);
  int r;
  r = _auxresume(L, co, _lua_gettop(L) - 1);
  if (r < 0) {
    _lua_pushboolean(L, 0);
    _lua_insert(L, -2);
    return 2;  /* return false + _error message */
  }
  else {
    _lua_pushboolean(L, 1);
    _lua_insert(L, -(r + 1));
    return r + 1;  /* return true + '_resume' returns */
  }
}


static int _luaB_auxwrap (_lua_State *L) {
  _lua_State *co = _lua_tothread(L, _lua_upvalueindex(1));
  int r = _auxresume(L, co, _lua_gettop(L));
  if (r < 0) {
    if (_lua_isstring(L, -1)) {  /* _error object is a string? */
      _luaL_where(L, 1);  /* add extra info */
      _lua_insert(L, -2);
      _lua_concat(L, 2);
    }
    return _lua_error(L);  /* propagate _error */
  }
  return r;
}


static int _luaB_cocreate (_lua_State *L) {
  _lua_State *NL;
  _luaL_checktype(L, 1, _LUA_TFUNCTION);
  NL = _lua_newthread(L);
  _lua_pushvalue(L, 1);  /* move function to top */
  _lua_xmove(L, NL, 1);  /* move function from L to NL */
  return 1;
}


static int _luaB_cowrap (_lua_State *L) {
  _luaB_cocreate(L);
  _lua_pushcclosure(L, _luaB_auxwrap, 1);
  return 1;
}


static int _luaB_yield (_lua_State *L) {
  return _lua_yield(L, _lua_gettop(L));
}


static int _luaB_costatus (_lua_State *L) {
  _lua_State *co = _getco(L);
  if (L == co) _lua_pushliteral(L, "running");
  else {
    switch (_lua_status(co)) {
      case _LUA_YIELD:
        _lua_pushliteral(L, "suspended");
        break;
      case _LUA_OK: {
        _lua_Debug ar;
        if (_lua_getstack(co, 0, &ar) > 0)  /* does it have frames? */
          _lua_pushliteral(L, "normal");  /* it is running */
        else if (_lua_gettop(co) == 0)
            _lua_pushliteral(L, "dead");
        else
          _lua_pushliteral(L, "suspended");  /* initial state */
        break;
      }
      default:  /* some _error occurred */
        _lua_pushliteral(L, "dead");
        break;
    }
  }
  return 1;
}


static int _luaB_yieldable (_lua_State *L) {
  _lua_pushboolean(L, _lua_isyieldable(L));
  return 1;
}


static int _luaB_corunning (_lua_State *L) {
  int ismain = _lua_pushthread(L);
  _lua_pushboolean(L, ismain);
  return 2;
}


static const _luaL_Reg _co_funcs[] = {
  {"create", _luaB_cocreate},
  {"resume", _luaB_coresume},
  {"running", _luaB_corunning},
  {"status", _luaB_costatus},
  {"wrap", _luaB_cowrap},
  {"yield", _luaB_yield},
  {"isyieldable", _luaB_yieldable},
  {NULL, NULL}
};



_LUAMOD_API int _luaopen_coroutine (_lua_State *L) {
  _luaL_newlib(L, _co_funcs);
  return 1;
}

