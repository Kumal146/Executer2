/*
** $Id: loslib.c,v 1.57 2015/04/10 17:41:04 roberto Exp $
** Standard Operating System library
** See Copyright Notice in lua.h
*/

#define _loslib_c
#define _LUA_LIB

#include "_lprefix.h"


#include <errno.h>
#include <locale.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "_lua.h"

#include "_lauxlib.h"
#include "_lualib.h"


/*
** {==================================================================
** list of valid conversion specifiers for the 'strftime' function
** ===================================================================
*/
#if !defined(_LUA_STRFTIMEOPTIONS)	/* { */

#if defined(_LUA_USE_C89)
#define _LUA_STRFTIMEOPTIONS	{ "aAbBcdHIjmMpSUwWxXyYz%", "" }
#else  /* C99 specification */
#define _LUA_STRFTIMEOPTIONS \
	{ "aAbBcCdDeFgGhHIjmMnprRStTuUVwWxXyYzZ%", "", \
	  "E", "cCxXyY",  \
	  "O", "deHImMSuUVwWy" }
#endif

#endif					/* } */
/* }================================================================== */


/*
** {==================================================================
** Configuration for time-related stuff
** ===================================================================
*/

#if !defined(l_time_t)		/* { */
/*
** type to represent time_t in Lua
*/
#define _l_timet			_lua_Integer
#define _l_pushtime(L,t)		_lua_pushinteger(L,(_lua_Integer)(t))
#define _l_checktime(L,a)	((time_t)_luaL_checkinteger(L,a))

#endif				/* } */


#if !defined(_l_gmtime)		/* { */
/*
** By default, Lua uses gmtime/localtime, except when POSIX is available,
** where it uses gmtime_r/localtime_r
*/

#if defined(_LUA_USE_POSIX)	/* { */

#define _l_gmtime(t,r)		gmtime_r(t,r)
#define _l_localtime(t,r)	localtime_r(t,r)

#else				/* }{ */

/* ISO C definitions */
#define _l_gmtime(t,r)		((void)(r)->tm_sec, gmtime(t))
#define _l_localtime(t,r)  	((void)(r)->tm_sec, localtime(t))

#endif				/* } */

#endif				/* } */

/* }================================================================== */


/*
** {==================================================================
** Configuration for 'tmpnam':
** By default, Lua uses tmpnam except when POSIX is available, where
** it uses mkstemp.
** ===================================================================
*/
#if !defined(_lua_tmpnam)	/* { */

#if defined(_LUA_USE_POSIX)	/* { */

#include <unistd.h>

#define _LUA_TMPNAMBUFSIZE	32

#if !defined(_LUA_TMPNAMTEMPLATE)
#define _LUA_TMPNAMTEMPLATE	"/tmp/lua_XXXXXX"
#endif

#define _lua_tmpnam(b,e) { \
        strcpy(b, _LUA_TMPNAMTEMPLATE); \
        e = mkstemp(b); \
        if (e != -1) close(e); \
        e = (e == -1); }

#else				/* }{ */

/* ISO C definitions */
#define _LUA_TMPNAMBUFSIZE	L_tmpnam
#define _lua_tmpnam(b,e)		{ e = (tmpnam(b) == NULL); }

#endif				/* } */

#endif				/* } */
/* }================================================================== */




static int _os_execute (_lua_State *L) {
  const char *cmd = _luaL_optstring(L, 1, NULL);
  int stat = system(cmd);
  if (cmd != NULL)
    return _luaL_execresult(L, stat);
  else {
    _lua_pushboolean(L, stat);  /* true if there is a shell */
    return 1;
  }
}


static int _os_remove (_lua_State *L) {
  const char *filename = _luaL_checkstring(L, 1);
  return _luaL_fileresult(L, remove(filename) == 0, filename);
}


static int _os_rename (_lua_State *L) {
  const char *fromname = _luaL_checkstring(L, 1);
  const char *toname = _luaL_checkstring(L, 2);
  return _luaL_fileresult(L, rename(fromname, toname) == 0, NULL);
}


