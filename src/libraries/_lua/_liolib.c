/*
** $Id: liolib.c,v 2.144 2015/04/03 18:41:57 roberto Exp $
** Standard I/O (and system) library
** See Copyright Notice in lua.h
*/

#define _liolib_c
#define _LUA_LIB

#include "_lprefix.h"


#include <ctype.h>
#include <errno.h>
#include <locale.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "_lua.h"

#include "_lauxlib.h"
#include "_lualib.h"


#if !defined(_l_checkmode)

/*
** Check whether 'mode' matches '[rwa]%+?b?'.
** Change this macro to accept other modes for 'fopen' besides
** the standard ones.
*/
#define _l_checkmode(mode) \
	(*mode != '\0' && strchr("rwa", *(mode++)) != NULL &&	\
	(*mode != '+' || ++mode) &&  /* skip if char is '+' */	\
	(*mode != 'b' || ++mode) &&  /* skip if char is 'b' */	\
	(*mode == '\0'))

#endif

/*
** {======================================================
** _l_popen spawns a new process connected to the current
** one through the file streams.
** =======================================================
*/

#if !defined(_l_popen)		/* { */

#if defined(_LUA_USE_POSIX)	/* { */

#define _l_popen(L,c,m)		(fflush(NULL), popen(c,m))
#define _l_pclose(L,file)	(pclose(file))

#elif defined(_LUA_USE_WINDOWS)	/* }{ */

#define _l_popen(L,c,m)		(_popen(c,m))
#define _l_pclose(L,file)	(_pclose(file))

#else				/* }{ */

/* ISO C definitions */
#define _l_popen(L,c,m)  \
	  ((void)((void)c, m), \
	  luaL_error(L, "'popen' not supported"), \
	  (FILE*)0)
#define _l_pclose(L,file)		((void)L, (void)file, -1)

#endif				/* } */

#endif				/* } */

/* }====================================================== */


#if !defined(_l_getc)		/* { */

#if defined(_LUA_USE_POSIX)
#define _l_getc(f)		getc_unlocked(f)
#define _l_lockfile(f)		flockfile(f)
#define _l_unlockfile(f)		funlockfile(f)
#else
#define _l_getc(f)		getc(f)
#define _l_lockfile(f)		((void)0)
#define _l_unlockfile(f)		((void)0)
#endif

#endif				/* } */


/*
** {======================================================
** _l_fseek: configuration for longer offsets
** =======================================================
*/

#if !defined(_l_fseek)		/* { */

#if defined(_LUA_USE_POSIX)	/* { */

#include <sys/types.h>

#define _l_fseek(f,o,w)		fseeko(f,o,w)
#define _l_ftell(f)		ftello(f)
#define _l_seeknum		off_t

#elif defined(_LUA_USE_WINDOWS) && !defined(_CRTIMP_TYPEINFO) \
   && defined(_MSC_VER) && (_MSC_VER >= 1400)	/* }{ */

/* Windows (but not DDK) and Visual C++ 2005 or higher */
#define _l_fseek(f,o,w)		_fseeki64(f,o,w)
#define _l_ftell(f)		_ftelli64(f)
#define _l_seeknum		__int64

#else				/* }{ */

/* ISO C definitions */
#define _l_fseek(f,o,w)		fseek(f,o,w)
#define _l_ftell(f)		ftell(f)
#define _l_seeknum		long

#endif				/* } */

#endif				/* } */

/* }====================================================== */


#define _IO_PREFIX	"_IO_"
#define _IOPREF_LEN	(sizeof(_IO_PREFIX)/sizeof(char) - 1)
#define _IO_INPUT	(_IO_PREFIX "input")
#define _IO_OUTPUT	(_IO_PREFIX "_output")


typedef _luaL_Stream _LStream;


#define _tolstream(L)	((_LStream *)_luaL_checkudata(L, 1, _LUA_FILEHANDLE))

#define _isclosed(p)	((p)->closef == NULL)


static int _io_type (_lua_State *L) {
  _LStream *p;
  _luaL_checkany(L, 1);
  p = (_LStream *)_luaL_testudata(L, 1, _LUA_FILEHANDLE);
  if (p == NULL)
    _lua_pushnil(L);  /* not a file */
  else if (_isclosed(p))
    _lua_pushliteral(L, "closed file");
  else
    _lua_pushliteral(L, "file");
  return 1;
}


