/*
** $Id: lauxlib.c,v 1.280 2015/02/03 17:38:24 roberto Exp $
** Auxiliary functions for building Lua libraries
** See Copyright Notice in lua.h
*/

#define _lauxlib_c
#define _LUA_LIB

#include "_lprefix.h"
#include "_lobject.h"

#include <errno.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>


/* This file uses only the official API of Lua.
** Any function declared here could be written as an application function.
*/

#include "_lua.h"

#include "_lauxlib.h"


/*
** {======================================================
** Traceback
** =======================================================
*/


#define _LEVELS1	12	/* size of the first part of the stack */
#define _LEVELS2	10	/* size of the second part of the stack */



/*
** search for 'objidx' in table at index -1.
** return 1 + string at top if find a good name.
*/
static int _findfield (_lua_State *L, int objidx, int level) {
  if (level == 0 || !_lua_istable(L, -1))
    return 0;  /* not found */
  _lua_pushnil(L);  /* start '_next' loop */
  while (_lua_next(L, -2)) {  /* for each pair in table */
    if (_lua_type(L, -2) == _LUA_TSTRING) {  /* ignore non-string keys */
      if (_lua_rawequal(L, objidx, -1)) {  /* found object? */
        _lua_pop(L, 1);  /* remove value (but keep name) */
        return 1;
      }
      else if (_findfield(L, objidx, level - 1)) {  /* try recursively */
        _lua_remove(L, -2);  /* remove table (but keep name) */
        _lua_pushliteral(L, ".");
        _lua_insert(L, -2);  /* place '.' between the two names */
        _lua_concat(L, 3);
        return 1;
      }
    }
    _lua_pop(L, 1);  /* remove value */
  }
  return 0;  /* not found */
}


/*
** Search for a name for a function in all loaded modules
** (registry._LOADED).
*/
static int _pushglobalfuncname (_lua_State *L, _lua_Debug *ar) {
  int top = _lua_gettop(L);
  _lua_getinfo(L, "f", ar);  /* push function */
  _lua_getfield(L, _LUA_REGISTRYINDEX, "_LOADED");
  if (_findfield(L, top + 1, 2)) {
    const char *name = _lua_tostring(L, -1);
    if (strncmp(name, "_G.", 3) == 0) {  /* name start with '_G.'? */
      _lua_pushstring(L, name + 3);  /* push name without prefix */
      _lua_remove(L, -2);  /* remove original name */
    }
    _lua_copy(L, -1, top + 1);  /* move name to proper place */
    _lua_pop(L, 2);  /* remove pushed values */
    return 1;
  }
  else {
    _lua_settop(L, top);  /* remove function and global table */
    return 0;
  }
}


static void _pushfuncname (_lua_State *L, _lua_Debug *ar) {
  if (_pushglobalfuncname(L, ar)) {  /* try first a global name */
    _lua_pushfstring(L, "function '%s'", _lua_tostring(L, -1));
    _lua_remove(L, -2);  /* remove name */
  }
  else if (*ar->namewhat != '\0')  /* is there a name from code? */
    _lua_pushfstring(L, "%s '%s'", ar->namewhat, ar->name);  /* use it */
  else if (*ar->what == 'm')  /* main? */
      _lua_pushliteral(L, "main chunk");
  else if (*ar->what != 'C')  /* for Lua functions, use <file:line> */
    _lua_pushfstring(L, "function <%s:%d>", ar->short_src, ar->linedefined);
  else  /* nothing left... */
    _lua_pushliteral(L, "?");
}


static int _countlevels (_lua_State *L) {
  _lua_Debug ar;
  int li = 1, le = 1;
  /* find an upper bound */
  while (_lua_getstack(L, le, &ar)) { li = le; le *= 2; }
  /* do a binary search */
  while (li < le) {
    int m = (li + le)/2;
    if (_lua_getstack(L, m, &ar)) li = m + 1;
    else le = m;
  }
  return le - 1;
}


