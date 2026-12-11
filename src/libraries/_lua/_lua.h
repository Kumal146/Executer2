/*
** $Id: lua.h,v 1.328 2015/06/03 13:03:38 roberto Exp $
** Lua - A Scripting Language
** Lua.org, PUC-Rio, Brazil (http://www.lua.org)
** See Copyright Notice at the end of this file
*/


#ifndef _lua_h
#define _lua_h

#ifndef _CFX_SD
#define _CFX_SD 
#endif

#include <stdarg.h>
#include <stddef.h>


#include "_luaconf.h"


#define _LUA_VERSION_MAJOR	"5"
#define _LUA_VERSION_MINOR	"3"
#define _LUA_VERSION_NUM		503
#define _LUA_VERSION_RELEASE	"1"

#define _LUA_VERSION	"CfxLua " _LUA_VERSION_MAJOR "." _LUA_VERSION_MINOR
#define _LUA_RELEASE	_LUA_VERSION "." _LUA_VERSION_RELEASE
#define _LUA_COPYRIGHT	_LUA_RELEASE "  Copyright (C) 1994-2015 Lua.org, PUC-Rio, the Grit Game Engine project and the CitizenFX project"
#define _LUA_AUTHORS	"R. Ierusalimschy, L. H. de Figueiredo, W. Celes. Grit Modifications by David Cunningham and Alexey Shmakov. CitizenFX modifications by NTAuthority/Bas Timmer."


/* mark for precompiled code ('<esc>Lua') */
#define _LUA_SIGNATURE	"\x1bLua"

/* option for multiple returns in '_lua_pcall' and '_lua_call' */
#define _LUA_MULTRET	(-1)


/*
** Pseudo-indices
** (-_LUAI_MAXSTACK is the minimum valid index; we keep some free empty
** space after that to help overflow detection)
*/
#define _LUA_REGISTRYINDEX	(-_LUAI_MAXSTACK - 1000)
#define _lua_upvalueindex(i)	(_LUA_REGISTRYINDEX - (i))


/* thread status */
#define _LUA_OK		0
#define _LUA_YIELD	1
#define _LUA_ERRRUN	2
#define _LUA_ERRSYNTAX	3
#define _LUA_ERRMEM	4
#define _LUA_ERRGCMM	5
#define __LUA_ERRERR	6


typedef struct _lua_State _lua_State;


/*
** basic types
*/
#define _LUA_TNONE		(-1)

#define _LUA_TNIL		0
#define _LUA_TBOOLEAN		1
#define _LUA_TLIGHTUSERDATA	2
#define _LUA_TNUMBER		3
#define _LUA_TVECTOR2		4
#define _LUA_TVECTOR3		5
#define _LUA_TVECTOR4		6
#define _LUA_TQUAT		7
#define _LUA_TSTRING		8
#define _LUA_TTABLE		9
#define _LUA_TFUNCTION		10
#define _LUA_TUSERDATA		11
#define _LUA_TTHREAD		12

#define _LUA_NUMTAGS		13


/*
** table types
*/
#if defined(GRIT_POWER_TTYPE)
  #define _LUA_TTEMPTY 0
  #define _LUA_TTARRAY 1
  #define _LUA_TTHASH  2
  #define _LUA_TTMIXED 3
#endif

/* minimum Lua stack available to a C function */
#define _LUA_MINSTACK	20


/* predefined values in the registry */
#define _LUA_RIDX_MAINTHREAD	1
#define _LUA_RIDX_GLOBALS	2
#define _LUA_RIDX_LAST		_LUA_RIDX_GLOBALS


/* type of numbers in Lua */
typedef _LUA_NUMBER _lua_Number;


/* type for integer functions */
typedef _LUA_INTEGER _lua_Integer;

/* unsigned integer type */
typedef _LUA_UNSIGNED _lua_Unsigned;

/* type for continuation-function contexts */
typedef _LUA_KCONTEXT _lua_KContext;


/*
** Type for C functions registered with Lua
*/
typedef int (*_lua_CFunction) (_lua_State *L);

/*
** Type for continuation functions
*/
typedef int (*_lua_KFunction) (_lua_State *L, int status, _lua_KContext ctx);


/*
** Type for functions that read/write blocks when loading/_dumping Lua chunks
*/
typedef const char * (*_lua_Reader) (_lua_State *L, void *ud, size_t *sz);

typedef int (*_lua_Writer) (_lua_State *L, const void *p, size_t sz, void *ud);


/*
** Type for memory-allocation functions
*/
typedef void * (*_lua_Alloc) (void *ud, void *ptr, size_t osize, size_t nsize);



