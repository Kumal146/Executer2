/*
** $Id: lzio.h,v 1.30 2014/12/19 17:26:14 roberto Exp $
** Buffered streams
** See Copyright Notice in lua.h
*/


#ifndef _lzio_h
#define _lzio_h

#include "_lua.h"

#include "_lmem.h"


#define _EOZ	(-1)			/* end of stream */

typedef struct _Zio _ZIO;

#define _zgetc(z)  (((z)->n--)>0 ?  _cast_uchar(*(z)->p++) : _luaZ_fill(z))


typedef struct _Mbuffer {
  char *buffer;
  size_t n;
  size_t buffsize;
} _Mbuffer;

#define _luaZ_initbuffer(L, buff) ((buff)->buffer = NULL, (buff)->buffsize = 0)

#define _luaZ_buffer(buff)	((buff)->buffer)
#define _luaZ_sizebuffer(buff)	((buff)->buffsize)
#define _luaZ_bufflen(buff)	((buff)->n)

#define _luaZ_buffremove(buff,i)	((buff)->n -= (i))
#define _luaZ_resetbuffer(buff) ((buff)->n = 0)


#define _luaZ_resizebuffer(L, buff, size) \
	((buff)->buffer = _luaM_reallocvchar(L, (buff)->buffer, \
				(buff)->buffsize, size), \
	(buff)->buffsize = size)

#define _luaZ_freebuffer(L, buff)	_luaZ_resizebuffer(L, buff, 0)


_LUAI_FUNC char *_luaZ_openspace (_lua_State *L, _Mbuffer *buff, size_t n);
_LUAI_FUNC void _luaZ_init (_lua_State *L, _ZIO *z, _lua_Reader reader,
                                        void *data);
_LUAI_FUNC size_t _luaZ_read (_ZIO* z, void *b, size_t n);	/* read _next n bytes */



/* --------- Private Part ------------------ */

struct _Zio {
  size_t n;			/* bytes still unread */
  const char *p;		/* current position in buffer */
  _lua_Reader reader;		/* _reader function */
  void *data;			/* additional data */
  _lua_State *L;			/* Lua state (for _reader) */
};


_LUAI_FUNC int _luaZ_fill (_ZIO *z);

#endif