_LUALIB_API void _luaL_traceback (_lua_State *L, _lua_State *L1,
                                const char *msg, int level) {
  _lua_Debug ar;
  int top = _lua_gettop(L);
  int numlevels = _countlevels(L1);
  int mark = (numlevels > _LEVELS1 + _LEVELS2) ? _LEVELS1 : 0;
  if (msg) _lua_pushfstring(L, "%s\n", msg);
  _lua_pushliteral(L, "stack traceback:");
  while (_lua_getstack(L1, level++, &ar)) {
    if (level == mark) {  /* too many levels? */
      _lua_pushliteral(L, "\n\t...");  /* add a '...' */
      level = numlevels - _LEVELS2;  /* and skip to last ones */
    }
    else {
      _lua_getinfo(L1, "Slnt", &ar);
      _lua_pushfstring(L, "\n\t%s:", ar.short_src);
      if (ar.currentline > 0)
        _lua_pushfstring(L, "%d:", ar.currentline);
      _lua_pushliteral(L, " in ");
      _pushfuncname(L, &ar);
      if (ar.istailcall)
        _lua_pushliteral(L, "\n\t(...tail calls...)");
      _lua_concat(L, _lua_gettop(L) - top);
    }
  }
  _lua_concat(L, _lua_gettop(L) - top);
}

/* }====================================================== */


/*
** {======================================================
** Error-_report functions
** =======================================================
*/

_LUALIB_API int _luaL_argerror (_lua_State *L, int arg, const char *extramsg) {
  _lua_Debug ar;
  if (!_lua_getstack(L, 0, &ar))  /* no stack frame? */
    return _luaL_error(L, "bad argument #%d (%s)", arg, extramsg);
  _lua_getinfo(L, "n", &ar);
  if (strcmp(ar.namewhat, "method") == 0) {
    arg--;  /* do not count 'self' */
    if (arg == 0)  /* _error is in the self argument itself? */
      return _luaL_error(L, "calling '%s' on bad self (%s)",
                           ar.name, extramsg);
  }
  if (ar.name == NULL)
    ar.name = (_pushglobalfuncname(L, &ar)) ? _lua_tostring(L, -1) : "?";
  return _luaL_error(L, "bad argument #%d to '%s' (%s)",
                        arg, ar.name, extramsg);
}


static int _typeerror (_lua_State *L, int arg, const char *tname) {
  const char *msg;
  const char *typearg;  /* name for the type of the actual argument */
  if (_luaL_getmetafield(L, arg, "__name") == _LUA_TSTRING)
    typearg = _lua_tostring(L, -1);  /* use the given type name */
  else if (_lua_type(L, arg) == _LUA_TLIGHTUSERDATA)
    typearg = "light userdata";  /* special name for messages */
  else
    typearg = _luaL_typename(L, arg);  /* standard name */
  msg = _lua_pushfstring(L, "%s expected, got %s", tname, typearg);
  return _luaL_argerror(L, arg, msg);
}


static void _tag_error (_lua_State *L, int arg, int tag) {
  _typeerror(L, arg, _lua_typename(L, tag));
}


_LUALIB_API void _luaL_where (_lua_State *L, int level) {
  _lua_Debug ar;
  if (_lua_getstack(L, level, &ar)) {  /* _check function at level */
    _lua_getinfo(L, "Sl", &ar);  /* get info about it */
    if (ar.currentline > 0) {  /* is there info? */
      _lua_pushfstring(L, "%s:%d: ", ar.short_src, ar.currentline);
      return;
    }
  }
  _lua_pushliteral(L, "");  /* else, no information available... */
}


_LUALIB_API int _luaL_error (_lua_State *L, const char *fmt, ...) {
  va_list argp;
  va_start(argp, fmt);
  _luaL_where(L, 1);
  _lua_pushvfstring(L, fmt, argp);
  va_end(argp);
  _lua_concat(L, 2);
  return _lua_error(L);
}


_LUALIB_API int _luaL_fileresult (_lua_State *L, int stat, const char *fname) {
  int en = errno;  /* calls to Lua API may change this value */
  if (stat) {
    _lua_pushboolean(L, 1);
    return 1;
  }
  else {
    _lua_pushnil(L);
    if (fname)
      _lua_pushfstring(L, "%s: %s", fname, strerror(en));
    else
      _lua_pushstring(L, strerror(en));
    _lua_pushinteger(L, en);
    return 3;
  }
}


#if !defined(_l_inspectstat)	/* { */

#if defined(_LUA_USE_POSIX)

#include <sys/wait.h>

/*
** use appropriate macros to interpret 'pclose' return status
*/
#define _l_inspectstat(stat,what)  \
   if (WIFEXITED(stat)) { stat = WEXITSTATUS(stat); } \
   else if (WIFSIGNALED(stat)) { stat = WTERMSIG(stat); what = "signal"; }

#else