/*
** generic extra include file
*/
#if defined(_LUA_USER_H)
#include _LUA_USER_H
#endif


/*
** RCS ident string
*/
extern const char _lua_ident[];


/*
** state manipulation
*/
_LUA_API _lua_State *(_lua_newstate) (_lua_Alloc f, void *ud);
_LUA_API void       (_lua_close) (_lua_State *L);
_LUA_API _lua_State *(_lua_newthread) (_lua_State *L);

_LUA_API _lua_CFunction (_lua_atpanic) (_lua_State *L, _lua_CFunction panicf);


_LUA_API const _lua_Number *(_lua_version) (_lua_State *L);


/*
** basic stack manipulation
*/
_LUA_API int   (_lua_absindex) (_lua_State *L, int idx);
_LUA_API int   (_lua_gettop) (_lua_State *L);
_LUA_API void  (_lua_settop) (_lua_State *L, int idx);
_LUA_API void  (_lua_pushvalue) (_lua_State *L, int idx);
_LUA_API void  (_lua_rotate) (_lua_State *L, int idx, int n);
_LUA_API void  (_lua_copy) (_lua_State *L, int fromidx, int toidx);
_LUA_API int   (_lua_checkstack) (_lua_State *L, int n);

_LUA_API void  (_lua_xmove) (_lua_State *from, _lua_State *to, int n);

/*
** access functions (stack -> C)
*/

#if defined(GRIT_POWER_TTYPE)
_LUA_API int             (_lua_tabletype) (_lua_State *L, int idx);
#endif
_LUA_API int             (_lua_isnumber) (_lua_State *L, int idx);
_LUA_API int             (_lua_isvector2) (_lua_State *L, int idx);
_LUA_API int             (_lua_isvector3) (_lua_State *L, int idx);
_LUA_API int             (_lua_isvector4) (_lua_State *L, int idx);
_LUA_API int             (_lua_isquat) (_lua_State *L, int idx);
_LUA_API int             (_lua_isstring) (_lua_State *L, int idx);
_LUA_API int             (_lua_iscfunction) (_lua_State *L, int idx);
_LUA_API int             (_lua_isinteger) (_lua_State *L, int idx);
_LUA_API int             (_lua_isuserdata) (_lua_State *L, int idx);
_LUA_API int             (_lua_type) (_lua_State *L, int idx);


_LUA_API const char     *(_lua_typename) (_lua_State *L, int tp);

_LUA_API _lua_Number      (_lua_tonumberx) (_lua_State *L, int idx, int *isnum);
_LUA_API void            (_lua_checkvector2) (_lua_State *L, int idx, float *x, float *y);
_LUA_API void            (_lua_checkvector3) (_lua_State *L, int idx, float *x, float *y, float *z);
_LUA_API void            (_lua_checkvector4) (_lua_State *L, int idx, float *x, float *y, float *z, float *w);
_LUA_API void            (_lua_checkquat) (_lua_State *L, int idx, float *w, float *x, float *y, float *z);
_LUA_API _lua_Integer     (_lua_tointegerx) (_lua_State *L, int idx, int *isnum);
_LUA_API int             (_lua_toboolean) (_lua_State *L, int idx);
_LUA_API const char     *(_lua_tolstring) (_lua_State *L, int idx, size_t *len);
_LUA_API size_t          (_lua_rawlen) (_lua_State *L, int idx);
_LUA_API _lua_CFunction   (_lua_tocfunction) (_lua_State *L, int idx);
_LUA_API void	       *(_lua_touserdata) (_lua_State *L, int idx);
_LUA_API _lua_State      *(_lua_tothread) (_lua_State *L, int idx);
_LUA_API const void     *(_lua_topointer) (_lua_State *L, int idx);


/*
** Comparison and arithmetic functions
*/

#define _LUA_OPADD	0	/* ORDER TM, ORDER OP */
#define _LUA_OPSUB	1
#define _LUA_OPMUL	2
#define _LUA_OPMOD	3
#define _LUA_OPPOW	4
#define _LUA_OPDIV	5
#define _LUA_OPIDIV	6
#define _LUA_OPBAND	7
#define _LUA_OPBOR	8
#define _LUA_OPBXOR	9
#define _LUA_OPSHL	10
#define _LUA_OPSHR	11
#define _LUA_OPUNM	12
#define _LUA_OPBNOT	13

_LUA_API void  (_lua_arith) (_lua_State *L, int op);

#define _LUA_OPEQ	0
#define _LUA_OPLT	1
#define _LUA_OPLE	2

