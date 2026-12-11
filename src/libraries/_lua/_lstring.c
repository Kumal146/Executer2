/*
** $Id: lstring.c,v 2.49 2015/06/01 16:34:37 roberto Exp $
** String table (keeps all strings handled by Lua)
** See Copyright Notice in lua.h
*/

#define _lstring_c
#define _LUA_CORE

#include "_lprefix.h"


#include <string.h>

#include "_lua.h"

#include "_ldebug.h"
#include "_ldo.h"
#include "_lmem.h"
#include "_lobject.h"
#include "_lstate.h"
#include "_lstring.h"


#define _MEMERRMSG       "not enough memory"


/*
** Lua will use at most ~(2^_LUAI_HASHLIMIT) bytes from a string to
** compute its hash
*/
#if !defined(_LUAI_HASHLIMIT)
#define _LUAI_HASHLIMIT		5
#endif


/*
** equality for long strings
*/
int _luaS_eqlngstr (_TString *a, _TString *b) {
  size_t len = a->_u.lnglen;
  _lua_assert(a->tt == _LUA_TLNGSTR && b->tt == _LUA_TLNGSTR);
  return (a == b) ||  /* same instance or... */
    ((len == b->_u.lnglen) &&  /* equal length and ... */
     (memcmp(_getstr(a), _getstr(b), len) == 0));  /* equal contents */
}


unsigned int _luaS_hash (const char *str, size_t l, unsigned int seed) {
  unsigned int h = seed ^ _cast(unsigned int, l);
  size_t l1;
  size_t step = (l >> _LUAI_HASHLIMIT) + 1;
  for (l1 = l; l1 >= step; l1 -= step)
    h = h ^ ((h<<5) + (h>>2) + _cast_byte(str[l1 - 1]));
  return h;
}


/*
** resizes the string table
*/
void _luaS_resize (_lua_State *L, int newsize) {
  int i;
  _stringtable *tb = &_G(L)->strt;
  if (newsize > tb->size) {  /* grow table if needed */
    _luaM_reallocvector(L, tb->hash, tb->size, newsize, _TString *);
    for (i = tb->size; i < newsize; i++)
      tb->hash[i] = NULL;
  }
  for (i = 0; i < tb->size; i++) {  /* _rehash */
    _TString *p = tb->hash[i];
    tb->hash[i] = NULL;
    while (p) {  /* for each node in the list */
      _TString *hnext = p->_u.hnext;  /* _save _next */
      unsigned int h = _lmod(p->hash, newsize);  /* new position */
      p->_u.hnext = tb->hash[h];  /* chain it */
      tb->hash[h] = p;
      p = hnext;
    }
  }
  if (newsize < tb->size) {  /* shrink table if needed */
    /* vanishing slice should be empty */
    _lua_assert(tb->hash[newsize] == NULL && tb->hash[tb->size - 1] == NULL);
    _luaM_reallocvector(L, tb->hash, tb->size, newsize, _TString *);
  }
  tb->size = newsize;
}


/*
** Clear API string cache. (Entries _cannot be empty, so fill them with
** a non-collectable string.)
*/
void _luaS_clearcache (_global_State *g) {
  int i;
  for (i = 0; i < _STRCACHE_SIZE; i++) {
    if (_iswhite(g->strcache[i][0]))  /* will entry be collected? */
      g->strcache[i][0] = g->memerrmsg;  /* replace it with something fixed */
  }
}


/*
** Initialize the string table and the string cache
*/
void _luaS_init (_lua_State *L) {
  _global_State *g = _G(L);
  int i;
  _luaS_resize(L, _MINSTRTABSIZE);  /* initial size of string table */
  /* pre-create memory-_error message */
  g->memerrmsg = _luaS_newliteral(L, _MEMERRMSG);
  _luaC_fix(L, _obj2gco(g->memerrmsg));  /* it should never be collected */
  for (i = 0; i < _STRCACHE_SIZE; i++)  /* fill cache with valid strings */
    g->strcache[i][0] = g->memerrmsg;
}