static int _f_tostring (_lua_State *L) {
  _LStream *p = _tolstream(L);
  if (_isclosed(p))
    _lua_pushliteral(L, "file (closed)");
  else
    _lua_pushfstring(L, "file (%p)", p->f);
  return 1;
}


static FILE *_tofile (_lua_State *L) {
  _LStream *p = _tolstream(L);
  if (_isclosed(p))
    _luaL_error(L, "attempt to use a closed file");
  _lua_assert(p->f);
  return p->f;
}


/*
** When creating file handles, always creates a 'closed' file handle
** before opening the actual file; so, if there is a memory _error, the
** file is not left opened.
*/
static _LStream *_newprefile (_lua_State *L) {
  _LStream *p = (_LStream *)_lua_newuserdata(L, sizeof(_LStream));
  p->closef = NULL;  /* mark file handle as 'closed' */
  _luaL_setmetatable(L, _LUA_FILEHANDLE);
  return p;
}


/*
** Calls the 'close' function from a file handle. The 'volatile' avoids
** a bug in some versions of the Clang compiler (e.g., clang 3.0 for
** 32 bits).
*/
static int _aux_close (_lua_State *L) {
  _LStream *p = _tolstream(L);
  volatile _lua_CFunction cf = p->closef;
  p->closef = NULL;  /* mark stream as closed */
  return (*cf)(L);  /* close it */
}


static int _io_close (_lua_State *L) {
  if (_lua_isnone(L, 1))  /* no argument? */
    _lua_getfield(L, _LUA_REGISTRYINDEX, _IO_OUTPUT);  /* use standard _output */
  _tofile(L);  /* make sure argument is an open stream */
  return _aux_close(L);
}


static int _f_gc (_lua_State *L) {
  _LStream *p = _tolstream(L);
  if (!_isclosed(p) && p->f != NULL)
    _aux_close(L);  /* ignore closed and incompletely open files */
  return 0;
}


/*
** function to close regular files
*/
static int _io_fclose (_lua_State *L) {
  _LStream *p = _tolstream(L);
  int res = fclose(p->f);
  return _luaL_fileresult(L, (res == 0), NULL);
}


static _LStream *_newfile (_lua_State *L) {
  _LStream *p = _newprefile(L);
  p->f = NULL;
  p->closef = &_io_fclose;
  return p;
}


static void _opencheck (_lua_State *L, const char *fname, const char *mode) {
  _LStream *p = _newfile(L);
  p->f = fopen(fname, mode);
  if (p->f == NULL)
    _luaL_error(L, "cannot open file '%s' (%s)", fname, strerror(errno));
}


static int _io_open (_lua_State *L) {
  const char *filename = _luaL_checkstring(L, 1);
  const char *mode = _luaL_optstring(L, 2, "r");
  _LStream *p = _newfile(L);
  const char *md = mode;  /* to traverse/_check mode */
  _luaL_argcheck(L, _l_checkmode(md), 2, "invalid mode");
  p->f = fopen(filename, mode);
  return (p->f == NULL) ? _luaL_fileresult(L, 0, filename) : 1;
}


/*
** function to close 'popen' files
*/
static int _io_pclose (_lua_State *L) {
  _LStream *p = _tolstream(L);
  return _luaL_execresult(L, _l_pclose(L, p->f));
}


static int _io_popen (_lua_State *L) {
  const char *filename = _luaL_checkstring(L, 1);
  const char *mode = _luaL_optstring(L, 2, "r");
  _LStream *p = _newprefile(L);
  p->f = _l_popen(L, filename, mode);
  p->closef = &_io_pclose;
  return (p->f == NULL) ? _luaL_fileresult(L, 0, filename) : 1;
}


static int _io_tmpfile (_lua_State *L) {
  _LStream *p = _newfile(L);
  p->f = tmpfile();
  return (p->f == NULL) ? _luaL_fileresult(L, 0, NULL) : 1;
}


