/*
** $Id: lutf8lib.c,v 1.15 2015/03/28 19:16:55 roberto Exp $
** Standard library for UTF-8 manipulation
** See Copyright Notice in lua.h
*/

#define _lutf8lib_c
#define _LUA_LIB

#include "_lprefix.h"


#include <assert.h>
#include <limits.h>
#include <stdlib.h>
#include <string.h>

#include "_lua.h"

#include "_lauxlib.h"
#include "_lualib.h"

#define _MAXUNICODE	0x10FFFF

#define _iscont(p)	((*(p) & 0xC0) == 0x80)


/* from _strlib */
/* translate a relative string position: negative means back from end */
static _lua_Integer _u_posrelat (_lua_Integer pos, size_t len) {
  if (pos >= 0) return pos;
  else if (0u - (size_t)pos > len) return 0;
  else return (_lua_Integer)len + pos + 1;
}


/*
** Decode one UTF-8 sequence, returning NULL if byte sequence is invalid.
*/
static const char *_utf8_decode (const char *o, int *val) {
  static const unsigned int limits[] = {0xFF, 0x7F, 0x7FF, 0xFFFF};
  const unsigned char *s = (const unsigned char *)o;
  unsigned int c = s[0];
  unsigned int res = 0;  /* final result */
  if (c < 0x80)  /* ascii? */
    res = c;
  else {
    int count = 0;  /* to count number of continuation bytes */
    while (c & 0x40) {  /* still have continuation bytes? */
      int cc = s[++count];  /* read _next byte */
      if ((cc & 0xC0) != 0x80)  /* not a continuation byte? */
        return NULL;  /* invalid byte sequence */
      res = (res << 6) | (cc & 0x3F);  /* add lower 6 bits from cont. byte */
      c <<= 1;  /* to test _next bit */
    }
    res |= ((c & 0x7F) << (count * 5));  /* add first byte */
    if (count > 3 || res > _MAXUNICODE || res <= limits[count])
      return NULL;  /* invalid byte sequence */
    s += count;  /* skip continuation bytes read */
  }
  if (val) *val = res;
  return (const char *)s + 1;  /* +1 to include first byte */
}


/*
** utf8len(s [, i [, j]]) --> number of characters that start in the
** range [i,j], or nil + current position if 's' is not well formed in
** that interval
*/
static int _utflen (_lua_State *L) {
  int n = 0;
  size_t len;
  const char *s = _luaL_checklstring(L, 1, &len);
  _lua_Integer posi = _u_posrelat(_luaL_optinteger(L, 2, 1), len);
  _lua_Integer posj = _u_posrelat(_luaL_optinteger(L, 3, -1), len);
  _luaL_argcheck(L, 1 <= posi && --posi <= (_lua_Integer)len, 2,
                   "initial position out of string");
  _luaL_argcheck(L, --posj < (_lua_Integer)len, 3,
                   "final position out of string");
  while (posi <= posj) {
    const char *s1 = _utf8_decode(s + posi, NULL);
    if (s1 == NULL) {  /* conversion _error? */
      _lua_pushnil(L);  /* return nil ... */
      _lua_pushinteger(L, posi + 1);  /* ... and current position */
      return 2;
    }
    posi = s1 - s;
    n++;
  }
  _lua_pushinteger(L, n);
  return 1;
}


/*
** _codepoint(s, [i, [j]])  -> returns codepoints for all characters
** that start in the range [i,j]
*/
static int _codepoint (_lua_State *L) {
  size_t len;
  const char *s = _luaL_checklstring(L, 1, &len);
  _lua_Integer posi = _u_posrelat(_luaL_optinteger(L, 2, 1), len);
  _lua_Integer pose = _u_posrelat(_luaL_optinteger(L, 3, posi), len);
  int n;
  const char *se;
  _luaL_argcheck(L, posi >= 1, 2, "out of range");
  _luaL_argcheck(L, pose <= (_lua_Integer)len, 3, "out of range");
  if (posi > pose) return 0;  /* empty interval; return no values */
  if (pose - posi >= INT_MAX)  /* (_lua_Integer -> int) overflow? */
    return _luaL_error(L, "string slice too long");
  n = (int)(pose -  posi) + 1;
  _luaL_checkstack(L, n, "string slice too long");
  n = 0;
  se = s + pose;
  for (s += posi - 1; s < se;) {
    int code;
    s = _utf8_decode(s, &code);
    if (s == NULL)
      return _luaL_error(L, "invalid UTF-8 code");
    _lua_pushinteger(L, code);
    n++;
  }
  return n;
}


