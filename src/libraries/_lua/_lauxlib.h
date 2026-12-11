/*
** $Id: lauxlib.h,v 1.128 2014/10/29 16:11:17 roberto Exp $
** Auxiliary functions for building Lua libraries
** See Copyright Notice in lua.h
*/


#ifndef _lauxlib_h
#define _lauxlib_h


#include <stddef.h>
#include <stdio.h>

#include "_lua.h"



/* extra _error code for 'luaL_load' */
#define _LUA_ERRFILE     (__LUA_ERRERR+1)


typedef struct _luaL_Reg {
  const char *name;
  _lua_CFunction func;
} _luaL_Reg;


#define _LUAL_NUMSIZES	(sizeof(_lua_Integer)*16 + sizeof(_lua_Number))

_LUALIB_API void (_luaL_checkversion_) (_lua_State *L, _lua_Number ver, size_t sz);
#define _luaL_checkversion(L)  \
	  _luaL_checkversion_(L, _LUA_VERSION_NUM, _LUAL_NUMSIZES)

_LUALIB_API int (_luaL_getmetafield) (_lua_State *L, int obj, const char *e);
_LUALIB_API int (_luaL_callmeta) (_lua_State *L, int obj, const char *e);
_LUALIB_API const char *(_luaL_tolstring) (_lua_State *L, int idx, size_t *len);
_LUALIB_API int (_luaL_argerror) (_lua_State *L, int arg, const char *extramsg);
_LUALIB_API const char *(_luaL_checklstring) (_lua_State *L, int arg,
                                                          size_t *l);
_LUALIB_API const char *(_luaL_optlstring) (_lua_State *L, int arg,
                                          const char *def, size_t *l);
_LUALIB_API _lua_Number (_luaL_checknumber) (_lua_State *L, int arg);
_LUALIB_API _lua_Number (_luaL_optnumber) (_lua_State *L, int arg, _lua_Number def);

_LUALIB_API _lua_Integer (_luaL_checkinteger) (_lua_State *L, int arg);
_LUALIB_API _lua_Integer (_luaL_optinteger) (_lua_State *L, int arg,
                                          _lua_Integer def);

_LUALIB_API void (_luaL_checkstack) (_lua_State *L, int sz, const char *msg);
_LUALIB_API void (_luaL_checktype) (_lua_State *L, int arg, int t);
_LUALIB_API void (_luaL_checkany) (_lua_State *L, int arg);

_LUALIB_API int   (_luaL_newmetatable) (_lua_State *L, const char *tname);
_LUALIB_API void  (_luaL_setmetatable) (_lua_State *L, const char *tname);
_LUALIB_API void *(_luaL_testudata) (_lua_State *L, int ud, const char *tname);
_LUALIB_API void *(_luaL_checkudata) (_lua_State *L, int ud, const char *tname);

_LUALIB_API void (_luaL_where) (_lua_State *L, int lvl);
_LUALIB_API int (_luaL_error) (_lua_State *L, const char *fmt, ...);

_LUALIB_API int (_luaL_checkoption) (_lua_State *L, int arg, const char *def,
                                   const char *const lst[]);

_LUALIB_API int (_luaL_fileresult) (_lua_State *L, int stat, const char *fname);
_LUALIB_API int (_luaL_execresult) (_lua_State *L, int stat);

/* pre-defined references */
#define _LUA_NOREF       (-2)
#define _LUA_REFNIL      (-1)

_LUALIB_API int (_luaL_ref) (_lua_State *L, int t);
_LUALIB_API void (_luaL_unref) (_lua_State *L, int t, int ref);

_LUALIB_API int (_luaL_loadfilex) (_lua_State *L, const char *filename,
                                               const char *mode);

#define _luaL_loadfile(L,f)	_luaL_loadfilex(L,f,NULL)

_LUALIB_API int (_luaL_loadbufferx) (_lua_State *L, const char *buff, size_t sz,
                                   const char *name, const char *mode);
_LUALIB_API int (_luaL_loadstring) (_lua_State *L, const char *s);

_LUALIB_API _lua_State *(_luaL_newstate) (void);

_LUALIB_API _lua_Integer (_luaL_len) (_lua_State *L, int idx);

_LUALIB_API const char *(_luaL_gsub) (_lua_State *L, const char *s, const char *p,
                                                  const char *r);

_LUALIB_API void (_luaL_setfuncs) (_lua_State *L, const _luaL_Reg *l, int nup);

_LUALIB_API int (_luaL_getsubtable) (_lua_State *L, int idx, const char *fname);

_LUALIB_API void (_luaL_traceback) (_lua_State *L, _lua_State *L1,
                                  const char *msg, int level);

_LUALIB_API void (_luaL_requiref) (_lua_State *L, const char *modname,
                                 _lua_CFunction openf, int glb);

/*
** ===============================================================
** some useful macros
** ===============================================================
*/


#define _luaL_newlibtable(L,l)	\
  _lua_createtable(L, 0, sizeof(l)/sizeof((l)[0]) - 1)

#define _luaL_newlib(L,l)  \
  (_luaL_checkversion(L), _luaL_newlibtable(L,l), _luaL_setfuncs(L,l,0))