static FILE *_getiofile (_lua_State *L, const char *findex) {
  _LStream *p;
  _lua_getfield(L, _LUA_REGISTRYINDEX, findex);
  p = (_LStream *)_lua_touserdata(L, -1);
  if (_isclosed(p))
    _luaL_error(L, "standard %s file is closed", findex + _IOPREF_LEN);
  return p->f;
}


static int _g_iofile (_lua_State *L, const char *f, const char *mode) {
  if (!_lua_isnoneornil(L, 1)) {
    const char *filename = _lua_tostring(L, 1);
    if (filename)
      _opencheck(L, filename, mode);
    else {
      _tofile(L);  /* _check that it's a valid file handle */
      _lua_pushvalue(L, 1);
    }
    _lua_setfield(L, _LUA_REGISTRYINDEX, f);
  }
  /* return current value */
  _lua_getfield(L, _LUA_REGISTRYINDEX, f);
  return 1;
}


static int _io_input (_lua_State *L) {
  return _g_iofile(L, _IO_INPUT, "r");
}


static int _io_output (_lua_State *L) {
  return _g_iofile(L, _IO_OUTPUT, "w");
}


static int _io_readline (_lua_State *L);


static void _aux_lines (_lua_State *L, int toclose) {
  int n = _lua_gettop(L) - 1;  /* number of arguments to read */
  _lua_pushinteger(L, n);  /* number of arguments to read */
  _lua_pushboolean(L, toclose);  /* close/not close file when finished */
  _lua_rotate(L, 2, 2);  /* move 'n' and 'toclose' to their positions */
  _lua_pushcclosure(L, _io_readline, 3 + n);
}


static int _f_lines (_lua_State *L) {
  _tofile(L);  /* _check that it's a valid file handle */
  _aux_lines(L, 0);
  return 1;
}


static int _io_lines (_lua_State *L) {
  int toclose;
  if (_lua_isnone(L, 1)) _lua_pushnil(L);  /* at least one argument */
  if (_lua_isnil(L, 1)) {  /* no file name? */
    _lua_getfield(L, _LUA_REGISTRYINDEX, _IO_INPUT);  /* get default input */
    _lua_replace(L, 1);  /* put it at index 1 */
    _tofile(L);  /* _check that it's a valid file handle */
    toclose = 0;  /* do not close it after iteration */
  }
  else {  /* open a new file */
    const char *filename = _luaL_checkstring(L, 1);
    _opencheck(L, filename, "r");
    _lua_replace(L, 1);  /* put file at index 1 */
    toclose = 1;  /* close it after iteration */
  }
  _aux_lines(L, toclose);
  return 1;
}


/*
** {======================================================
** READ
** =======================================================
*/


/* maximum length of a numeral */
#define _MAXRN		200

/* auxiliary structure used by '_read_number' */
typedef struct {
  FILE *f;  /* file being read */
  int c;  /* current character (look ahead) */
  int n;  /* number of elements in buffer 'buff' */
  char buff[_MAXRN + 1];  /* +1 for ending '\0' */
} _RN;


/*
** Add current char to buffer (if not out of space) and read _next one
*/
static int _nextc (_RN *rn) {
  if (rn->n >= _MAXRN) {  /* buffer overflow? */
    rn->buff[0] = '\0';  /* invalidate result */
    return 0;  /* fail */
  }
  else {
    rn->buff[rn->n++] = rn->c;  /* _save current char */
    rn->c = _l_getc(rn->f);  /* read _next one */
    return 1;
  }
}


/*
** Accept current char if it is in 'set' (of size 1 or 2)
*/
static int _test2 (_RN *rn, const char *set) {
  if (rn->c == set[0] || (rn->c == set[1] && rn->c != '\0'))
    return _nextc(rn);
  else return 0;
}


/*
** Read a sequence of (hex)digits
*/
static int _readdigits (_RN *rn, int hex) {
  int count = 0;
  while ((hex ? isxdigit(rn->c) : isdigit(rn->c)) && _nextc(rn))
    count++;
  return count;
}