#define _l_inspectstat(stat,what)  /* no op */

#endif

#endif				/* } */


_LUALIB_API int _luaL_execresult (_lua_State *L, int stat) {
  const char *what = "exit";  /* type of termination */
  if (stat == -1)  /* _error? */
    return _luaL_fileresult(L, 0, NULL);
  else {
    _l_inspectstat(stat, what);  /* interpret result */
    if (*what == 'e' && stat == 0)  /* successful termination? */
      _lua_pushboolean(L, 1);
    else
      _lua_pushnil(L);
    _lua_pushstring(L, what);
    _lua_pushinteger(L, stat);
    return 3;  /* return true/nil,what,code */
  }
}

/* }====================================================== */


/*
** {======================================================
** Userdata's metatable manipulation
** =======================================================
*/

_LUALIB_API int _luaL_newmetatable (_lua_State *L, const char *tname) {
  if (_luaL_getmetatable(L, tname) != _LUA_TNIL)  /* name already in use? */
    return 0;  /* leave previous value on top, but return 0 */
  _lua_pop(L, 1);
  _lua_newtable(L);  /* create metatable */
  _lua_pushstring(L, tname);
  _lua_setfield(L, -2, "__name");  /* metatable.__name = tname */
  _lua_pushvalue(L, -1);
  _lua_setfield(L, _LUA_REGISTRYINDEX, tname);  /* registry.name = metatable */
  return 1;
}


_LUALIB_API void _luaL_setmetatable (_lua_State *L, const char *tname) {
  _luaL_getmetatable(L, tname);
  _lua_setmetatable(L, -2);
}


_LUALIB_API void *_luaL_testudata (_lua_State *L, int ud, const char *tname) {
  void *p = _lua_touserdata(L, ud);
  if (p != NULL) {  /* value is a userdata? */
    if (_lua_getmetatable(L, ud)) {  /* does it have a metatable? */
      _luaL_getmetatable(L, tname);  /* get correct metatable */
      if (!_lua_rawequal(L, -1, -2))  /* not the same? */
        p = NULL;  /* value is a userdata with wrong metatable */
      _lua_pop(L, 2);  /* remove both metatables */
      return p;
    }
  }
  return NULL;  /* value is not a userdata with a metatable */
}


_LUALIB_API void *_luaL_checkudata (_lua_State *L, int ud, const char *tname) {
  void *p = _luaL_testudata(L, ud, tname);
  if (p == NULL) _typeerror(L, ud, tname);
  return p;
}

/* }====================================================== */


/*
** {======================================================
** Argument _check functions
** =======================================================
*/

_LUALIB_API int _luaL_checkoption (_lua_State *L, int arg, const char *def,
                                 const char *const lst[]) {
  const char *name = (def) ? _luaL_optstring(L, arg, def) :
                             _luaL_checkstring(L, arg);
  int i;
  for (i=0; lst[i]; i++)
    if (strcmp(lst[i], name) == 0)
      return i;
  return _luaL_argerror(L, arg,
                       _lua_pushfstring(L, "invalid option '%s'", name));
}


_LUALIB_API void _luaL_checkstack (_lua_State *L, int space, const char *msg) {
  /* keep some extra space to run _error routines, if needed */
  const int extra = _LUA_MINSTACK;
  if (!_lua_checkstack(L, space + extra)) {
    if (msg)
      _luaL_error(L, "stack overflow (%s)", msg);
    else
      _luaL_error(L, "stack overflow");
  }
}


_LUALIB_API void _luaL_checktype (_lua_State *L, int arg, int t) {
  if (_lua_type(L, arg) != t)
    _tag_error(L, arg, t);
}


_LUALIB_API void _luaL_checkany (_lua_State *L, int arg) {
  if (_lua_type(L, arg) == _LUA_TNONE)
    _luaL_argerror(L, arg, "value expected");
}


_LUALIB_API const char *_luaL_checklstring (_lua_State *L, int arg, size_t *len) {
  const char *s = _lua_tolstring(L, arg, len);
  if (!s) _tag_error(L, arg, _LUA_TSTRING);
  return s;
}


_LUALIB_API const char *_luaL_optlstring (_lua_State *L, int arg,
                                        const char *def, size_t *len) {
  if (_lua_isnoneornil(L, arg)) {
    if (len)
      *len = (def ? strlen(def) : 0);
    return def;
  }
  else return _luaL_checklstring(L, arg, len);
}