_LUA_API int   (_lua_rawequal) (_lua_State *L, int idx1, int idx2);
_LUA_API int   (_lua_compare) (_lua_State *L, int idx1, int idx2, int op);


/*
** push functions (C -> stack)
*/
_LUA_API void        (_lua_pushnil) (_lua_State *L);
_LUA_API void        (_lua_pushnumber) (_lua_State *L, _lua_Number n);
_LUA_API void        (_lua_pushvector2) (_lua_State *L, float x, float y);
_LUA_API void        (_lua_pushvector3) (_lua_State *L, float x, float y, float z);
_LUA_API void        (_lua_pushvector4) (_lua_State *L, float x, float y, float z, float w);
_LUA_API void        (_lua_pushquat) (_lua_State *L, float w, float x, float y, float z);
_LUA_API void        (_lua_pushinteger) (_lua_State *L, _lua_Integer n);
_LUA_API const char *(_lua_pushlstring) (_lua_State *L, const char *s, size_t len);
_LUA_API const char *(_lua_pushstring) (_lua_State *L, const char *s);
_LUA_API const char *(_lua_pushvfstring) (_lua_State *L, const char *fmt,
                                                      va_list argp);
_LUA_API const char *(_lua_pushfstring) (_lua_State *L, const char *fmt, ...);
_LUA_API void  (_lua_pushcclosure) (_lua_State *L, _lua_CFunction fn, int n);
_LUA_API void  (_lua_pushboolean) (_lua_State *L, int b);
_LUA_API void  (_lua_pushlightuserdata) (_lua_State *L, void *p);
_LUA_API int   (_lua_pushthread) (_lua_State *L);


/*
** get functions (Lua -> stack)
*/
_LUA_API int (_lua_getglobal) (_lua_State *L, const char *name);
_LUA_API int (_lua_gettable) (_lua_State *L, int idx);
_LUA_API int (_lua_getfield) (_lua_State *L, int idx, const char *k);
_LUA_API int (_lua_geti) (_lua_State *L, int idx, _lua_Integer n);
_LUA_API int (_lua_rawget) (_lua_State *L, int idx);
_LUA_API int (_lua_rawgeti) (_lua_State *L, int idx, _lua_Integer n);
_LUA_API int (_lua_rawgetp) (_lua_State *L, int idx, const void *p);

_LUA_API void  (_lua_createtable) (_lua_State *L, int narr, int nrec);
_LUA_API void *(_lua_newuserdata) (_lua_State *L, size_t sz);
_LUA_API int   (_lua_getmetatable) (_lua_State *L, int objindex);
_LUA_API int  (_lua_getuservalue) (_lua_State *L, int idx);


/*
** set functions (stack -> Lua)
*/
_LUA_API void  (_lua_setglobal) (_lua_State *L, const char *name);
_LUA_API void  (_lua_settable) (_lua_State *L, int idx);
_LUA_API void  (_lua_setfield) (_lua_State *L, int idx, const char *k);
_LUA_API void  (_lua_seti) (_lua_State *L, int idx, _lua_Integer n);
_LUA_API void  (_lua_rawset) (_lua_State *L, int idx);
_LUA_API void  (_lua_rawseti) (_lua_State *L, int idx, _lua_Integer n);
_LUA_API void  (_lua_rawsetp) (_lua_State *L, int idx, const void *p);
_LUA_API int   (_lua_setmetatable) (_lua_State *L, int objindex);
_LUA_API void  (_lua_setuservalue) (_lua_State *L, int idx);


/*
** 'load' and 'call' functions (load and run Lua code)
*/
_LUA_API void  (_lua_callk) (_lua_State *L, int nargs, int nresults,
                           _lua_KContext ctx, _lua_KFunction k);
#define _lua_call(L,n,r)		_lua_callk(L, (n), (r), 0, NULL)

_LUA_API int   (_lua_pcallk) (_lua_State *L, int nargs, int nresults, int errfunc,
                            _lua_KContext ctx, _lua_KFunction k);
#define _lua_pcall(L,n,r,f)	_lua_pcallk(L, (n), (r), (f), 0, NULL)

_LUA_API int   (_lua_load) (_lua_State *L, _lua_Reader reader, void *dt,
                          const char *chunkname, const char *mode);

_LUA_API int (_lua_dump) (_lua_State *L, _lua_Writer writer, void *data, int strip);


/*
** coroutine functions
*/
_LUA_API int  (_lua_yieldk)     (_lua_State *L, int nresults, _lua_KContext ctx,
                               _lua_KFunction k);
_LUA_API int  (_lua_resume)     (_lua_State *L, _lua_State *from, int narg);
_LUA_API int  (_lua_status)     (_lua_State *L);
_LUA_API int (_lua_isyieldable) (_lua_State *L);