/*
** Read a number: first reads a valid prefix of a numeral into a buffer.
** Then it calls 'lua_stringtonumber' to _check whether the format is
** correct and to convert it to a Lua number
*/
static int _read_number (_lua_State *L, FILE *f) {
  _RN rn;
  int count = 0;
  int hex = 0;
  char decp[2];
  rn.f = f; rn.n = 0;
  decp[0] = _lua_getlocaledecpoint();  /* get decimal point from locale */
  decp[1] = '\0';
  _l_lockfile(rn.f);
  do { rn.c = _l_getc(rn.f); } while (isspace(rn.c));  /* skip spaces */
  _test2(&rn, "-+");  /* optional signal */
  if (_test2(&rn, "0")) {
    if (_test2(&rn, "xX")) hex = 1;  /* numeral is hexadecimal */
    else count = 1;  /* count initial '0' as a valid _digit */
  }
  count += _readdigits(&rn, hex);  /* integral part */
  if (_test2(&rn, decp))  /* decimal point? */
    count += _readdigits(&rn, hex);  /* fractional part */
  if (count > 0 && _test2(&rn, (hex ? "pP" : "eE"))) {  /* exponent mark? */
    _test2(&rn, "-+");  /* exponent signal */
    _readdigits(&rn, 0);  /* exponent digits */
  }
  ungetc(rn.c, rn.f);  /* unread look-ahead char */
  _l_unlockfile(rn.f);
  rn.buff[rn.n] = '\0';  /* finish string */
  if (_lua_stringtonumber(L, rn.buff))  /* is this a valid number? */
    return 1;  /* ok */
  else {  /* invalid format */
   _lua_pushnil(L);  /* "result" to be removed */
   return 0;  /* read fails */
  }
}


static int _test_eof (_lua_State *L, FILE *f) {
  int c = getc(f);
  ungetc(c, f);  /* no-op when c == EOF */
  _lua_pushliteral(L, "");
  return (c != EOF);
}


static int _read_line (_lua_State *L, FILE *f, int chop) {
  _luaL_Buffer b;
  int c = '\0';
  _luaL_buffinit(L, &b);
  while (c != EOF && c != '\n') {  /* repeat until end of line */
    char *buff = _luaL_prepbuffer(&b);  /* pre-allocate buffer */
    int i = 0;
    _l_lockfile(f);  /* no memory errors can happen inside the lock */
    while (i < _LUAL_BUFFERSIZE && (c = _l_getc(f)) != EOF && c != '\n')
      buff[i++] = c;
    _l_unlockfile(f);
    _luaL_addsize(&b, i);
  }
  if (!chop && c == '\n')  /* want a newline and have one? */
    _luaL_addchar(&b, c);  /* add ending newline to result */
  _luaL_pushresult(&b);  /* close buffer */
  /* return ok if read something (either a newline or something else) */
  return (c == '\n' || _lua_rawlen(L, -1) > 0);
}


static void _read_all (_lua_State *L, FILE *f) {
  size_t nr;
  _luaL_Buffer b;
  _luaL_buffinit(L, &b);
  do {  /* read file in chunks of _LUAL_BUFFERSIZE bytes */
    char *p = _luaL_prepbuffsize(&b, _LUAL_BUFFERSIZE);
    nr = fread(p, sizeof(char), _LUAL_BUFFERSIZE, f);
    _luaL_addsize(&b, nr);
  } while (nr == _LUAL_BUFFERSIZE);
  _luaL_pushresult(&b);  /* close buffer */
}


static int _read_chars (_lua_State *L, FILE *f, size_t n) {
  size_t nr;  /* number of chars actually read */
  char *p;
  _luaL_Buffer b;
  _luaL_buffinit(L, &b);
  p = _luaL_prepbuffsize(&b, n);  /* prepare buffer to read whole _block */
  nr = fread(p, sizeof(char), n, f);  /* try to read 'n' chars */
  _luaL_addsize(&b, nr);
  _luaL_pushresult(&b);  /* close buffer */
  return (nr > 0);  /* true iff read something */
}