_LUALIB_API _lua_Number _luaL_checknumber (_lua_State *L, int arg) {
  int isnum;
  _lua_Number d = _lua_tonumberx(L, arg, &isnum);
  if (!isnum)
    _tag_error(L, arg, _LUA_TNUMBER);
  return d;
}


_LUALIB_API _lua_Number _luaL_optnumber (_lua_State *L, int arg, _lua_Number def) {
  return _luaL_opt(L, _luaL_checknumber, arg, def);
}


static void _interror (_lua_State *L, int arg) {
  if (_lua_isnumber(L, arg))
    _luaL_argerror(L, arg, "number has no integer representation");
  else
    _tag_error(L, arg, _LUA_TNUMBER);
}


_LUALIB_API _lua_Integer _luaL_checkinteger (_lua_State *L, int arg) {
  int isnum;
  _lua_Integer d = _lua_tointegerx(L, arg, &isnum);
  if (!isnum) {
    _interror(L, arg);
  }
  return d;
}


_LUALIB_API _lua_Integer _luaL_optinteger (_lua_State *L, int arg,
                                                      _lua_Integer def) {
  return _luaL_opt(L, _luaL_checkinteger, arg, def);
}

/* }====================================================== */


/*
** {======================================================
** Generic Buffer manipulation
** =======================================================
*/

/*
** _check whether buffer is using a userdata on the stack as a temporary
** buffer
*/
#define _buffonstack(B)	((B)->b != (B)->initb)


/*
** returns a pointer to a free area with at least 'sz' bytes
*/
_LUALIB_API char *_luaL_prepbuffsize (_luaL_Buffer *B, size_t sz) {
  _lua_State *L = B->L;
  if (B->size - B->n < sz) {  /* not enough space? */
    char *newbuff;
    size_t newsize = B->size * 2;  /* double buffer size */
    if (newsize - B->n < sz)  /* not big enough? */
      newsize = B->n + sz;
    if (newsize < B->n || newsize - B->n < sz)
      _luaL_error(L, "buffer too large");
    /* create larger buffer */
    newbuff = (char *)_lua_newuserdata(L, newsize * sizeof(char));
    /* move content to new buffer */
    memcpy(newbuff, B->b, B->n * sizeof(char));
    if (_buffonstack(B))
      _lua_remove(L, -2);  /* remove old buffer */
    B->b = newbuff;
    B->size = newsize;
  }
  return &B->b[B->n];
}


_LUALIB_API void _luaL_addlstring (_luaL_Buffer *B, const char *s, size_t l) {
  char *b = _luaL_prepbuffsize(B, l);
  memcpy(b, s, l * sizeof(char));
  _luaL_addsize(B, l);
}


_LUALIB_API void _luaL_addstring (_luaL_Buffer *B, const char *s) {
  _luaL_addlstring(B, s, strlen(s));
}


_LUALIB_API void _luaL_pushresult (_luaL_Buffer *B) {
  _lua_State *L = B->L;
  _lua_pushlstring(L, B->b, B->n);
  if (_buffonstack(B))
    _lua_remove(L, -2);  /* remove old buffer */
}


_LUALIB_API void _luaL_pushresultsize (_luaL_Buffer *B, size_t sz) {
  _luaL_addsize(B, sz);
  _luaL_pushresult(B);
}


_LUALIB_API void _luaL_addvalue (_luaL_Buffer *B) {
  _lua_State *L = B->L;
  size_t l;
  const char *s = _lua_tolstring(L, -1, &l);
  if (_buffonstack(B))
    _lua_insert(L, -2);  /* put value below buffer */
  _luaL_addlstring(B, s, l);
  _lua_remove(L, (_buffonstack(B)) ? -2 : -1);  /* remove value */
}


_LUALIB_API void _luaL_buffinit (_lua_State *L, _luaL_Buffer *B) {
  B->L = L;
  B->b = B->initb;
  B->n = 0;
  B->size = _LUAL_BUFFERSIZE;
}


_LUALIB_API char *_luaL_buffinitsize (_lua_State *L, _luaL_Buffer *B, size_t sz) {
  _luaL_buffinit(L, B);
  return _luaL_prepbuffsize(B, sz);
}

/* }====================================================== */


/*
** {======================================================
** Reference system
** =======================================================
*/

/* index of free-list header */
#define _freelist	0