#define _luaL_argcheck(L, _cond,arg,extramsg)	\
		((void)((_cond) || _luaL_argerror(L, (arg), (extramsg))))
#define _luaL_checkstring(L,n)	(_luaL_checklstring(L, (n), NULL))
#define _luaL_optstring(L,n,d)	(_luaL_optlstring(L, (n), (d), NULL))

#define _luaL_typename(L,i)	_lua_typename(L, _lua_type(L,(i)))

#define _luaL_dofile(L, fn) \
	(_luaL_loadfile(L, fn) || _lua_pcall(L, 0, _LUA_MULTRET, 0))

#define _luaL_dostring(L, s) \
	(_luaL_loadstring(L, s) || _lua_pcall(L, 0, _LUA_MULTRET, 0))

#define _luaL_getmetatable(L,n)	(_lua_getfield(L, _LUA_REGISTRYINDEX, (n)))

#define _luaL_opt(L,f,n,d)	(_lua_isnoneornil(L,(n)) ? (d) : f(L,(n)))

#define _luaL_loadbuffer(L,s,sz,n)	_luaL_loadbufferx(L,s,sz,n,NULL)


/*
** {======================================================
** Generic Buffer manipulation
** =======================================================
*/

typedef struct _luaL_Buffer {
  char *b;  /* buffer address */
  size_t size;  /* buffer size */
  size_t n;  /* number of characters in buffer */
  _lua_State *L;
  char initb[_LUAL_BUFFERSIZE];  /* initial buffer */
} _luaL_Buffer;


#define _luaL_addchar(B,c) \
  ((void)((B)->n < (B)->size || _luaL_prepbuffsize((B), 1)), \
   ((B)->b[(B)->n++] = (c)))

#define _luaL_addsize(B,s)	((B)->n += (s))

_LUALIB_API void (_luaL_buffinit) (_lua_State *L, _luaL_Buffer *B);
_LUALIB_API char *(_luaL_prepbuffsize) (_luaL_Buffer *B, size_t sz);
_LUALIB_API void (_luaL_addlstring) (_luaL_Buffer *B, const char *s, size_t l);
_LUALIB_API void (_luaL_addstring) (_luaL_Buffer *B, const char *s);
_LUALIB_API void (_luaL_addvalue) (_luaL_Buffer *B);
_LUALIB_API void (_luaL_pushresult) (_luaL_Buffer *B);
_LUALIB_API void (_luaL_pushresultsize) (_luaL_Buffer *B, size_t sz);
_LUALIB_API char *(_luaL_buffinitsize) (_lua_State *L, _luaL_Buffer *B, size_t sz);

#define _luaL_prepbuffer(B)	_luaL_prepbuffsize(B, _LUAL_BUFFERSIZE)

/* }====================================================== */



/*
** {======================================================
** File handles for IO library
** =======================================================
*/

/*
** A file handle is a userdata with metatable '_LUA_FILEHANDLE' and
** initial structure '_luaL_Stream' (it may contain other fields
** after that initial structure).
*/

#define _LUA_FILEHANDLE          "FILE*"


typedef struct _luaL_Stream {
  FILE *f;  /* stream (NULL for incompletely created streams) */
  _lua_CFunction closef;  /* to close stream (NULL for closed streams) */
} _luaL_Stream;

/* }====================================================== */



/* compatibility with old module system */
#if defined(_LUA_COMPAT_MODULE)

_LUALIB_API void (_luaL_pushmodule) (_lua_State *L, const char *modname,
                                   int sizehint);
_LUALIB_API void (_luaL_openlib) (_lua_State *L, const char *libname,
                                const _luaL_Reg *l, int nup);

#define _luaL_register(L,n,l)	(_luaL_openlib(L,(n),(l),0))

#endif


/*
** {==================================================================
** "Abstraction Layer" for basic _report of messages and errors
** ===================================================================
*/

/* print a string */
#if !defined(_lua_writestring)
#define _lua_writestring(s,l)   fwrite((s), sizeof(char), (l), stdout)
#endif

/* print a newline and flush the _output */
#if !defined(_lua_writeline)
#define _lua_writeline()        (_lua_writestring("\n", 1), fflush(stdout))
#endif

/* print an _error message */
#if !defined(_lua_writestringerror)
#define _lua_writestringerror(s,p) \
        (fprintf(stderr, (s), (p)), fflush(stderr))
#endif

/* }================================================================== */


/*
** {============================================================
** Compatibility with deprecated conversions
** =============================================================
*/
#if defined(_LUA_COMPAT_APIINTCASTS)

#define _luaL_checkunsigned(L,a)	((_lua_Unsigned)luaL_checkinteger(L,a))
#define _luaL_optunsigned(L,a,d)	\
	((_lua_Unsigned)luaL_optinteger(L,a,(_lua_Integer)(d)))

#define _luaL_checkint(L,n)	((int)luaL_checkinteger(L, (n)))
#define _luaL_optint(L,n,d)	((int)luaL_optinteger(L, (n), (d)))

#define _luaL_checklong(L,n)	((long)luaL_checkinteger(L, (n)))
#define _luaL_optlong(L,n,d)	((long)luaL_optinteger(L, (n), (d)))

#endif
/* }============================================================ */



#endif