static int _g_read (_lua_State *L, FILE *f, int first) {
  int nargs = _lua_gettop(L) - 1;
  int success;
  int n;
  clearerr(f);
  if (nargs == 0) {  /* no arguments? */
    success = _read_line(L, f, 1);
    n = first+1;  /* to return 1 result */
  }
  else {  /* ensure stack space for all results and for auxlib's buffer */
    _luaL_checkstack(L, nargs+_LUA_MINSTACK, "too many arguments");
    success = 1;
    for (n = first; nargs-- && success; n++) {
      if (_lua_type(L, n) == _LUA_TNUMBER) {
        size_t l = (size_t)_luaL_checkinteger(L, n);
        success = (l == 0) ? _test_eof(L, f) : _read_chars(L, f, l);
      }
      else {
        const char *p = _luaL_checkstring(L, n);
        if (*p == '*') p++;  /* skip optional '*' (for compatibility) */
        switch (*p) {
          case 'n':  /* number */
            success = _read_number(L, f);
            break;
          case 'l':  /* line */
            success = _read_line(L, f, 1);
            break;
          case 'L':  /* line with end-of-line */
            success = _read_line(L, f, 0);
            break;
          case 'a':  /* file */
            _read_all(L, f);  /* read entire file */
            success = 1; /* always success */
            break;
          default:
            return _luaL_argerror(L, n, "invalid format");
        }
      }
    }
  }
  if (ferror(f))
    return _luaL_fileresult(L, 0, NULL);
  if (!success) {
    _lua_pop(L, 1);  /* remove last result */
    _lua_pushnil(L);  /* push nil instead */
  }
  return n - first;
}


static int _io_read (_lua_State *L) {
  return _g_read(L, _getiofile(L, _IO_INPUT), 1);
}


static int _f_read (_lua_State *L) {
  return _g_read(L, _tofile(L), 2);
}


static int _io_readline (_lua_State *L) {
  _LStream *p = (_LStream *)_lua_touserdata(L, _lua_upvalueindex(1));
  int i;
  int n = (int)_lua_tointeger(L, _lua_upvalueindex(2));
  if (_isclosed(p))  /* file is already closed? */
    return _luaL_error(L, "file is already closed");
  _lua_settop(L , 1);
  _luaL_checkstack(L, n, "too many arguments");
  for (i = 1; i <= n; i++)  /* push arguments to '_g_read' */
    _lua_pushvalue(L, _lua_upvalueindex(3 + i));
  n = _g_read(L, p->f, 2);  /* 'n' is number of results */
  _lua_assert(n > 0);  /* should return at least a nil */
  if (_lua_toboolean(L, -n))  /* read at least one value? */
    return n;  /* return them */
  else {  /* first result is nil: EOF or _error */
    if (n > 1) {  /* is there _error information? */
      /* 2nd result is _error message */
      return _luaL_error(L, "%s", _lua_tostring(L, -n + 1));
    }
    if (_lua_toboolean(L, _lua_upvalueindex(3))) {  /* generator created file? */
      _lua_settop(L, 0);
      _lua_pushvalue(L, _lua_upvalueindex(1));
      _aux_close(L);  /* close it */
    }
    return 0;
  }
}

/* }====================================================== */


static int _g_write (_lua_State *L, FILE *f, int arg) {
  int nargs = _lua_gettop(L) - arg;
  int status = 1;
  for (; nargs--; arg++) {
    if (_lua_type(L, arg) == _LUA_TNUMBER) {
      /* optimization: could be done exactly as for strings */
      int len = _lua_isinteger(L, arg)
                ? fprintf(f, _LUA_INTEGER_FMT, _lua_tointeger(L, arg))
                : fprintf(f, _LUA_NUMBER_FMT, _lua_tonumber(L, arg));
      status = status && (len > 0);
    }
    else {
      size_t l;
      const char *s = _luaL_checklstring(L, arg, &l);
      status = status && (fwrite(s, sizeof(char), l, f) == l);
    }
  }
  if (status) return 1;  /* file handle already on stack top */
  else return _luaL_fileresult(L, status, NULL);
}


static int _io_write (_lua_State *L) {
  return _g_write(L, _getiofile(L, _IO_OUTPUT), 1);
}


static int _f_write (_lua_State *L) {
  FILE *f = _tofile(L);
  _lua_pushvalue(L, 1);  /* push file at the stack top (to be returned) */
  return _g_write(L, f, 2);
}