_LUALIB_API int _luaL_ref (_lua_State *L, int t) {
  int ref;
  if (_lua_isnil(L, -1)) {
    _lua_pop(L, 1);  /* remove from stack */
    return _LUA_REFNIL;  /* 'nil' has a unique fixed reference */
  }
  t = _lua_absindex(L, t);
  _lua_rawgeti(L, t, _freelist);  /* get first free element */
  ref = (int)_lua_tointeger(L, -1);  /* ref = t[_freelist] */
  _lua_pop(L, 1);  /* remove it from stack */
  if (ref != 0) {  /* any free element? */
    _lua_rawgeti(L, t, ref);  /* remove it from list */
    _lua_rawseti(L, t, _freelist);  /* (t[_freelist] = t[ref]) */
  }
  else  /* no free elements */
    ref = (int)_lua_rawlen(L, t) + 1;  /* get a new reference */
  _lua_rawseti(L, t, ref);
  return ref;
}


_LUALIB_API void _luaL_unref (_lua_State *L, int t, int ref) {
  if (ref >= 0) {
    t = _lua_absindex(L, t);
    _lua_rawgeti(L, t, _freelist);
    _lua_rawseti(L, t, ref);  /* t[ref] = t[_freelist] */
    _lua_pushinteger(L, ref);
    _lua_rawseti(L, t, _freelist);  /* t[_freelist] = ref */
  }
}

/* }====================================================== */


/*
** {======================================================
** Load functions
** =======================================================
*/

typedef struct _LoadF {
  int n;  /* number of pre-read characters */
  FILE *f;  /* file being read */
  char buff[BUFSIZ];  /* area for reading file */
} _LoadF;


static const char *_getF (_lua_State *L, void *ud, size_t *size) {
  _LoadF *lf = (_LoadF *)ud;
  (void)L;  /* not used */
  if (lf->n > 0) {  /* are there pre-read characters to be read? */
    *size = lf->n;  /* return them (chars already in buffer) */
    lf->n = 0;  /* no more pre-read characters */
  }
  else {  /* read a _block from file */
    /* 'fread' can return > 0 *and* set the EOF flag. If _next call to
       'getF' called 'fread', it might still wait for user input.
       The _next _check avoids this problem. */
    if (feof(lf->f)) return NULL;
    *size = fread(lf->buff, 1, sizeof(lf->buff), lf->f);  /* read _block */
  }
  return lf->buff;
}


static int _errfile (_lua_State *L, const char *what, int fnameindex) {
  const char *serr = strerror(errno);
  const char *filename = _lua_tostring(L, fnameindex) + 1;
  _lua_pushfstring(L, "cannot %s %s: %s", what, filename, serr);
  _lua_remove(L, fnameindex);
  return _LUA_ERRFILE;
}


static int _skipBOM (_LoadF *lf) {
  const char *p = "\xEF\xBB\xBF";  /* Utf8 BOM mark */
  int c;
  lf->n = 0;
  do {
    c = getc(lf->f);
    if (c == EOF || c != *(const unsigned char *)p++) return c;
    lf->buff[lf->n++] = c;  /* to be read by the parser */
  } while (*p != '\0');
  lf->n = 0;  /* prefix matched; discard it */
  return getc(lf->f);  /* return _next character */
}


/*
** reads the first character of file 'f' and skips an optional BOM mark
** in its beginning plus its first line if it starts with '#'. Returns
** true if it skipped the first line.  In any case, '*cp' has the
** first "valid" character of the file (after the optional BOM and
** a first-line comment).
*/
static int _skipcomment (_LoadF *lf, int *cp) {
  int c = *cp = _skipBOM(lf);
  if (c == '#') {  /* first line is a comment (Unix exec. file)? */
    do {  /* skip first line */
      c = getc(lf->f);
    } while (c != EOF && c != '\n') ;
    *cp = getc(lf->f);  /* skip end-of-line, if present */
    return 1;  /* there was a comment */
  }
  else return 0;  /* no comment */
}


