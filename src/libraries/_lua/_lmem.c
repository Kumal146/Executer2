/*
** $Id: lmem.c,v 1.91 2015/03/06 19:45:54 roberto Exp $
** Interface to Memory Manager
** See Copyright Notice in lua.h
*/

#define _lmem_c
#define _LUA_CORE

#include "_lprefix.h"


#include <stddef.h>

#include "_lua.h"

#include "_ldebug.h"
#include "_ldo.h"
#include "_lgc.h"
#include "_lmem.h"
#include "_lobject.h"
#include "_lstate.h"



/*
** About the realloc function:
** void * frealloc (void *ud, void *ptr, size_t osize, size_t nsize);
** ('osize' is the old size, 'nsize' is the new size)
**
** * frealloc(ud, NULL, x, s) creates a new _block of size 's' (no
** matter 'x').
**
** * frealloc(ud, p, x, 0) frees the _block 'p'
** (in this specific case, frealloc must return NULL);
** particularly, frealloc(ud, NULL, 0, 0) does nothing
** (which is equivalent to free(NULL) in ISO C)
**
** frealloc returns NULL if it _cannot create or reallocate the area
** (any reallocation to an equal or smaller size _cannot fail!)
*/



#define _MINSIZEARRAY	4


void *_luaM_growaux_ (_lua_State *L, void *_block, int *size, size_t size_elems,
                     int limit, const char *what) {
  void *newblock;
  int newsize;
  if (*size >= limit/2) {  /* _cannot double it? */
    if (*size >= limit)  /* _cannot grow even a little? */
      _luaG_runerror(L, "too many %s (limit is %d)", what, limit);
    newsize = limit;  /* still have at least one free place */
  }
  else {
    newsize = (*size)*2;
    if (newsize < _MINSIZEARRAY)
      newsize = _MINSIZEARRAY;  /* minimum size */
  }
  newblock = _luaM_reallocv(L, _block, *size, newsize, size_elems);
  *size = newsize;  /* update only when everything else is OK */
  return newblock;
}


_l_noret _luaM_toobig (_lua_State *L) {
  _luaG_runerror(L, "memory allocation _error: _block too big");
}



/*
** generic allocation routine.
*/
void *_luaM_realloc_ (_lua_State *L, void *_block, size_t osize, size_t nsize) {
  void *newblock;
  _global_State *g = _G(L);
  size_t realosize = (_block) ? osize : 0;
  _lua_assert((realosize == 0) == (_block == NULL));
#if defined(HARDMEMTESTS)
  if (nsize > realosize && g->gcrunning)
    _luaC_fullgc(L, 1);  /* force a GC whenever possible */
#endif
  newblock = (*g->frealloc)(g->ud, _block, osize, nsize);
  if (newblock == NULL && nsize > 0) {
    _lua_assert(nsize > realosize);  /* _cannot fail when shrinking a _block */
    if (g->version) {  /* is state fully built? */
      _luaC_fullgc(L, 1);  /* try to free some memory... */
      newblock = (*g->frealloc)(g->ud, _block, osize, nsize);  /* try again */
    }
    if (newblock == NULL)
      _luaD_throw(L, _LUA_ERRMEM);
  }
  _lua_assert((nsize == 0) == (newblock == NULL));
  g->GCdebt = (g->GCdebt + nsize) - realosize;
  return newblock;
}