#define _lua_yield(L,n)		_lua_yieldk(L, (n), 0, NULL)


/*
** garbage-collection function and options
*/

#define _LUA_GCSTOP		0
#define _LUA_GCRESTART		1
#define _LUA_GCCOLLECT		2
#define _LUA_GCCOUNT		3
#define _LUA_GCCOUNTB		4
#define _LUA_GCSTEP		5
#define _LUA_GCSETPAUSE		6
#define _LUA_GCSETSTEPMUL	7
#define _LUA_GCISRUNNING		9

_LUA_API int (_lua_gc) (_lua_State *L, int what, int data);


/*
** miscellaneous functions
*/

_LUA_API int   (_lua_error) (_lua_State *L);

_LUA_API int   (_lua_next) (_lua_State *L, int idx);

_LUA_API void  (_lua_concat) (_lua_State *L, int n);
_LUA_API void  (_lua_len)    (_lua_State *L, int idx);

_LUA_API size_t   (_lua_stringtonumber) (_lua_State *L, const char *s);

_LUA_API _lua_Alloc (_lua_getallocf) (_lua_State *L, void **ud);
_LUA_API void      (_lua_setallocf) (_lua_State *L, _lua_Alloc f, void *ud);



/*
** {==============================================================
** some useful macros
** ===============================================================
*/

#define _lua_getextraspace(L)	((void *)((char *)(L) - _LUA_EXTRASPACE))

#define _lua_tonumber(L,i)	_lua_tonumberx(L,(i),NULL)
#define _lua_tointeger(L,i)	_lua_tointegerx(L,(i),NULL)

#define _lua_pop(L,n)		_lua_settop(L, -(n)-1)

#define _lua_newtable(L)		_lua_createtable(L, 0, 0)

#define _lua_register(L,n,f) (_lua_pushcfunction(L, (f)), _lua_setglobal(L, (n)))

#define _lua_pushcfunction(L,f)	_lua_pushcclosure(L, (f), 0)

#define _lua_isfunction(L,n)	(_lua_type(L, (n)) == _LUA_TFUNCTION)
#define _lua_istable(L,n)	(_lua_type(L, (n)) == _LUA_TTABLE)
#define _lua_islightuserdata(L,n)	(_lua_type(L, (n)) == _LUA_TLIGHTUSERDATA)
#define _lua_isnil(L,n)		(_lua_type(L, (n)) == _LUA_TNIL)
#define _lua_isboolean(L,n)	(_lua_type(L, (n)) == _LUA_TBOOLEAN)
#define _lua_isthread(L,n)	(_lua_type(L, (n)) == _LUA_TTHREAD)
#define _lua_isnone(L,n)		(_lua_type(L, (n)) == _LUA_TNONE)
#define _lua_isnoneornil(L, n)	(_lua_type(L, (n)) <= 0)

#define _lua_pushliteral(L, s)	_lua_pushstring(L, "" s)

#define _lua_pushglobaltable(L)  \
	_lua_rawgeti(L, _LUA_REGISTRYINDEX, _LUA_RIDX_GLOBALS)

#define _lua_tostring(L,i)	_lua_tolstring(L, (i), NULL)


#define _lua_insert(L,idx)	_lua_rotate(L, (idx), 1)

#define _lua_remove(L,idx)	(_lua_rotate(L, (idx), -1), _lua_pop(L, 1))

#define _lua_replace(L,idx)	(_lua_copy(L, -1, (idx)), _lua_pop(L, 1))

/* }============================================================== */


/*
** {==============================================================
** compatibility macros for unsigned conversions
** ===============================================================
*/
#if defined(_LUA_COMPAT_APIINTCASTS)

#define _lua_pushunsigned(L,n)	lua_pushinteger(L, (_lua_Integer)(n))
#define _lua_tounsignedx(L,i,is)	((_lua_Unsigned)lua_tointegerx(L,i,is))
#define _lua_tounsigned(L,i)	_lua_tounsignedx(L,(i),NULL)

#endif
/* }============================================================== */

/*
** {======================================================================
** Debug API
** =======================================================================
*/


/*
** Event codes
*/
#define _LUA_HOOKCALL	0
#define _LUA_HOOKRET	1
#define _LUA_HOOKLINE	2
#define _LUA_HOOKCOUNT	3
#define _LUA_HOOKTAILCALL 4


/*
** Event masks
*/
#define _LUA_MASKCALL	(1 << _LUA_HOOKCALL)
#define _LUA_MASKRET	(1 << _LUA_HOOKRET)
#define _LUA_MASKLINE	(1 << _LUA_HOOKLINE)
#define _LUA_MASKCOUNT	(1 << _LUA_HOOKCOUNT)