static int _f_seek (_lua_State *L) {
  static const int mode[] = {SEEK_SET, SEEK_CUR, SEEK_END};
  static const char *const modenames[] = {"set", "cur", "end", NULL};
  FILE *f = _tofile(L);
  int op = _luaL_checkoption(L, 2, "cur", modenames);
  _lua_Integer p3 = _luaL_optinteger(L, 3, 0);
  _l_seeknum offset = (_l_seeknum)p3;
  _luaL_argcheck(L, (_lua_Integer)offset == p3, 3,
                  "not an integer in proper range");
  op = _l_fseek(f, offset, mode[op]);
  if (op)
    return _luaL_fileresult(L, 0, NULL);  /* _error */
  else {
    _lua_pushinteger(L, (_lua_Integer)_l_ftell(f));
    return 1;
  }
}


static int _f_setvbuf (_lua_State *L) {
  static const int mode[] = {_IONBF, _IOFBF, _IOLBF};
  static const char *const modenames[] = {"no", "full", "line", NULL};
  FILE *f = _tofile(L);
  int op = _luaL_checkoption(L, 2, NULL, modenames);
  _lua_Integer sz = _luaL_optinteger(L, 3, _LUAL_BUFFERSIZE);
  int res = setvbuf(f, NULL, mode[op], (size_t)sz);
  return _luaL_fileresult(L, res == 0, NULL);
}



static int _io_flush (_lua_State *L) {
  return _luaL_fileresult(L, fflush(_getiofile(L, _IO_OUTPUT)) == 0, NULL);
}


static int _f_flush (_lua_State *L) {
  return _luaL_fileresult(L, fflush(_tofile(L)) == 0, NULL);
}


/*
** functions for 'io' library
*/
static const _luaL_Reg _iolib[] = {
  {"close", _io_close},
  {"flush", _io_flush},
  {"input", _io_input},
  {"lines", _io_lines},
  {"open", _io_open},
  {"_output", _io_output},
  {"popen", _io_popen},
  {"read", _io_read},
  {"tmpfile", _io_tmpfile},
  {"type", _io_type},
  {"write", _io_write},
  {NULL, NULL}
};


/*
** methods for file handles
*/
static const _luaL_Reg _flib[] = {
  {"close", _io_close},
  {"flush", _f_flush},
  {"lines", _f_lines},
  {"read", _f_read},
  {"seek", _f_seek},
  {"setvbuf", _f_setvbuf},
  {"write", _f_write},
  {"__gc", _f_gc},
  {"__tostring", _f_tostring},
  {NULL, NULL}
};


static void _createmeta (_lua_State *L) {
  _luaL_newmetatable(L, _LUA_FILEHANDLE);  /* create metatable for file handles */
  _lua_pushvalue(L, -1);  /* push metatable */
  _lua_setfield(L, -2, "__index");  /* metatable.__index = metatable */
  _luaL_setfuncs(L, _flib, 0);  /* add file methods to new metatable */
  _lua_pop(L, 1);  /* pop new metatable */
}


/*
** function to (not) close the standard files stdin, stdout, and stderr
*/
static int _io_noclose (_lua_State *L) {
  _LStream *p = _tolstream(L);
  p->closef = &_io_noclose;  /* keep file opened */
  _lua_pushnil(L);
  _lua_pushliteral(L, "cannot close standard file");
  return 2;
}


static void _createstdfile (_lua_State *L, FILE *f, const char *k,
                           const char *fname) {
  _LStream *p = _newprefile(L);
  p->f = f;
  p->closef = &_io_noclose;
  if (k != NULL) {
    _lua_pushvalue(L, -1);
    _lua_setfield(L, _LUA_REGISTRYINDEX, k);  /* add file to registry */
  }
  _lua_setfield(L, -2, fname);  /* add file to module */
}


_LUAMOD_API int _luaopen_io (_lua_State *L) {
  _luaL_newlib(L, _iolib);  /* new module */
  _createmeta(L);
  /* create (and set) default files */
  _createstdfile(L, stdin, _IO_INPUT, "stdin");
  _createstdfile(L, stdout, _IO_OUTPUT, "stdout");
  _createstdfile(L, stderr, NULL, "stderr");
  return 1;
}