static int _os_tmpname (_lua_State *L) {
  char buff[_LUA_TMPNAMBUFSIZE];
  int err;
  _lua_tmpnam(buff, err);
  if (err)
    return _luaL_error(L, "unable to generate a unique filename");
  _lua_pushstring(L, buff);
  return 1;
}


static int _os_getenv (_lua_State *L) {
  _lua_pushstring(L, getenv(_luaL_checkstring(L, 1)));  /* if NULL push nil */
  return 1;
}


static int _os_clock (_lua_State *L) {
  _lua_pushnumber(L, ((_lua_Number)clock())/(_lua_Number)CLOCKS_PER_SEC);
  return 1;
}


/*
** {======================================================
** Time/Date operations
** { year=%Y, month=%m, day=%d, hour=%H, min=%M, sec=%_S,
**   wday=%w+1, yday=%j, isdst=? }
** =======================================================
*/

static void _setfield (_lua_State *L, const char *key, int value) {
  _lua_pushinteger(L, value);
  _lua_setfield(L, -2, key);
}

static void _setboolfield (_lua_State *L, const char *key, int value) {
  if (value < 0)  /* undefined? */
    return;  /* does not set _field */
  _lua_pushboolean(L, value);
  _lua_setfield(L, -2, key);
}

static int _getboolfield (_lua_State *L, const char *key) {
  int res;
  res = (_lua_getfield(L, -1, key) == _LUA_TNIL) ? -1 : _lua_toboolean(L, -1);
  _lua_pop(L, 1);
  return res;
}


static int _getfield (_lua_State *L, const char *key, int d) {
  int res, isnum;
  _lua_getfield(L, -1, key);
  res = (int)_lua_tointegerx(L, -1, &isnum);
  if (!isnum) {
    if (d < 0)
      return _luaL_error(L, "_field '%s' missing in date table", key);
    res = d;
  }
  _lua_pop(L, 1);
  return res;
}


static const char *_checkoption (_lua_State *L, const char *conv, char *buff) {
  static const char *const options[] = _LUA_STRFTIMEOPTIONS;
  unsigned int i;
  for (i = 0; i < sizeof(options)/sizeof(options[0]); i += 2) {
    if (*conv != '\0' && strchr(options[i], *conv) != NULL) {
      buff[1] = *conv;
      if (*options[i + 1] == '\0') {  /* one-char conversion specifier? */
        buff[2] = '\0';  /* end buffer */
        return conv + 1;
      }
      else if (*(conv + 1) != '\0' &&
               strchr(options[i + 1], *(conv + 1)) != NULL) {
        buff[2] = *(conv + 1);  /* valid two-char conversion specifier */
        buff[3] = '\0';  /* end buffer */
        return conv + 2;
      }
    }
  }
  _luaL_argerror(L, 1,
    _lua_pushfstring(L, "invalid conversion specifier '%%%s'", conv));
  return conv;  /* to avoid warnings */
}