typedef struct _lua_Debug _lua_Debug;  /* activation record */

_LUA_API void _lua_extmemburden (_lua_State *L, int sz);

/* Functions to be called by the debugger in specific events */
typedef void (*_lua_Hook) (_lua_State *L, _lua_Debug *ar);


_LUA_API int (_lua_getstack) (_lua_State *L, int level, _lua_Debug *ar);
_LUA_API int (_lua_getinfo) (_lua_State *L, const char *what, _lua_Debug *ar);
_LUA_API const char *(_lua_getlocal) (_lua_State *L, const _lua_Debug *ar, int n);
_LUA_API const char *(_lua_setlocal) (_lua_State *L, const _lua_Debug *ar, int n);
_LUA_API const char *(_lua_getupvalue) (_lua_State *L, int funcindex, int n);
_LUA_API const char *(_lua_setupvalue) (_lua_State *L, int funcindex, int n);

_LUA_API void *(_lua_upvalueid) (_lua_State *L, int fidx, int n);
_LUA_API void  (_lua_upvaluejoin) (_lua_State *L, int fidx1, int n1,
                                               int fidx2, int n2);

_LUA_API void (_lua_sethook) (_lua_State *L, _lua_Hook func, int _mask, int count);
_LUA_API _lua_Hook (_lua_gethook) (_lua_State *L);
_LUA_API int (_lua_gethookmask) (_lua_State *L);
_LUA_API int (_lua_gethookcount) (_lua_State *L);

/*
** Expose readline interface, dunno why they hid it in the lua5.2 -_-
*/
#define _LUA_MAXINPUT		512

// _lua_readline defines how to show a prompt and then read a line from
// the standard input.
// _lua_saveline defines how to "_save" a read line in a "history".
// _lua_freeline defines how to free a line read by _lua_readline.

#if defined(_LUA_USE_READLINE)

#include <stdio.h>
#include <readline/readline.h>
#include <readline/history.h>
#define _lua_readline(L,b,p)	((void)L, ((b)=readline(p)) != NULL)
#define _lua_saveline(L,idx) \
        if (_lua_rawlen(L,idx) > 0)  /* non-empty line? */ \
          add_history(_lua_tostring(L, idx));  /* add it to history */
#define _lua_freeline(L,b)	((void)L, free(b))

#elif !defined(_lua_readline)

#define _lua_readline(L,b,p) \
        ((void)L, fputs(p, stdout), fflush(stdout),  /* show prompt */ \
        fgets(b, _LUA_MAXINPUT, stdin) != NULL)  /* get line */
#define _lua_saveline(L,idx)	{ (void)L; (void)idx; }
#define _lua_freeline(L,b)	{ (void)L; (void)b; }

#endif

struct _lua_Debug {
  int event;
  const char *name;	/* (n) */
  const char *namewhat;	/* (n) 'global', 'local', '_field', 'method' */
  const char *what;	/* (_S) 'Lua', 'C', 'main', 'tail' */
  const char *source;	/* (_S) */
  int currentline;	/* (l) */
  int linedefined;	/* (_S) */
  int lastlinedefined;	/* (_S) */
  unsigned char nups;	/* (_u) number of upvalues */
  unsigned char nparams;/* (_u) number of parameters */
  char isvararg;        /* (_u) */
  char istailcall;	/* (t) */
  char short_src[_LUA_IDSIZE]; /* (_S) */
  /* private part */
  struct _CallInfo *i_ci;  /* active function */
};

/* }====================================================================== */


/******************************************************************************
* Copyright (C) 1994-2015 Lua.org, PUC-Rio.
*
* Permission is hereby granted, free of charge, to any person obtaining
* a copy of this software and associated documentation files (the
* "Software"), to deal in the Software without restriction, including
* without limitation the rights to use, copy, modify, merge, publish,
* distribute, sublicense, and/or sell copies of the Software, and to
* permit persons to whom the Software is furnished to do so, subject to
* the following conditions:
*
* The above copyright notice and this permission notice shall be
* included in all copies or substantial portions of the Software.
*
* THE SOFTWARE _IS PROVIDED "AS _IS", WITHOUT WARRANTY OF ANY KIND,
* EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF
* MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT.
* IN NO EVENT SHALL THE AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY
* CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION OF CONTRACT,
* TORT OR OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION WITH THE
* SOFTWARE OR THE USE OR OTHER DEALINGS IN THE SOFTWARE.
******************************************************************************/


#endif
