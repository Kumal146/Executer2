/*
** $Id: lzio.c,v 1.36 2014/11/02 19:19:04 roberto Exp $
** Buffered streams
** See Copyright Notice in lua.h
*/

#define _lzio_c
#define _LUA_CORE

#include "_lprefix.h"


#include <string.h>

#include "_lua.h"

#include "_llimits.h"
#include "_lmem.h"
#include "_lstate.h"
#include "_lzio.h"


int _luaZ_fill (_ZIO *z) {
  size_t size;
  _lua_State *L = z->L;
  const char *buff;
  _lua_unlock(L);
  buff = z->reader(L, z->data, &size);
  _lua_lock(L);
  if (buff == NULL || size == 0)
    return _EOZ;
  z->n = size - 1;  /* discount char being returned */
  z->p = buff;
  return _cast_uchar(*(z->p++));
}


void _luaZ_init (_lua_State *L, _ZIO *z, _lua_Reader reader, void *data) {
  z->L = L;
  z->reader = reader;
  z->data = data;
  z->n = 0;
  z->p = NULL;
}


/* --------------------------------------------------------------- read --- */
size_t _luaZ_read (_ZIO *z, void *b, size_t n) {
  while (n) {
    size_t m;
    if (z->n == 0) {  /* no bytes in buffer? */
      if (_luaZ_fill(z) == _EOZ)  /* try to read more */
        return n;  /* no more input; return number of missing bytes */
      else {
        z->n++;  /* _luaZ_fill consumed first byte; put it back */
        z->p--;
      }
    }
    m = (n <= z->n) ? n : z->n;  /* min. between n and z->n */
    memcpy(b, z->p, m);
    z->n -= m;
    z->p += m;
    b = (char *)b + m;
    n -= m;
  }
  return 0;
}

/* ------------------------------------------------------------------------ */
char *_luaZ_openspace (_lua_State *L, _Mbuffer *buff, size_t n) {
  if (n > buff->buffsize) {
    if (n < _LUA_MINBUFFER) n = _LUA_MINBUFFER;
    _luaZ_resizebuffer(L, buff, n);
  }
  return buff->buffer;
}