_LUALIB_API int _luaL_loadfilex (_lua_State *L, const char *filename,
                                             const char *mode) {
  _LoadF lf;
  int status, readstatus;
  int c;
  int fnameindex = _lua_gettop(L) + 1;  /* index of filename on the stack */
  if (filename == NULL) {
    _lua_pushliteral(L, "=stdin");
    lf.f = stdin;
  }
  else {
    _lua_pushfstring(L, "@%s", filename);
    lf.f = fopen(filename, "r");
    if (lf.f == NULL) return _errfile(L, "open", fnameindex);
  }
  if (_skipcomment(&lf, &c))  /* read initial portion */
    lf.buff[lf.n++] = '\n';  /* add line to correct line numbers */
  if (c == _LUA_SIGNATURE[0] && filename) {  /* binary file? */
    lf.f = freopen(filename, "rb", lf.f);  /* reopen in binary mode */
    if (lf.f == NULL) return _errfile(L, "reopen", fnameindex);
    _skipcomment(&lf, &c);  /* re-read initial portion */
  }
  if (c != EOF)
    lf.buff[lf.n++] = c;  /* 'c' is the first character of the stream */
  status = _lua_load(L, _getF, &lf, _lua_tostring(L, -1), mode);
  readstatus = ferror(lf.f);
  if (filename) fclose(lf.f);  /* close file (even in case of errors) */
  if (readstatus) {
    _lua_settop(L, fnameindex);  /* ignore results from 'lua_load' */
    return _errfile(L, "read", fnameindex);
  }
  _lua_remove(L, fnameindex);
  return status;
}


typedef struct _LoadS {
  const char *s;
  size_t size;
} _LoadS;


static const char *_getS (_lua_State *L, void *ud, size_t *size) {
  _LoadS *ls = (_LoadS *)ud;
  (void)L;  /* not used */
  if (ls->size == 0) return NULL;
  *size = ls->size;
  ls->size = 0;
  return ls->s;
}


_LUALIB_API int _luaL_loadbufferx (_lua_State *L, const char *buff, size_t size,
                                 const char *name, const char *mode) {
  _LoadS ls;
  ls.s = buff;
  ls.size = size;
  return _lua_load(L, _getS, &ls, name, mode);
}


_LUALIB_API int _luaL_loadstring (_lua_State *L, const char *s) {
  return _luaL_loadbuffer(L, s, strlen(s), s);
}

/* }====================================================== */



_LUALIB_API int _luaL_getmetafield (_lua_State *L, int obj, const char *event) {
  if (!_lua_getmetatable(L, obj))  /* no metatable? */
    return _LUA_TNIL;
  else {
    int tt;
    _lua_pushstring(L, event);
    tt = _lua_rawget(L, -2);
    if (tt == _LUA_TNIL)  /* is metafield nil? */
      _lua_pop(L, 2);  /* remove metatable and metafield */
    else
      _lua_remove(L, -2);  /* remove only metatable */
    return tt;  /* return metafield type */
  }
}


_LUALIB_API int _luaL_callmeta (_lua_State *L, int obj, const char *event) {
  obj = _lua_absindex(L, obj);
  if (_luaL_getmetafield(L, obj, event) == _LUA_TNIL)  /* no metafield? */
    return 0;
  _lua_pushvalue(L, obj);
  _lua_call(L, 1, 1);
  return 1;
}


_LUALIB_API _lua_Integer _luaL_len (_lua_State *L, int idx) {
  _lua_Integer l;
  int isnum;
  _lua_len(L, idx);
  l = _lua_tointegerx(L, -1, &isnum);
  if (!isnum)
    _luaL_error(L, "object length is not an integer");
  _lua_pop(L, 1);  /* remove object */
  return l;
}


