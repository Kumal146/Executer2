/*
** $Id: ltable.h,v 2.20 2014/09/04 18:15:29 roberto Exp $
** Lua tables (hash)
** See Copyright Notice in lua.h
*/

#ifndef _ltable_h
#define _ltable_h

#include "_lobject.h"


#define _gnode(t,i)	(&(t)->node[i])
#define _gval(n)		(&(n)->i_val)
#define _gnext(n)	((n)->i_key.nk._next)


/* 'const' to avoid wrong writings that can mess up _field '_next' */ 
#define _gkey(n)		_cast(const _TValue*, (&(n)->i_key.tvk))

#define _wgkey(n)		(&(n)->i_key.nk)

#define _invalidateTMcache(t)	((t)->flags = 0)


/* returns the key, given the value of a table entry */
#define _keyfromval(v) \
  (_gkey(_cast(_Node *, _cast(char *, (v)) - offsetof(_Node, i_val))))


_LUAI_FUNC const _TValue *_luaH_getint (_Table *t, _lua_Integer key);
_LUAI_FUNC void _luaH_setint (_lua_State *L, _Table *t, _lua_Integer key,
                                                    _TValue *value);
_LUAI_FUNC const _TValue *_luaH_getstr (_Table *t, _TString *key);
_LUAI_FUNC const _TValue *_luaH_get (_Table *t, const _TValue *key);
_LUAI_FUNC _TValue *_luaH_newkey (_lua_State *L, _Table *t, const _TValue *key);
_LUAI_FUNC _TValue *_luaH_set (_lua_State *L, _Table *t, const _TValue *key);
_LUAI_FUNC _Table *_luaH_new (_lua_State *L);
_LUAI_FUNC void _luaH_resize (_lua_State *L, _Table *t, unsigned int nasize,
                                                    unsigned int nhsize);
_LUAI_FUNC void _luaH_resizearray (_lua_State *L, _Table *t, unsigned int nasize);
_LUAI_FUNC void _luaH_free (_lua_State *L, _Table *t);
_LUAI_FUNC int _luaH_next (_lua_State *L, _Table *t, _StkId key);
_LUAI_FUNC int _luaH_getn (_Table *t);
#if defined(GRIT_POWER_TTYPE)
_LUAI_FUNC int _luaH_type (const _Table *t);
#endif


#if defined(LUA_DEBUG)
_LUAI_FUNC _Node *_luaH_mainposition (const _Table *t, const _TValue *key);
_LUAI_FUNC int _luaH_isdummy (_Node *n);
#endif


#endif