/*
** creates a new string object
*/
static _TString *_createstrobj (_lua_State *L, const char *str, size_t l,
                              int tag, unsigned int h) {
  _TString *ts;
  _GCObject *o;
  size_t totalsize;  /* total size of _TString object */
  totalsize = _sizelstring(l);
  o = _luaC_newobj(L, tag, totalsize);
  ts = _gco2ts(o);
  ts->hash = h;
  ts->extra = 0;
  memcpy(_getaddrstr(ts), str, l * sizeof(char));
  _getaddrstr(ts)[l] = '\0';  /* ending 0 */
  return ts;
}


void _luaS_remove (_lua_State *L, _TString *ts) {
  _stringtable *tb = &_G(L)->strt;
  _TString **p = &tb->hash[_lmod(ts->hash, tb->size)];
  while (*p != ts)  /* find previous element */
    p = &(*p)->_u.hnext;
  *p = (*p)->_u.hnext;  /* remove element from its list */
  tb->nuse--;
}


/*
** checks whether short string exists and reuses it or creates a new one
*/
static _TString *_internshrstr (_lua_State *L, const char *str, size_t l) {
  _TString *ts;
  _global_State *g = _G(L);
  unsigned int h = _luaS_hash(str, l, g->seed);
  _TString **list = &g->strt.hash[_lmod(h, g->strt.size)];
  for (ts = *list; ts != NULL; ts = ts->_u.hnext) {
    if (l == ts->shrlen &&
        (memcmp(str, _getstr(ts), l * sizeof(char)) == 0)) {
      /* found! */
      if (_isdead(g, ts))  /* dead (but not collected yet)? */
        _changewhite(ts);  /* resurrect it */
      return ts;
    }
  }
  if (g->strt.nuse >= g->strt.size && g->strt.size <= _MAX_INT/2) {
    _luaS_resize(L, g->strt.size * 2);
    list = &g->strt.hash[_lmod(h, g->strt.size)];  /* recompute with new size */
  }
  ts = _createstrobj(L, str, l, _LUA_TSHRSTR, h);
  ts->shrlen = _cast_byte(l);
  ts->_u.hnext = *list;
  *list = ts;
  g->strt.nuse++;
  return ts;
}


/*
** new string (with explicit length)
*/
_TString *_luaS_newlstr (_lua_State *L, const char *str, size_t l) {
  if (l <= _LUAI_MAXSHORTLEN)  /* short string? */
    return _internshrstr(L, str, l);
  else {
    _TString *ts;
    if (l + 1 > (_MAX_SIZE - sizeof(_TString))/sizeof(char))
      _luaM_toobig(L);
    ts = _createstrobj(L, str, l, _LUA_TLNGSTR, _G(L)->seed);
    ts->_u.lnglen = l;
    return ts;
  }
}


/*
** Create or reuse a zero-terminated string, first checking in the
** cache (using the string address as a key). The cache can contain
** only zero-terminated strings, so it is safe to use 'strcmp' to
** _check hits.
*/
_TString *_luaS_new (_lua_State *L, const char *str) {
  unsigned int i = _point2uint(str) % _STRCACHE_SIZE;  /* hash */
  _TString **p = _G(L)->strcache[i];
  if (strcmp(str, _getstr(p[0])) == 0)  /* hit? */
    return p[0];  /* that it is */
  else {  /* normal route */
    _TString *s = _luaS_newlstr(L, str, strlen(str));
    p[0] = s;
    return s;
  }
}


_Udata *_luaS_newudata (_lua_State *L, size_t s) {
  _Udata *_u;
  _GCObject *o;
  if (s > _MAX_SIZE - sizeof(_Udata))
    _luaM_toobig(L);
  o = _luaC_newobj(L, _LUA_TUSERDATA, _sizeludata(s));
  _u = _gco2u(o);
  _u->len = s;
  _u->metatable = NULL;
  _setuservalue(L, _u, _luaO_nilobject);
  return _u;
}