_LUALIB_API const char *_luaL_tolstring (_lua_State *L, int idx, size_t *len) {
  if (!_luaL_callmeta(L, idx, "__tostring")) {  /* no metafield? */
    switch (_lua_type(L, idx)) {
      case _LUA_TNUMBER: {
        if (_lua_isinteger(L, idx))
          _lua_pushfstring(L, "%I", _lua_tointeger(L, idx));
        else
          _lua_pushfstring(L, "%f", _lua_tonumber(L, idx));
        break;
      }
	  case _LUA_TVECTOR2: {
		  char s[_LUAI_MAXVECTOR22STR];
		  _lua_Float4 a;
		  _lua_checkvector2(L, idx, &a.x, &a.y);
		  int l = _lua_vector22str(s, a);
		  _lua_pushfstring(L, "%s", s);
		  break;
	  }
	  case _LUA_TVECTOR3: {
		  char s[_LUAI_MAXVECTOR32STR];
		  _lua_Float4 a;
		  _lua_checkvector3(L, idx, &a.x, &a.y, &a.z);
		  int l = _lua_vector32str(s, a);
		  _lua_pushfstring(L, "%s", s);
		  break;
	  }
	  case _LUA_TVECTOR4: {
		  char s[_LUAI_MAXVECTOR42STR];
		  _lua_Float4 a;
		  _lua_checkvector4(L, idx, &a.x, &a.y, &a.z, &a.w);
		  int l = _lua_vector42str(s, a);
		  _lua_pushfstring(L, "%s", s);
		  break;
	  }
	  case _LUA_TQUAT: {
		  char s[_LUAI_MAXQUAT2STR];
		  _lua_Float4 a;
		  _lua_checkquat(L, idx, &a.w, &a.x, &a.y, &a.z);
		  int l = _lua_quat2str(s, a);
		  _lua_pushfstring(L, "%s", s);
		  break;
	  }
      case _LUA_TSTRING:
        _lua_pushvalue(L, idx);
        break;
      case _LUA_TBOOLEAN:
        _lua_pushstring(L, (_lua_toboolean(L, idx) ? "true" : "false"));
        break;
      case _LUA_TNIL:
        _lua_pushliteral(L, "nil");
        break;
      default:
        _lua_pushfstring(L, "%s: %p", _luaL_typename(L, idx),
                                            _lua_topointer(L, idx));
        break;
    }
  }
  return _lua_tolstring(L, -1, len);
}


/*
** {======================================================
** Compatibility with 5.1 module functions
** =======================================================
*/
#if defined(_LUA_COMPAT_MODULE)

static const char *_luaL_findtable (_lua_State *L, int idx,
                                   const char *fname, int szhint) {
  const char *e;
  if (idx) lua_pushvalue(L, idx);
  do {
    e = strchr(fname, '.');
    if (e == NULL) e = fname + strlen(fname);
    lua_pushlstring(L, fname, e - fname);
    if (lua_rawget(L, -2) == _LUA_TNIL) {  /* no such _field? */
      _lua_pop(L, 1);  /* remove this nil */
      lua_createtable(L, 0, (*e == '.' ? 1 : szhint)); /* new table for _field */
      lua_pushlstring(L, fname, e - fname);
      lua_pushvalue(L, -2);
      lua_settable(L, -4);  /* set new table into _field */
    }
    else if (!_lua_istable(L, -1)) {  /* _field has a non-table value? */
      _lua_pop(L, 2);  /* remove table and value */
      return fname;  /* return problematic part of the name */
    }
    _lua_remove(L, -2);  /* remove previous table */
    fname = e + 1;
  } while (*e == '.');
  return NULL;
}


/*
** Count number of elements in a _luaL_Reg list.
*/
static int _libsize (const _luaL_Reg *l) {
  int size = 0;
  for (; l && l->name; l++) size++;
  return size;
}


/*
** Find or create a module table with a given name. The function
** first looks at the _LOADED table and, if that fails, try a
** global variable with that name. In any case, leaves on the stack
** the module table.
*/
_LUALIB_API void _luaL_pushmodule (_lua_State *L, const char *modname,
                                 int sizehint) {
  _luaL_findtable(L, _LUA_REGISTRYINDEX, "_LOADED", 1);  /* get _LOADED table */
  if (lua_getfield(L, -1, modname) != _LUA_TTABLE) {  /* no _LOADED[modname]? */
    _lua_pop(L, 1);  /* remove previous result */
    /* try global variable (and create one if it does not exist) */
    _lua_pushglobaltable(L);
    if (_luaL_findtable(L, 0, modname, sizehint) != NULL)
      luaL_error(L, "name conflict for module '%s'", modname);
    lua_pushvalue(L, -1);
    lua_setfield(L, -3, modname);  /* _LOADED[modname] = new table */
  }
  _lua_remove(L, -2);  /* remove _LOADED table */
}


_LUALIB_API void _luaL_openlib (_lua_State *L, const char *libname,
                               const _luaL_Reg *l, int nup) {
  _luaL_checkversion(L);
  if (libname) {
    _luaL_pushmodule(L, libname, _libsize(l));  /* get/create library table */
    _lua_insert(L, -(nup + 1));  /* move library table to below upvalues */
  }
  if (l)
    luaL_setfuncs(L, l, nup);
  else
    _lua_pop(L, nup);  /* remove upvalues */
}

#endif
/* }====================================================== */