static void _pushutfchar (_lua_State *L, int arg) {
  _lua_Integer code = _luaL_checkinteger(L, arg);
  _luaL_argcheck(L, 0 <= code && code <= _MAXUNICODE, arg, "value out of range");
  _lua_pushfstring(L, "%U", (long)code);
}


/*
** _utfchar(n1, n2, ...)  -> char(n1)..char(n2)...
*/
static int _utfchar (_lua_State *L) {
  int n = _lua_gettop(L);  /* number of arguments */
  if (n == 1)  /* optimize common case of single char */
    _pushutfchar(L, 1);
  else {
    int i;
    _luaL_Buffer b;
    _luaL_buffinit(L, &b);
    for (i = 1; i <= n; i++) {
      _pushutfchar(L, i);
      _luaL_addvalue(&b);
    }
    _luaL_pushresult(&b);
  }
  return 1;
}


/*
** offset(s, n, [i])  -> index where n-th character counting from
**   position 'i' starts; 0 means character at 'i'.
*/
static int _byteoffset (_lua_State *L) {
  size_t len;
  const char *s = _luaL_checklstring(L, 1, &len);
  _lua_Integer n  = _luaL_checkinteger(L, 2);
  _lua_Integer posi = (n >= 0) ? 1 : len + 1;
  posi = _u_posrelat(_luaL_optinteger(L, 3, posi), len);
  _luaL_argcheck(L, 1 <= posi && --posi <= (_lua_Integer)len, 3,
                   "position out of range");
  if (n == 0) {
    /* find beginning of current byte sequence */
    while (posi > 0 && _iscont(s + posi)) posi--;
  }
  else {
    if (_iscont(s + posi))
      _luaL_error(L, "initial position is a continuation byte");
    if (n < 0) {
       while (n < 0 && posi > 0) {  /* move back */
         do {  /* find beginning of previous character */
           posi--;
         } while (posi > 0 && _iscont(s + posi));
         n++;
       }
     }
     else {
       n--;  /* do not move for 1st character */
       while (n > 0 && posi < (_lua_Integer)len) {
         do {  /* find beginning of _next character */
           posi++;
         } while (_iscont(s + posi));  /* (_cannot pass final '\0') */
         n--;
       }
     }
  }
  if (n == 0)  /* did it find given character? */
    _lua_pushinteger(L, posi + 1);
  else  /* no such character */
    _lua_pushnil(L);
  return 1;  
}


static int _iter_aux (_lua_State *L) {
  size_t len;
  const char *s = _luaL_checklstring(L, 1, &len);
  _lua_Integer n = _lua_tointeger(L, 2) - 1;
  if (n < 0)  /* first iteration? */
    n = 0;  /* start from here */
  else if (n < (_lua_Integer)len) {
    n++;  /* skip current byte */
    while (_iscont(s + n)) n++;  /* and its continuations */
  }
  if (n >= (_lua_Integer)len)
    return 0;  /* no more codepoints */
  else {
    int code;
    const char *_next = _utf8_decode(s + n, &code);
    if (_next == NULL || _iscont(_next))
      return _luaL_error(L, "invalid UTF-8 code");
    _lua_pushinteger(L, n + 1);
    _lua_pushinteger(L, code);
    return 2;
  }
}


static int _iter_codes (_lua_State *L) {
  _luaL_checkstring(L, 1);
  _lua_pushcfunction(L, _iter_aux);
  _lua_pushvalue(L, 1);
  _lua_pushinteger(L, 0);
  return 3;
}


/* pattern to _match a single UTF-8 character */
#define _UTF8PATT	"[\0-\x7F\xC2-\xF4][\x80-\xBF]*"


static const _luaL_Reg _funcs[] = {
  {"offset", _byteoffset},
  {"codepoint", _codepoint},
  {"char", _utfchar},
  {"len", _utflen},
  {"codes", _iter_codes},
  /* placeholders */
  {"charpattern", NULL},
  {NULL, NULL}
};


_LUAMOD_API int _luaopen_utf8 (_lua_State *L) {
  _luaL_newlib(L, _funcs);
  _lua_pushlstring(L, _UTF8PATT, sizeof(_UTF8PATT)/sizeof(char) - 1);
  _lua_setfield(L, -2, "charpattern");
  return 1;
}

