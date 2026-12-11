/*
** $Id: lmem.h,v 1.43 2014/12/19 17:26:14 roberto Exp $
** Interface to Memory Manager
** See Copyright Notice in lua.h
*/

#ifndef _lmem_h
#define _lmem_h


#include <stddef.h>

#include "_llimits.h"
#include "_lua.h"


/*
** This macro reallocs a vector 'b' from 'on' to 'n' elements, where
** each element has size 'e'. In case of arithmetic overflow of the
** product 'n'*'e', it raises an _error (calling '_luaM_toobig'). Because
** 'e' is always constant, it avoids the runtime division _MAX_SIZET/(e).
**
** (The macro is somewhat complex to avoid warnings:  The 'sizeof'
** comparison avoids a runtime comparison when overflow _cannot occur.
** The compiler should be able to optimize the real test by itself, but
** when it does it, it may give a warning about "comparison is always
** false due to limited range of data type"; the +1 tricks the compiler,
** avoiding this warning but also this optimization.)
*/
#define _luaM_reallocv(L,b,on,n,e) \
  (((sizeof(n) >= sizeof(size_t) && _cast(size_t, (n)) + 1 > _MAX_SIZET/(e)) \
      ? _luaM_toobig(L) : _cast_void(0)) , \
   _luaM_realloc_(L, (b), (on)*(e), (n)*(e)))

/*
** Arrays of chars do not need any test
*/
#define _luaM_reallocvchar(L,b,on,n)  \
    _cast(char *, _luaM_realloc_(L, (b), (on)*sizeof(char), (n)*sizeof(char)))

#define _luaM_freemem(L, b, s)	_luaM_realloc_(L, (b), (s), 0)
#define _luaM_free(L, b)		_luaM_realloc_(L, (b), sizeof(*(b)), 0)
#define _luaM_freearray(L, b, n)   _luaM_realloc_(L, (b), (n)*sizeof(*(b)), 0)

#define _luaM_malloc(L,s)	_luaM_realloc_(L, NULL, 0, (s))
#define _luaM_new(L,t)		_cast(t *, _luaM_malloc(L, sizeof(t)))
#define _luaM_newvector(L,n,t) \
		_cast(t *, _luaM_reallocv(L, NULL, 0, n, sizeof(t)))

#define _luaM_newobject(L,tag,s)	_luaM_realloc_(L, NULL, tag, (s))

#define _luaM_growvector(L,v,nelems,size,t,limit,e) \
          if ((nelems)+1 > (size)) \
            ((v)=_cast(t *, _luaM_growaux_(L,v,&(size),sizeof(t),limit,e)))

#define _luaM_reallocvector(L, v,oldn,n,t) \
   ((v)=_cast(t *, _luaM_reallocv(L, v, oldn, n, sizeof(t))))

_LUAI_FUNC _l_noret _luaM_toobig (_lua_State *L);

/* not to be called directly */
_LUAI_FUNC void *_luaM_realloc_ (_lua_State *L, void *_block, size_t oldsize,
                                                          size_t size);
_LUAI_FUNC void *_luaM_growaux_ (_lua_State *L, void *_block, int *size,
                               size_t size_elem, int limit,
                               const char *what);

#endif