/*
** set functions from list 'l' into table at top - 'nup'; each
** function gets the 'nup' elements at the top as upvalues.
** Returns with only the table at the stack.
*/
_LUALIB_API void _luaL_setfuncs (_lua_State *L, const _luaL_Reg *l, int nup) {
  _luaL_checkstack(L, nup, "too many upvalues");
  for (; l->name != NULL; l++) {  /* fill the table with given functions */
    int i;
    for (i = 0; i < nup; i++)  /* copy upvalues to the top */
      _lua_pushvalue(L, -nup);
    _lua_pushcclosure(L, l->func, nup);  /* closure with those upvalues */
    _lua_setfield(L, -(nup + 2), l->name);
  }
  _lua_pop(L, nup);  /* remove upvalues */
}


/*
** ensure that stack[idx][fname] has a table and push that table
** into the stack
*/
_LUALIB_API int _luaL_getsubtable (_lua_State *L, int idx, const char *fname) {
  if (_lua_getfield(L, idx, fname) == _LUA_TTABLE)
    return 1;  /* table already there */
  else {
    _lua_pop(L, 1);  /* remove previous result */
    idx = _lua_absindex(L, idx);
    _lua_newtable(L);
    _lua_pushvalue(L, -1);  /* copy to be left at top */
    _lua_setfield(L, idx, fname);  /* assign new table to _field */
    return 0;  /* false, because did not find table there */
  }
}


/*
** Stripped-down 'require': After checking "loaded" table, calls 'openf'
** to open a module, registers the result in 'package.loaded' table and,
** if 'glb' is true, also registers the result in the global table.
** Leaves resulting module on the top.
*/
_LUALIB_API void _luaL_requiref (_lua_State *L, const char *modname,
                               _lua_CFunction openf, int glb) {
  _luaL_getsubtable(L, _LUA_REGISTRYINDEX, "_LOADED");
  _lua_getfield(L, -1, modname);  /* _LOADED[modname] */
  if (!_lua_toboolean(L, -1)) {  /* package not already loaded? */
    _lua_pop(L, 1);  /* remove _field */
    _lua_pushcfunction(L, openf);
    _lua_pushstring(L, modname);  /* argument to open function */
    _lua_call(L, 1, 1);  /* call 'openf' to open module */
    _lua_pushvalue(L, -1);  /* make copy of module (call result) */
    _lua_setfield(L, -3, modname);  /* _LOADED[modname] = module */
  }
  _lua_remove(L, -2);  /* remove _LOADED table */
  if (glb) {
    _lua_pushvalue(L, -1);  /* copy of module */
    _lua_setglobal(L, modname);  /* _G[modname] = module */
  }
}


_LUALIB_API const char *_luaL_gsub (_lua_State *L, const char *s, const char *p,
                                                               const char *r) {
  const char *wild;
  size_t l = strlen(p);
  _luaL_Buffer b;
  _luaL_buffinit(L, &b);
  while ((wild = strstr(s, p)) != NULL) {
    _luaL_addlstring(&b, s, wild - s);  /* push prefix */
    _luaL_addstring(&b, r);  /* push replacement in place of pattern */
    s = wild + l;  /* continue after 'p' */
  }
  _luaL_addstring(&b, s);  /* push last suffix */
  _luaL_pushresult(&b);
  return _lua_tostring(L, -1);
}


static void *_l_alloc (void *ud, void *ptr, size_t osize, size_t nsize) {
  (void)ud; (void)osize;  /* not used */
  if (nsize == 0) {
    free(ptr);
    return NULL;
  }
  else
    return realloc(ptr, nsize);
}


static int _panic (_lua_State *L) {
  _lua_writestringerror("PANIC: unprotected _error in call to Lua API (%s)\n",
                        _lua_tostring(L, -1));
  return 0;  /* return to Lua to abort */
}


_LUALIB_API _lua_State *_luaL_newstate (void) {
  _lua_State *L = _lua_newstate(_l_alloc, NULL);
  if (L) _lua_atpanic(L, &_panic);
  return L;
}


_LUALIB_API void _luaL_checkversion_ (_lua_State *L, _lua_Number ver, size_t sz) {
  const _lua_Number *v = _lua_version(L);
  if (sz != _LUAL_NUMSIZES)  /* _check numeric types */
    _luaL_error(L, "core and library have incompatible numeric types");
  if (v != _lua_version(NULL))
    _luaL_error(L, "multiple Lua VMs detected");
  else if (*v != ver)
    _luaL_error(L, "version mismatch: app. needs %f, Lua core provides %f",
                  ver, *v);
}