static int _os_date (_lua_State *L) {
  const char *s = _luaL_optstring(L, 1, "%c");
  time_t t = _luaL_opt(L, _l_checktime, 2, time(NULL));
  struct tm tmr, *stm;
  if (*s == '!') {  /* UTC? */
    stm = _l_gmtime(&t, &tmr);
    s++;  /* skip '!' */
  }
  else
    stm = _l_localtime(&t, &tmr);
  if (stm == NULL)  /* invalid date? */
    _lua_pushnil(L);
  else if (strcmp(s, "*t") == 0) {
    _lua_createtable(L, 0, 9);  /* 9 = number of fields */
    _setfield(L, "sec", stm->tm_sec);
    _setfield(L, "min", stm->tm_min);
    _setfield(L, "hour", stm->tm_hour);
    _setfield(L, "day", stm->tm_mday);
    _setfield(L, "month", stm->tm_mon+1);
    _setfield(L, "year", stm->tm_year+1900);
    _setfield(L, "wday", stm->tm_wday+1);
    _setfield(L, "yday", stm->tm_yday+1);
    _setboolfield(L, "isdst", stm->tm_isdst);
  }
  else {
    char cc[4];
    _luaL_Buffer b;
    cc[0] = '%';
    _luaL_buffinit(L, &b);
    while (*s) {
      if (*s != '%')  /* no conversion specifier? */
        _luaL_addchar(&b, *s++);
      else {
        size_t reslen;
        char buff[200];  /* should be big enough for any conversion result */
        s = _checkoption(L, s + 1, cc);
        reslen = strftime(buff, sizeof(buff), cc, stm);
        _luaL_addlstring(&b, buff, reslen);
      }
    }
    _luaL_pushresult(&b);
  }
  return 1;
}


static int _os_time (_lua_State *L) {
  time_t t;
  if (_lua_isnoneornil(L, 1))  /* called without args? */
    t = time(NULL);  /* get current time */
  else {
    struct tm ts;
    _luaL_checktype(L, 1, _LUA_TTABLE);
    _lua_settop(L, 1);  /* make sure table is at the top */
    ts.tm_sec = _getfield(L, "sec", 0);
    ts.tm_min = _getfield(L, "min", 0);
    ts.tm_hour = _getfield(L, "hour", 12);
    ts.tm_mday = _getfield(L, "day", -1);
    ts.tm_mon = _getfield(L, "month", -1) - 1;
    ts.tm_year = _getfield(L, "year", -1) - 1900;
    ts.tm_isdst = _getboolfield(L, "isdst");
    t = mktime(&ts);
  }
  if (t != (time_t)(_l_timet)t)
    _luaL_error(L, "time result cannot be represented in this Lua installation");
  else if (t == (time_t)(-1))
    _lua_pushnil(L);
  else
    _l_pushtime(L, t);
  return 1;
}


static int _os_difftime (_lua_State *L) {
  time_t t1 = _l_checktime(L, 1);
  time_t t2 = _l_checktime(L, 2);
  _lua_pushnumber(L, (_lua_Number)difftime(t1, t2));
  return 1;
}

/* }====================================================== */


static int _os_setlocale (_lua_State *L) {
  static const int cat[] = {LC_ALL, LC_COLLATE, LC_CTYPE, LC_MONETARY,
                      LC_NUMERIC, LC_TIME};
  static const char *const catnames[] = {"all", "collate", "ctype", "monetary",
     "numeric", "time", NULL};
  const char *l = _luaL_optstring(L, 1, NULL);
  int op = _luaL_checkoption(L, 2, "all", catnames);
  _lua_pushstring(L, setlocale(cat[op], l));
  return 1;
}


static int _os_exit (_lua_State *L) {
  int status;
  if (_lua_isboolean(L, 1))
    status = (_lua_toboolean(L, 1) ? EXIT_SUCCESS : EXIT_FAILURE);
  else
    status = (int)_luaL_optinteger(L, 1, EXIT_SUCCESS);
  if (_lua_toboolean(L, 2))
    _lua_close(L);
  if (L) exit(status);  /* 'if' to avoid warnings for unreachable 'return' */
  return 0;
}


static const _luaL_Reg _syslib[] = {
  {"clock",     _os_clock},
  {"date",      _os_date},
  {"difftime",  _os_difftime},
  {"execute",   _os_execute},
  {"exit",      _os_exit},
  {"getenv",    _os_getenv},
  {"remove",    _os_remove},
  {"rename",    _os_rename},
  {"setlocale", _os_setlocale},
  {"time",      _os_time},
  {"tmpname",   _os_tmpname},
  {NULL, NULL}
};

/* }====================================================== */



_LUAMOD_API int _luaopen_os (_lua_State *L) {
  _luaL_newlib(L, _syslib);
  return 1;
}

