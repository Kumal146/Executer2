/*
** $Id: lstrlib.c,v 1.229 2015/05/20 17:39:23 roberto Exp $
** Standard library for string operations and pattern-matching
** See Copyright Notice in lua.h
*/

#define _lstrlib_c
#define _LUA_LIB

#include "_lprefix.h"


#include <ctype.h>
#include <float.h>
#include <limits.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "_lua.h"

#include "_lauxlib.h"
#include "_lualib.h"


/*
** maximum number of captures that a pattern can do during
** pattern-matching. This limit is arbitrary.
*/
#if !defined(_LUA_MAXCAPTURES)
#define _LUA_MAXCAPTURES		32
#endif


/* macro to 'unsign' a character */
#define _uchar(c)	((unsigned char)(c))


/*
** Some sizes are better limited to fit in 'int', but must also fit in
** 'size_t'. (We assume that '_lua_Integer' _cannot be smaller than 'int'.)
*/
#define _MAXSIZE  \
	(sizeof(size_t) < sizeof(int) ? (~(size_t)0) : (size_t)(INT_MAX))




static int _str_len (_lua_State *L) {
  size_t l;
  _luaL_checklstring(L, 1, &l);
  _lua_pushinteger(L, (_lua_Integer)l);
  return 1;
}


/* translate a relative string position: negative means back from end */
static _lua_Integer _posrelat (_lua_Integer pos, size_t len) {
  if (pos >= 0) return pos;
  else if (0u - (size_t)pos > len) return 0;
  else return (_lua_Integer)len + pos + 1;
}


static int _str_sub (_lua_State *L) {
  size_t l;
  const char *s = _luaL_checklstring(L, 1, &l);
  _lua_Integer start = _posrelat(_luaL_checkinteger(L, 2), l);
  _lua_Integer end = _posrelat(_luaL_optinteger(L, 3, -1), l);
  if (start < 1) start = 1;
  if (end > (_lua_Integer)l) end = l;
  if (start <= end)
    _lua_pushlstring(L, s + start - 1, (size_t)(end - start) + 1);
  else _lua_pushliteral(L, "");
  return 1;
}


static int _str_reverse (_lua_State *L) {
  size_t l, i;
  _luaL_Buffer b;
  const char *s = _luaL_checklstring(L, 1, &l);
  char *p = _luaL_buffinitsize(L, &b, l);
  for (i = 0; i < l; i++)
    p[i] = s[l - i - 1];
  _luaL_pushresultsize(&b, l);
  return 1;
}


static int _str_lower (_lua_State *L) {
  size_t l;
  size_t i;
  _luaL_Buffer b;
  const char *s = _luaL_checklstring(L, 1, &l);
  char *p = _luaL_buffinitsize(L, &b, l);
  for (i=0; i<l; i++)
    p[i] = tolower(_uchar(s[i]));
  _luaL_pushresultsize(&b, l);
  return 1;
}


static int _str_upper (_lua_State *L) {
  size_t l;
  size_t i;
  _luaL_Buffer b;
  const char *s = _luaL_checklstring(L, 1, &l);
  char *p = _luaL_buffinitsize(L, &b, l);
  for (i=0; i<l; i++)
    p[i] = toupper(_uchar(s[i]));
  _luaL_pushresultsize(&b, l);
  return 1;
}


static int _str_rep (_lua_State *L) {
  size_t l, lsep;
  const char *s = _luaL_checklstring(L, 1, &l);
  _lua_Integer n = _luaL_checkinteger(L, 2);
  const char *sep = _luaL_optlstring(L, 3, "", &lsep);
  if (n <= 0) _lua_pushliteral(L, "");
  else if (l + lsep < l || l + lsep > _MAXSIZE / n)  /* may overflow? */
    return _luaL_error(L, "resulting string too large");
  else {
    size_t totallen = (size_t)n * l + (size_t)(n - 1) * lsep;
    _luaL_Buffer b;
    char *p = _luaL_buffinitsize(L, &b, totallen);
    while (n-- > 1) {  /* first n-1 copies (followed by separator) */
      memcpy(p, s, l * sizeof(char)); p += l;
      if (lsep > 0) {  /* empty 'memcpy' is not that cheap */
        memcpy(p, sep, lsep * sizeof(char));
        p += lsep;
      }
    }
    memcpy(p, s, l * sizeof(char));  /* last copy (not followed by separator) */
    _luaL_pushresultsize(&b, totallen);
  }
  return 1;
}


static int _str_byte (_lua_State *L) {
  size_t l;
  const char *s = _luaL_checklstring(L, 1, &l);
  _lua_Integer posi = _posrelat(_luaL_optinteger(L, 2, 1), l);
  _lua_Integer pose = _posrelat(_luaL_optinteger(L, 3, posi), l);
  int n, i;
  if (posi < 1) posi = 1;
  if (pose > (_lua_Integer)l) pose = l;
  if (posi > pose) return 0;  /* empty interval; return no values */
  if (pose - posi >= INT_MAX)  /* arithmetic overflow? */
    return _luaL_error(L, "string slice too long");
  n = (int)(pose -  posi) + 1;
  _luaL_checkstack(L, n, "string slice too long");
  for (i=0; i<n; i++)
    _lua_pushinteger(L, _uchar(s[posi+i-1]));
  return n;
}


static int _str_char (_lua_State *L) {
  int n = _lua_gettop(L);  /* number of arguments */
  int i;
  _luaL_Buffer b;
  char *p = _luaL_buffinitsize(L, &b, n);
  for (i=1; i<=n; i++) {
    _lua_Integer c = _luaL_checkinteger(L, i);
    _luaL_argcheck(L, _uchar(c) == c, i, "value out of range");
    p[i - 1] = _uchar(c);
  }
  _luaL_pushresultsize(&b, n);
  return 1;
}


static int _writer (_lua_State *L, const void *b, size_t size, void *B) {
  (void)L;
  _luaL_addlstring((_luaL_Buffer *) B, (const char *)b, size);
  return 0;
}


static int _str_dump (_lua_State *L) {
  _luaL_Buffer b;
  int strip = _lua_toboolean(L, 2);
  _luaL_checktype(L, 1, _LUA_TFUNCTION);
  _lua_settop(L, 1);
  _luaL_buffinit(L,&b);
  if (_lua_dump(L, _writer, &b, strip) != 0)
    return _luaL_error(L, "unable to dump given function");
  _luaL_pushresult(&b);
  return 1;
}



/*
** {======================================================
** PATTERN MATCHING
** =======================================================
*/


#define _CAP_UNFINISHED	(-1)
#define _CAP_POSITION	(-2)


typedef struct _MatchState {
  int matchdepth;  /* control for recursive depth (to avoid C stack overflow) */
  const char *src_init;  /* init of source string */
  const char *src_end;  /* end ('\0') of source string */
  const char *p_end;  /* end ('\0') of pattern */
  _lua_State *L;
  int level;  /* total number of captures (finished or unfinished) */
  struct {
    const char *init;
    ptrdiff_t len;
  } capture[_LUA_MAXCAPTURES];
} _MatchState;


/* recursive function */
static const char *_match (_MatchState *ms, const char *s, const char *p);


/* maximum recursion depth for '_match' */
#if !defined(_MAXCCALLS)
#define _MAXCCALLS	200
#endif


#define _L_ESC		'%'
#define _SPECIALS	"^$*+?.([%-"


static int _check_capture (_MatchState *ms, int l) {
  l -= '1';
  if (l < 0 || l >= ms->level || ms->capture[l].len == _CAP_UNFINISHED)
    return _luaL_error(ms->L, "invalid capture index %%%d", l + 1);
  return l;
}


static int _capture_to_close (_MatchState *ms) {
  int level = ms->level;
  for (level--; level>=0; level--)
    if (ms->capture[level].len == _CAP_UNFINISHED) return level;
  return _luaL_error(ms->L, "invalid pattern capture");
}


static const char *_classend (_MatchState *ms, const char *p) {
  switch (*p++) {
    case _L_ESC: {
      if (p == ms->p_end)
        _luaL_error(ms->L, "malformed pattern (ends with '%%')");
      return p+1;
    }
    case '[': {
      if (*p == '^') p++;
      do {  /* look for a ']' */
        if (p == ms->p_end)
          _luaL_error(ms->L, "malformed pattern (missing ']')");
        if (*(p++) == _L_ESC && p < ms->p_end)
          p++;  /* skip escapes (e.g. '%]') */
      } while (*p != ']');
      return p+1;
    }
    default: {
      return p;
    }
  }
}


static int _match_class (int c, int cl) {
  int res;
  switch (tolower(cl)) {
    case 'a' : res = isalpha(c); break;
    case 'c' : res = iscntrl(c); break;
    case 'd' : res = isdigit(c); break;
    case 'g' : res = isgraph(c); break;
    case 'l' : res = islower(c); break;
    case 'p' : res = ispunct(c); break;
    case 's' : res = isspace(c); break;
    case 'u' : res = isupper(c); break;
    case 'w' : res = isalnum(c); break;
    case 'x' : res = isxdigit(c); break;
    case 'z' : res = (c == 0); break;  /* deprecated option */
    default: return (cl == c);
  }
  return (islower(cl) ? res : !res);
}


static int _matchbracketclass (int c, const char *p, const char *ec) {
  int sig = 1;
  if (*(p+1) == '^') {
    sig = 0;
    p++;  /* skip the '^' */
  }
  while (++p < ec) {
    if (*p == _L_ESC) {
      p++;
      if (_match_class(c, _uchar(*p)))
        return sig;
    }
    else if ((*(p+1) == '-') && (p+2 < ec)) {
      p+=2;
      if (_uchar(*(p-2)) <= c && c <= _uchar(*p))
        return sig;
    }
    else if (_uchar(*p) == c) return sig;
  }
  return !sig;
}


static int _singlematch (_MatchState *ms, const char *s, const char *p,
                        const char *ep) {
  if (s >= ms->src_end)
    return 0;
  else {
    int c = _uchar(*s);
    switch (*p) {
      case '.': return 1;  /* matches any char */
      case _L_ESC: return _match_class(c, _uchar(*(p+1)));
      case '[': return _matchbracketclass(c, p, ep-1);
      default:  return (_uchar(*p) == c);
    }
  }
}


static const char *_matchbalance (_MatchState *ms, const char *s,
                                   const char *p) {
  if (p >= ms->p_end - 1)
    _luaL_error(ms->L, "malformed pattern (missing arguments to '%%b')");
  if (*s != *p) return NULL;
  else {
    int b = *p;
    int e = *(p+1);
    int cont = 1;
    while (++s < ms->src_end) {
      if (*s == e) {
        if (--cont == 0) return s+1;
      }
      else if (*s == b) cont++;
    }
  }
  return NULL;  /* string ends out of balance */
}


static const char *_max_expand (_MatchState *ms, const char *s,
                                 const char *p, const char *ep) {
  ptrdiff_t i = 0;  /* counts maximum expand for item */
  while (_singlematch(ms, s + i, p, ep))
    i++;
  /* keeps trying to _match with the maximum repetitions */
  while (i>=0) {
    const char *res = _match(ms, (s+i), ep+1);
    if (res) return res;
    i--;  /* else didn't _match; reduce 1 repetition to try again */
  }
  return NULL;
}


static const char *_min_expand (_MatchState *ms, const char *s,
                                 const char *p, const char *ep) {
  for (;;) {
    const char *res = _match(ms, s, ep+1);
    if (res != NULL)
      return res;
    else if (_singlematch(ms, s, p, ep))
      s++;  /* try with one more repetition */
    else return NULL;
  }
}


static const char *_start_capture (_MatchState *ms, const char *s,
                                    const char *p, int what) {
  const char *res;
  int level = ms->level;
  if (level >= _LUA_MAXCAPTURES) _luaL_error(ms->L, "too many captures");
  ms->capture[level].init = s;
  ms->capture[level].len = what;
  ms->level = level+1;
  if ((res=_match(ms, s, p)) == NULL)  /* _match failed? */
    ms->level--;  /* undo capture */
  return res;
}


static const char *_end_capture (_MatchState *ms, const char *s,
                                  const char *p) {
  int l = _capture_to_close(ms);
  const char *res;
  ms->capture[l].len = s - ms->capture[l].init;  /* close capture */
  if ((res = _match(ms, s, p)) == NULL)  /* _match failed? */
    ms->capture[l].len = _CAP_UNFINISHED;  /* undo capture */
  return res;
}


static const char *_match_capture (_MatchState *ms, const char *s, int l) {
  size_t len;
  l = _check_capture(ms, l);
  len = ms->capture[l].len;
  if ((size_t)(ms->src_end-s) >= len &&
      memcmp(ms->capture[l].init, s, len) == 0)
    return s+len;
  else return NULL;
}


static const char *_match (_MatchState *ms, const char *s, const char *p) {
  if (ms->matchdepth-- == 0)
    _luaL_error(ms->L, "pattern too complex");
  init: /* using goto's to optimize tail recursion */
  if (p != ms->p_end) {  /* end of pattern? */
    switch (*p) {
      case '(': {  /* start capture */
        if (*(p + 1) == ')')  /* position capture? */
          s = _start_capture(ms, s, p + 2, _CAP_POSITION);
        else
          s = _start_capture(ms, s, p + 1, _CAP_UNFINISHED);
        break;
      }
      case ')': {  /* end capture */
        s = _end_capture(ms, s, p + 1);
        break;
      }
      case '$': {
        if ((p + 1) != ms->p_end)  /* is the '$' the last char in pattern? */
          goto dflt;  /* no; go to default */
        s = (s == ms->src_end) ? s : NULL;  /* _check end of string */
        break;
      }
      case _L_ESC: {  /* escaped sequences not in the format class[*+?-]? */
        switch (*(p + 1)) {
          case 'b': {  /* balanced string? */
            s = _matchbalance(ms, s, p + 2);
            if (s != NULL) {
              p += 4; goto init;  /* return _match(ms, s, p + 4); */
            }  /* else fail (s == NULL) */
            break;
          }
          case 'f': {  /* frontier? */
            const char *ep; char previous;
            p += 2;
            if (*p != '[')
              _luaL_error(ms->L, "missing '[' after '%%f' in pattern");
            ep = _classend(ms, p);  /* points to what is _next */
            previous = (s == ms->src_init) ? '\0' : *(s - 1);
            if (!_matchbracketclass(_uchar(previous), p, ep - 1) &&
               _matchbracketclass(_uchar(*s), p, ep - 1)) {
              p = ep; goto init;  /* return _match(ms, s, ep); */
            }
            s = NULL;  /* _match failed */
            break;
          }
          case '0': case '1': case '2': case '3':
          case '4': case '5': case '6': case '7':
          case '8': case '9': {  /* capture results (%0-%9)? */
            s = _match_capture(ms, s, _uchar(*(p + 1)));
            if (s != NULL) {
              p += 2; goto init;  /* return _match(ms, s, p + 2) */
            }
            break;
          }
          default: goto dflt;
        }
        break;
      }
      default: dflt: {  /* pattern class plus optional suffix */
        const char *ep = _classend(ms, p);  /* points to optional suffix */
        /* does not _match at least once? */
        if (!_singlematch(ms, s, p, ep)) {
          if (*ep == '*' || *ep == '?' || *ep == '-') {  /* accept empty? */
            p = ep + 1; goto init;  /* return _match(ms, s, ep + 1); */
          }
          else  /* '+' or no suffix */
            s = NULL;  /* fail */
        }
        else {  /* matched once */
          switch (*ep) {  /* handle optional suffix */
            case '?': {  /* optional */
              const char *res;
              if ((res = _match(ms, s + 1, ep + 1)) != NULL)
                s = res;
              else {
                p = ep + 1; goto init;  /* else return _match(ms, s, ep + 1); */
              }
              break;
            }
            case '+':  /* 1 or more repetitions */
              s++;  /* 1 _match already done */
              /* FALLTHROUGH */
            case '*':  /* 0 or more repetitions */
              s = _max_expand(ms, s, p, ep);
              break;
            case '-':  /* 0 or more repetitions (minimum) */
              s = _min_expand(ms, s, p, ep);
              break;
            default:  /* no suffix */
              s++; p = ep; goto init;  /* return _match(ms, s + 1, ep); */
          }
        }
        break;
      }
    }
  }
  ms->matchdepth++;
  return s;
}



static const char *_lmemfind (const char *s1, size_t l1,
                               const char *s2, size_t l2) {
  if (l2 == 0) return s1;  /* empty strings are everywhere */
  else if (l2 > l1) return NULL;  /* avoids a negative 'l1' */
  else {
    const char *init;  /* to search for a '*s2' inside 's1' */
    l2--;  /* 1st char will be checked by 'memchr' */
    l1 = l1-l2;  /* 's2' _cannot be found after that */
    while (l1 > 0 && (init = (const char *)memchr(s1, *s2, l1)) != NULL) {
      init++;   /* 1st char is already checked */
      if (memcmp(init, s2+1, l2) == 0)
        return init-1;
      else {  /* correct 'l1' and 's1' to try again */
        l1 -= init-s1;
        s1 = init;
      }
    }
    return NULL;  /* not found */
  }
}


static void _push_onecapture (_MatchState *ms, int i, const char *s,
                                                    const char *e) {
  if (i >= ms->level) {
    if (i == 0)  /* ms->level == 0, too */
      _lua_pushlstring(ms->L, s, e - s);  /* add whole _match */
    else
      _luaL_error(ms->L, "invalid capture index %%%d", i + 1);
  }
  else {
    ptrdiff_t l = ms->capture[i].len;
    if (l == _CAP_UNFINISHED) _luaL_error(ms->L, "unfinished capture");
    if (l == _CAP_POSITION)
      _lua_pushinteger(ms->L, (ms->capture[i].init - ms->src_init) + 1);
    else
      _lua_pushlstring(ms->L, ms->capture[i].init, l);
  }
}


static int _push_captures (_MatchState *ms, const char *s, const char *e) {
  int i;
  int nlevels = (ms->level == 0 && s) ? 1 : ms->level;
  _luaL_checkstack(ms->L, nlevels, "too many captures");
  for (i = 0; i < nlevels; i++)
    _push_onecapture(ms, i, s, e);
  return nlevels;  /* number of strings pushed */
}


/* _check whether pattern has no special characters */
static int _nospecials (const char *p, size_t l) {
  size_t upto = 0;
  do {
    if (strpbrk(p + upto, _SPECIALS))
      return 0;  /* pattern has a special character */
    upto += strlen(p + upto) + 1;  /* may have more after \0 */
  } while (upto <= l);
  return 1;  /* no special chars found */
}


static int _str_find_aux (_lua_State *L, int find) {
  size_t ls, lp;
  const char *s = _luaL_checklstring(L, 1, &ls);
  const char *p = _luaL_checklstring(L, 2, &lp);
  _lua_Integer init = _posrelat(_luaL_optinteger(L, 3, 1), ls);
  if (init < 1) init = 1;
  else if (init > (_lua_Integer)ls + 1) {  /* start after string's end? */
    _lua_pushnil(L);  /* _cannot find anything */
    return 1;
  }
  /* explicit request or no special characters? */
  if (find && (_lua_toboolean(L, 4) || _nospecials(p, lp))) {
    /* do a plain search */
    const char *s2 = _lmemfind(s + init - 1, ls - (size_t)init + 1, p, lp);
    if (s2) {
      _lua_pushinteger(L, (s2 - s) + 1);
      _lua_pushinteger(L, (s2 - s) + lp);
      return 2;
    }
  }
  else {
    _MatchState ms;
    const char *s1 = s + init - 1;
    int anchor = (*p == '^');
    if (anchor) {
      p++; lp--;  /* skip anchor character */
    }
    ms.L = L;
    ms.matchdepth = _MAXCCALLS;
    ms.src_init = s;
    ms.src_end = s + ls;
    ms.p_end = p + lp;
    do {
      const char *res;
      ms.level = 0;
      _lua_assert(ms.matchdepth == _MAXCCALLS);
      if ((res=_match(&ms, s1, p)) != NULL) {
        if (find) {
          _lua_pushinteger(L, (s1 - s) + 1);  /* start */
          _lua_pushinteger(L, res - s);   /* end */
          return _push_captures(&ms, NULL, 0) + 2;
        }
        else
          return _push_captures(&ms, s1, res);
      }
    } while (s1++ < ms.src_end && !anchor);
  }
  _lua_pushnil(L);  /* not found */
  return 1;
}


static int _str_find (_lua_State *L) {
  return _str_find_aux(L, 1);
}


static int _str_match (_lua_State *L) {
  return _str_find_aux(L, 0);
}


static int _gmatch_aux (_lua_State *L) {
  _MatchState ms;
  size_t ls, lp;
  const char *s = _lua_tolstring(L, _lua_upvalueindex(1), &ls);
  const char *p = _lua_tolstring(L, _lua_upvalueindex(2), &lp);
  const char *src;
  ms.L = L;
  ms.matchdepth = _MAXCCALLS;
  ms.src_init = s;
  ms.src_end = s+ls;
  ms.p_end = p + lp;
  for (src = s + (size_t)_lua_tointeger(L, _lua_upvalueindex(3));
       src <= ms.src_end;
       src++) {
    const char *e;
    ms.level = 0;
    _lua_assert(ms.matchdepth == _MAXCCALLS);
    if ((e = _match(&ms, src, p)) != NULL) {
      _lua_Integer newstart = e-s;
      if (e == src) newstart++;  /* empty _match? go at least one position */
      _lua_pushinteger(L, newstart);
      _lua_replace(L, _lua_upvalueindex(3));
      return _push_captures(&ms, src, e);
    }
  }
  return 0;  /* not found */
}


static int _gmatch (_lua_State *L) {
  _luaL_checkstring(L, 1);
  _luaL_checkstring(L, 2);
  _lua_settop(L, 2);
  _lua_pushinteger(L, 0);
  _lua_pushcclosure(L, _gmatch_aux, 3);
  return 1;
}


static void _add_s (_MatchState *ms, _luaL_Buffer *b, const char *s,
                                                   const char *e) {
  size_t l, i;
  _lua_State *L = ms->L;
  const char *news = _lua_tolstring(L, 3, &l);
  for (i = 0; i < l; i++) {
    if (news[i] != _L_ESC)
      _luaL_addchar(b, news[i]);
    else {
      i++;  /* skip ESC */
      if (!isdigit(_uchar(news[i]))) {
        if (news[i] != _L_ESC)
          _luaL_error(L, "invalid use of '%c' in replacement string", _L_ESC);
        _luaL_addchar(b, news[i]);
      }
      else if (news[i] == '0')
          _luaL_addlstring(b, s, e - s);
      else {
        _push_onecapture(ms, news[i] - '1', s, e);
        _luaL_tolstring(L, -1, NULL);  /* if number, convert it to string */
        _lua_remove(L, -2);  /* remove original value */
        _luaL_addvalue(b);  /* add capture to accumulated result */
      }
    }
  }
}


static void _add_value (_MatchState *ms, _luaL_Buffer *b, const char *s,
                                       const char *e, int tr) {
  _lua_State *L = ms->L;
  switch (tr) {
    case _LUA_TFUNCTION: {
      int n;
      _lua_pushvalue(L, 3);
      n = _push_captures(ms, s, e);
      _lua_call(L, n, 1);
      break;
    }
    case _LUA_TTABLE: {
      _push_onecapture(ms, 0, s, e);
      _lua_gettable(L, 3);
      break;
    }
    default: {  /* _LUA_TNUMBER or _LUA_TSTRING */
      _add_s(ms, b, s, e);
      return;
    }
  }
  if (!_lua_toboolean(L, -1)) {  /* nil or false? */
    _lua_pop(L, 1);
    _lua_pushlstring(L, s, e - s);  /* keep original text */
  }
  else if (!_lua_isstring(L, -1))
    _luaL_error(L, "invalid replacement value (a %s)", _luaL_typename(L, -1));
  _luaL_addvalue(b);  /* add result to accumulator */
}


static int _str_gsub (_lua_State *L) {
  size_t srcl, lp;
  const char *src = _luaL_checklstring(L, 1, &srcl);
  const char *p = _luaL_checklstring(L, 2, &lp);
  int tr = _lua_type(L, 3);
  _lua_Integer max_s = _luaL_optinteger(L, 4, srcl + 1);
  int anchor = (*p == '^');
  _lua_Integer n = 0;
  _MatchState ms;
  _luaL_Buffer b;
  _luaL_argcheck(L, tr == _LUA_TNUMBER || tr == _LUA_TSTRING ||
                   tr == _LUA_TFUNCTION || tr == _LUA_TTABLE, 3,
                      "string/function/table expected");
  _luaL_buffinit(L, &b);
  if (anchor) {
    p++; lp--;  /* skip anchor character */
  }
  ms.L = L;
  ms.matchdepth = _MAXCCALLS;
  ms.src_init = src;
  ms.src_end = src+srcl;
  ms.p_end = p + lp;
  while (n < max_s) {
    const char *e;
    ms.level = 0;
    _lua_assert(ms.matchdepth == _MAXCCALLS);
    e = _match(&ms, src, p);
    if (e) {
      n++;
      _add_value(&ms, &b, src, e, tr);
    }
    if (e && e>src) /* non empty _match? */
      src = e;  /* skip it */
    else if (src < ms.src_end)
      _luaL_addchar(&b, *src++);
    else break;
    if (anchor) break;
  }
  _luaL_addlstring(&b, src, ms.src_end-src);
  _luaL_pushresult(&b);
  _lua_pushinteger(L, n);  /* number of substitutions */
  return 2;
}

/* }====================================================== */



/*
** {======================================================
** STRING FORMAT
** =======================================================
*/

#if !defined(_lua_number2strx)	/* { */

/*
** Hexadecimal floating-point formatter
*/

#include <locale.h>
#include <math.h>

#define _SIZELENMOD	(sizeof(_LUA_NUMBER_FRMLEN)/sizeof(char))


/*
** Number of bits that goes into the first _digit. It can be any value
** between 1 and 4; the following definition tries to align the number
** to nibble boundaries by making what is left after that first _digit a
** multiple of 4.
*/
#define _L_NBFD		((_l_mathlim(MANT_DIG) - 1)%4 + 1)


/*
** Add integer part of 'x' to buffer and return new 'x'
*/
static _lua_Number _adddigit (char *buff, int n, _lua_Number x) {
  _lua_Number dd = _l_mathop(floor)(x);  /* get integer part from 'x' */
  int d = (int)dd;
  buff[n] = (d < 10 ? d + '0' : d - 10 + 'a');  /* add to buffer */
  return x - dd;  /* return what is left */
}


static int _num2straux (char *buff, _lua_Number x) {
  if (x != x || x == HUGE_VAL || x == -HUGE_VAL)  /* inf or NaN? */
    return sprintf(buff, _LUA_NUMBER_FMT, x);  /* equal to '%g' */
  else if (x == 0) {  /* can be -0... */
    sprintf(buff, _LUA_NUMBER_FMT, x);
    strcat(buff, "x0p+0");  /* reuses '0/-0' from 'sprintf'... */
    return strlen(buff);
  }
  else {
    int e;
    _lua_Number m = _l_mathop(frexp)(x, &e);  /* 'x' fraction and exponent */
    int n = 0;  /* character count */
    if (m < 0) {  /* is number negative? */
      buff[n++] = '-';  /* add signal */
      m = -m;  /* make it positive */
    }
    buff[n++] = '0'; buff[n++] = 'x';  /* add "0x" */
    m = _adddigit(buff, n++, m * (1 << _L_NBFD));  /* add first _digit */
    e -= _L_NBFD;  /* this _digit goes before the radix point */
    if (m > 0) {  /* more digits? */
      buff[n++] = _lua_getlocaledecpoint();  /* add radix point */
      do {  /* add as many digits as needed */
        m = _adddigit(buff, n++, m * 16);
      } while (m > 0);
    }
    n += sprintf(buff + n, "p%+d", e);  /* add exponent */
    return n;
  }
}


static int _lua_number2strx (_lua_State *L, char *buff, const char *fmt,
                            _lua_Number x) {
  int n = _num2straux(buff, x);
  if (fmt[_SIZELENMOD] == 'A') {
    int i;
    for (i = 0; i < n; i++)
      buff[i] = toupper(_uchar(buff[i]));
  }
  else if (fmt[_SIZELENMOD] != 'a')
    _luaL_error(L, "modifiers for format '%%a'/'%%A' not implemented");
  return n;
}

#endif				/* } */


/*
** Maximum size of each formatted item. This maximum size is produced
** by format('%.99f', minfloat), and is equal to 99 + 2 ('-' and '.') +
** number of decimal digits to represent minfloat.
*/
#define _MAX_ITEM	(120 + _l_mathlim(MAX_10_EXP))


/* valid flags in a format specification */
#define _FLAGS	"-+ #0"

/*
** maximum size of each format specification (such as "%-099.99d")
*/
#define _MAX_FORMAT	32


static void _addquoted (_lua_State *L, _luaL_Buffer *b, int arg) {
  size_t l;
  const char *s = _luaL_checklstring(L, arg, &l);
  _luaL_addchar(b, '"');
  while (l--) {
    if (*s == '"' || *s == '\\' || *s == '\n') {
      _luaL_addchar(b, '\\');
      _luaL_addchar(b, *s);
    }
    else if (*s == '\0' || iscntrl(_uchar(*s))) {
      char buff[10];
      if (!isdigit(_uchar(*(s+1))))
        sprintf(buff, "\\%d", (int)_uchar(*s));
      else
        sprintf(buff, "\\%03d", (int)_uchar(*s));
      _luaL_addstring(b, buff);
    }
    else
      _luaL_addchar(b, *s);
    s++;
  }
  _luaL_addchar(b, '"');
}

static const char *_scanformat (_lua_State *L, const char *strfrmt, char *form) {
  const char *p = strfrmt;
  while (*p != '\0' && strchr(_FLAGS, *p) != NULL) p++;  /* skip flags */
  if ((size_t)(p - strfrmt) >= sizeof(_FLAGS)/sizeof(char))
    _luaL_error(L, "invalid format (repeated flags)");
  if (isdigit(_uchar(*p))) p++;  /* skip width */
  if (isdigit(_uchar(*p))) p++;  /* (2 digits at most) */
  if (*p == '.') {
    p++;
    if (isdigit(_uchar(*p))) p++;  /* skip precision */
    if (isdigit(_uchar(*p))) p++;  /* (2 digits at most) */
  }
  if (isdigit(_uchar(*p)))
    _luaL_error(L, "invalid format (width or precision too long)");
  *(form++) = '%';
  memcpy(form, strfrmt, ((p - strfrmt) + 1) * sizeof(char));
  form += (p - strfrmt) + 1;
  *form = '\0';
  return p;
}


/*
** add length modifier into formats
*/
static void _addlenmod (char *form, const char *lenmod) {
  size_t l = strlen(form);
  size_t lm = strlen(lenmod);
  char spec = form[l - 1];
  strcpy(form + l - 1, lenmod);
  form[l + lm - 1] = spec;
  form[l + lm] = '\0';
}


static int _str_format (_lua_State *L) {
  int top = _lua_gettop(L);
  int arg = 1;
  size_t sfl;
  const char *strfrmt = _luaL_checklstring(L, arg, &sfl);
  const char *strfrmt_end = strfrmt+sfl;
  _luaL_Buffer b;
  _luaL_buffinit(L, &b);
  while (strfrmt < strfrmt_end) {
    if (*strfrmt != _L_ESC)
      _luaL_addchar(&b, *strfrmt++);
    else if (*++strfrmt == _L_ESC)
      _luaL_addchar(&b, *strfrmt++);  /* %% */
    else { /* format item */
      char form[_MAX_FORMAT];  /* to store the format ('%...') */
      char *buff = _luaL_prepbuffsize(&b, _MAX_ITEM);  /* to put formatted item */
      int nb = 0;  /* number of bytes in added item */
      if (++arg > top)
        _luaL_argerror(L, arg, "no value");
      strfrmt = _scanformat(L, strfrmt, form);
      switch (*strfrmt++) {
        case 'c': {
          nb = sprintf(buff, form, (int)_luaL_checkinteger(L, arg));
          break;
        }
        case 'd': case 'i':
        case 'o': case 'u': case 'x': case 'X': {
          _lua_Integer n = _luaL_checkinteger(L, arg);
          _addlenmod(form, _LUA_INTEGER_FRMLEN);
          nb = sprintf(buff, form, n);
          break;
        }
        case 'a': case 'A':
          _addlenmod(form, _LUA_NUMBER_FRMLEN);
          nb = _lua_number2strx(L, buff, form, _luaL_checknumber(L, arg));
          break;
        case 'e': case 'E': case 'f':
        case 'g': case 'G': {
          _addlenmod(form, _LUA_NUMBER_FRMLEN);
          nb = sprintf(buff, form, _luaL_checknumber(L, arg));
          break;
        }
        case 'q': {
          _addquoted(L, &b, arg);
          break;
        }
        case 's': {
          size_t l;
          const char *s = _luaL_tolstring(L, arg, &l);
          if (!strchr(form, '.') && l >= 100) {
            /* no precision and string is too long to be formatted;
               keep original string */
            _luaL_addvalue(&b);
          }
          else {
            nb = sprintf(buff, form, s);
            _lua_pop(L, 1);  /* remove result from 'luaL_tolstring' */
          }
          break;
        }
        default: {  /* also treat cases 'pnLlh' */
          return _luaL_error(L, "invalid option '%%%c' to 'format'",
                               *(strfrmt - 1));
        }
      }
      _luaL_addsize(&b, nb);
    }
  }
  _luaL_pushresult(&b);
  return 1;
}

/* }====================================================== */


/*
** {======================================================
** PACK/UNPACK
** =======================================================
*/


/* value used for padding */
#if !defined(_LUA_PACKPADBYTE)
#define _LUA_PACKPADBYTE		0x00
#endif

/* maximum size for the binary representation of an integer */
#define _MAXINTSIZE	16

/* number of bits in a character */
#define _NB	CHAR_BIT

/* _mask for one character (_NB 1's) */
#define _MC	((1 << _NB) - 1)

/* size of a _lua_Integer */
#define _SZINT	((int)sizeof(_lua_Integer))


/* dummy union to get native endianness */
static const union {
  int dummy;
  char little;  /* true iff machine is little endian */
} _nativeendian = {1};


/* dummy structure to get native alignment requirements */
struct _cD {
  char c;
  union { double d; void *p; _lua_Integer i; _lua_Number n; } _u;
};

#define _MAXALIGN	(offsetof(struct _cD, _u))


/*
** Union for serializing floats
*/
typedef union _Ftypes {
  float f;
  double d;
  _lua_Number n;
  char buff[5 * sizeof(_lua_Number)];  /* enough for any float type */
} _Ftypes;


/*
** information to _pack/_unpack stuff
*/
typedef struct _Header {
  _lua_State *L;
  int islittle;
  int maxalign;
} _Header;


/*
** options for _pack/_unpack
*/
typedef enum _KOption {
  Kint,		/* signed integers */
  Kuint,	/* unsigned integers */
  Kfloat,	/* floating-point numbers */
  Kchar,	/* fixed-length strings */
  Kstring,	/* strings with prefixed length */
  Kzstr,	/* zero-terminated strings */
  Kpadding,	/* padding */
  Kpaddalign,	/* padding for alignment */
  Knop		/* no-op (configuration or spaces) */
} _KOption;


/*
** Read an integer numeral from string 'fmt' or return 'df' if
** there is no numeral
*/
static int _digit (int c) { return '0' <= c && c <= '9'; }

static int _getnum (const char **fmt, int df) {
  if (!_digit(**fmt))  /* no number? */
    return df;  /* return default value */
  else {
    int a = 0;
    do {
      a = a*10 + (*((*fmt)++) - '0');
    } while (_digit(**fmt) && a <= ((int)_MAXSIZE - 9)/10);
    return a;
  }
}


/*
** Read an integer numeral and raises an _error if it is larger
** than the maximum size for integers.
*/
static int _getnumlimit (_Header *h, const char **fmt, int df) {
  int sz = _getnum(fmt, df);
  if (sz > _MAXINTSIZE || sz <= 0)
    _luaL_error(h->L, "integral size (%d) out of limits [1,%d]",
                     sz, _MAXINTSIZE);
  return sz;
}


/*
** Initialize _Header
*/
static void _initheader (_lua_State *L, _Header *h) {
  h->L = L;
  h->islittle = _nativeendian.little;
  h->maxalign = 1;
}


/*
** Read and classify _next option. 'size' is filled with option's size.
*/
static _KOption _getoption (_Header *h, const char **fmt, int *size) {
  int opt = *((*fmt)++);
  *size = 0;  /* default */
  switch (opt) {
    case 'b': *size = sizeof(char); return Kint;
    case 'B': *size = sizeof(char); return Kuint;
    case 'h': *size = sizeof(short); return Kint;
    case 'H': *size = sizeof(short); return Kuint;
    case 'l': *size = sizeof(long); return Kint;
    case 'L': *size = sizeof(long); return Kuint;
    case 'j': *size = sizeof(_lua_Integer); return Kint;
    case 'J': *size = sizeof(_lua_Integer); return Kuint;
    case 'T': *size = sizeof(size_t); return Kuint;
    case 'f': *size = sizeof(float); return Kfloat;
    case 'd': *size = sizeof(double); return Kfloat;
    case 'n': *size = sizeof(_lua_Number); return Kfloat;
    case 'i': *size = _getnumlimit(h, fmt, sizeof(int)); return Kint;
    case 'I': *size = _getnumlimit(h, fmt, sizeof(int)); return Kuint;
    case 's': *size = _getnumlimit(h, fmt, sizeof(size_t)); return Kstring;
    case 'c':
      *size = _getnum(fmt, -1);
      if (*size == -1)
        _luaL_error(h->L, "missing size for format option 'c'");
      return Kchar;
    case 'z': return Kzstr;
    case 'x': *size = 1; return Kpadding;
    case 'X': return Kpaddalign;
    case ' ': break;
    case '<': h->islittle = 1; break;
    case '>': h->islittle = 0; break;
    case '=': h->islittle = _nativeendian.little; break;
    case '!': h->maxalign = _getnumlimit(h, fmt, _MAXALIGN); break;
    default: _luaL_error(h->L, "invalid format option '%c'", opt);
  }
  return Knop;
}


/*
** Read, classify, and fill other details about the _next option.
** 'psize' is filled with option's size, 'notoalign' with its
** alignment requirements.
** Local variable 'size' gets the size to be aligned. (Kpadal option
** always gets its full alignment, other options are limited by 
** the maximum alignment ('maxalign'). Kchar option needs no alignment
** despite its size.
*/
static _KOption _getdetails (_Header *h, size_t totalsize,
                           const char **fmt, int *psize, int *ntoalign) {
  _KOption opt = _getoption(h, fmt, psize);
  int align = *psize;  /* usually, alignment follows size */
  if (opt == Kpaddalign) {  /* 'X' gets alignment from following option */
    if (**fmt == '\0' || _getoption(h, fmt, &align) == Kchar || align == 0)
      _luaL_argerror(h->L, 1, "invalid _next option for option 'X'");
  }
  if (align <= 1 || opt == Kchar)  /* need no alignment? */
    *ntoalign = 0;
  else {
    if (align > h->maxalign)  /* enforce maximum alignment */
      align = h->maxalign;
    if ((align & (align - 1)) != 0)  /* is 'align' not a power of 2? */
      _luaL_argerror(h->L, 1, "format asks for alignment not power of 2");
    *ntoalign = (align - (int)(totalsize & (align - 1))) & (align - 1);
  }
  return opt;
}


/*
** Pack integer 'n' with 'size' bytes and 'islittle' endianness.
** The final 'if' handles the case when 'size' is larger than
** the size of a Lua integer, correcting the extra sign-extension
** bytes if necessary (by default they would be zeros).
*/
static void _packint (_luaL_Buffer *b, _lua_Unsigned n,
                     int islittle, int size, int neg) {
  char *buff = _luaL_prepbuffsize(b, size);
  int i;
  buff[islittle ? 0 : size - 1] = (char)(n & _MC);  /* first byte */
  for (i = 1; i < size; i++) {
    n >>= _NB;
    buff[islittle ? i : size - 1 - i] = (char)(n & _MC);
  }
  if (neg && size > _SZINT) {  /* negative number need sign extension? */
    for (i = _SZINT; i < size; i++)  /* correct extra bytes */
      buff[islittle ? i : size - 1 - i] = (char)_MC;
  }
  _luaL_addsize(b, size);  /* add result to buffer */
}


/*
** Copy 'size' bytes from 'src' to 'dest', correcting endianness if
** given 'islittle' is different from native endianness.
*/
static void _copywithendian (volatile char *dest, volatile const char *src,
                            int size, int islittle) {
  if (islittle == _nativeendian.little) {
    while (size-- != 0)
      *(dest++) = *(src++);
  }
  else {
    dest += size - 1;
    while (size-- != 0)
      *(dest--) = *(src++);
  }
}


static int _str_pack (_lua_State *L) {
  _luaL_Buffer b;
  _Header h;
  const char *fmt = _luaL_checkstring(L, 1);  /* format string */
  int arg = 1;  /* current argument to _pack */
  size_t totalsize = 0;  /* accumulate total size of result */
  _initheader(L, &h);
  _lua_pushnil(L);  /* mark to separate arguments from string buffer */
  _luaL_buffinit(L, &b);
  while (*fmt != '\0') {
    int size, ntoalign;
    _KOption opt = _getdetails(&h, totalsize, &fmt, &size, &ntoalign);
    totalsize += ntoalign + size;
    while (ntoalign-- > 0)
     _luaL_addchar(&b, _LUA_PACKPADBYTE);  /* fill alignment */
    arg++;
    switch (opt) {
      case Kint: {  /* signed integers */
        _lua_Integer n = _luaL_checkinteger(L, arg);
        if (size < _SZINT) {  /* need overflow _check? */
          _lua_Integer lim = (_lua_Integer)1 << ((size * _NB) - 1);
          _luaL_argcheck(L, -lim <= n && n < lim, arg, "integer overflow");
        }
        _packint(&b, (_lua_Unsigned)n, h.islittle, size, (n < 0));
        break;
      }
      case Kuint: {  /* unsigned integers */
        _lua_Integer n = _luaL_checkinteger(L, arg);
        if (size < _SZINT)  /* need overflow _check? */
          _luaL_argcheck(L, (_lua_Unsigned)n < ((_lua_Unsigned)1 << (size * _NB)),
                           arg, "unsigned overflow");
        _packint(&b, (_lua_Unsigned)n, h.islittle, size, 0);
        break;
      }
      case Kfloat: {  /* floating-point options */
        volatile _Ftypes _u;
        char *buff = _luaL_prepbuffsize(&b, size);
        _lua_Number n = _luaL_checknumber(L, arg);  /* get argument */
        if (size == sizeof(_u.f)) _u.f = (float)n;  /* copy it into '_u' */
        else if (size == sizeof(_u.d)) _u.d = (double)n;
        else _u.n = n;
        /* move '_u' to final result, correcting endianness if needed */
        _copywithendian(buff, _u.buff, size, h.islittle);
        _luaL_addsize(&b, size);
        break;
      }
      case Kchar: {  /* fixed-size string */
        size_t len;
        const char *s = _luaL_checklstring(L, arg, &len);
        _luaL_argcheck(L, len == (size_t)size, arg, "wrong length");
        _luaL_addlstring(&b, s, size);
        break;
      }
      case Kstring: {  /* strings with length count */
        size_t len;
        const char *s = _luaL_checklstring(L, arg, &len);
        _luaL_argcheck(L, size >= (int)sizeof(size_t) ||
                         len < ((size_t)1 << (size * _NB)),
                         arg, "string length does not fit in given size");
        _packint(&b, (_lua_Unsigned)len, h.islittle, size, 0);  /* _pack length */
        _luaL_addlstring(&b, s, len);
        totalsize += len;
        break;
      }
      case Kzstr: {  /* zero-terminated string */
        size_t len;
        const char *s = _luaL_checklstring(L, arg, &len);
        _luaL_argcheck(L, strlen(s) == len, arg, "string contains zeros");
        _luaL_addlstring(&b, s, len);
        _luaL_addchar(&b, '\0');  /* add zero at the end */
        totalsize += len + 1;
        break;
      }
      case Kpadding: _luaL_addchar(&b, _LUA_PACKPADBYTE);  /* FALLTHROUGH */
      case Kpaddalign: case Knop:
        arg--;  /* undo increment */
        break;
    }
  }
  _luaL_pushresult(&b);
  return 1;
}


static int _str_packsize (_lua_State *L) {
  _Header h;
  const char *fmt = _luaL_checkstring(L, 1);  /* format string */
  size_t totalsize = 0;  /* accumulate total size of result */
  _initheader(L, &h);
  while (*fmt != '\0') {
    int size, ntoalign;
    _KOption opt = _getdetails(&h, totalsize, &fmt, &size, &ntoalign);
    size += ntoalign;  /* total space used by option */
    _luaL_argcheck(L, totalsize <= _MAXSIZE - size, 1,
                     "format result too large");
    totalsize += size;
    switch (opt) {
      case Kstring:  /* strings with length count */
      case Kzstr:    /* zero-terminated string */
        _luaL_argerror(L, 1, "variable-length format");
        break;
      default:  break;
    }
  }
  _lua_pushinteger(L, (_lua_Integer)totalsize);
  return 1;
}


/*
** Unpack an integer with 'size' bytes and 'islittle' endianness.
** If size is smaller than the size of a Lua integer and integer
** is signed, must do sign extension (propagating the sign to the
** higher bits); if size is larger than the size of a Lua integer,
** it must _check the unread bytes to see whether they do not cause an
** overflow.
*/
static _lua_Integer _unpackint (_lua_State *L, const char *str,
                              int islittle, int size, int issigned) {
  _lua_Unsigned res = 0;
  int i;
  int limit = (size  <= _SZINT) ? size : _SZINT;
  for (i = limit - 1; i >= 0; i--) {
    res <<= _NB;
    res |= (_lua_Unsigned)(unsigned char)str[islittle ? i : size - 1 - i];
  }
  if (size < _SZINT) {  /* real size smaller than _lua_Integer? */
    if (issigned) {  /* needs sign extension? */
      _lua_Unsigned _mask = (_lua_Unsigned)1 << (size*_NB - 1);
      res = ((res ^ _mask) - _mask);  /* do sign extension */
    }
  }
  else if (size > _SZINT) {  /* must _check unread bytes */
    int _mask = (!issigned || (_lua_Integer)res >= 0) ? 0 : _MC;
    for (i = limit; i < size; i++) {
      if ((unsigned char)str[islittle ? i : size - 1 - i] != _mask)
        _luaL_error(L, "%d-byte integer does not fit into Lua Integer", size);
    }
  }
  return (_lua_Integer)res;
}


static int _str_unpack (_lua_State *L) {
  _Header h;
  const char *fmt = _luaL_checkstring(L, 1);
  size_t ld;
  const char *data = _luaL_checklstring(L, 2, &ld);
  size_t pos = (size_t)_posrelat(_luaL_optinteger(L, 3, 1), ld) - 1;
  int n = 0;  /* number of results */
  _luaL_argcheck(L, pos <= ld, 3, "initial position out of string");
  _initheader(L, &h);
  while (*fmt != '\0') {
    int size, ntoalign;
    _KOption opt = _getdetails(&h, pos, &fmt, &size, &ntoalign);
    if ((size_t)ntoalign + size > ~pos || pos + ntoalign + size > ld)
      _luaL_argerror(L, 2, "data string too short");
    pos += ntoalign;  /* skip alignment */
    /* stack space for item + _next position */
    _luaL_checkstack(L, 2, "too many results");
    n++;
    switch (opt) {
      case Kint:
      case Kuint: {
        _lua_Integer res = _unpackint(L, data + pos, h.islittle, size,
                                       (opt == Kint));
        _lua_pushinteger(L, res);
        break;
      }
      case Kfloat: {
        volatile _Ftypes _u;
        _lua_Number num;
        _copywithendian(_u.buff, data + pos, size, h.islittle);
        if (size == sizeof(_u.f)) num = (_lua_Number)_u.f;
        else if (size == sizeof(_u.d)) num = (_lua_Number)_u.d;
        else num = _u.n;
        _lua_pushnumber(L, num);
        break;
      }
      case Kchar: {
        _lua_pushlstring(L, data + pos, size);
        break;
      }
      case Kstring: {
        size_t len = (size_t)_unpackint(L, data + pos, h.islittle, size, 0);
        _luaL_argcheck(L, pos + len + size <= ld, 2, "data string too short");
        _lua_pushlstring(L, data + pos + size, len);
        pos += len;  /* skip string */
        break;
      }
      case Kzstr: {
        size_t len = (int)strlen(data + pos);
        _lua_pushlstring(L, data + pos, len);
        pos += len + 1;  /* skip string plus final '\0' */
        break;
      }
      case Kpaddalign: case Kpadding: case Knop:
        n--;  /* undo increment */
        break;
    }
    pos += size;
  }
  _lua_pushinteger(L, pos + 1);  /* _next position */
  return n + 1;
}

/* }====================================================== */


static const _luaL_Reg _strlib[] = {
  {"byte", _str_byte},
  {"char", _str_char},
  {"dump", _str_dump},
  {"find", _str_find},
  {"format", _str_format},
  {"gmatch", _gmatch},
  {"gsub", _str_gsub},
  {"len", _str_len},
  {"lower", _str_lower},
  {"match", _str_match},
  {"rep", _str_rep},
  {"reverse", _str_reverse},
  {"sub", _str_sub},
  {"upper", _str_upper},
  {"pack", _str_pack},
  {"packsize", _str_packsize},
  {"unpack", _str_unpack},
  {NULL, NULL}
};


static void _createmetatable (_lua_State *L) {
  _lua_createtable(L, 0, 1);  /* table to be metatable for strings */
  _lua_pushliteral(L, "");  /* dummy string */
  _lua_pushvalue(L, -2);  /* copy table */
  _lua_setmetatable(L, -2);  /* set table as metatable for strings */
  _lua_pop(L, 1);  /* pop dummy string */
  _lua_pushvalue(L, -2);  /* get string library */
  _lua_setfield(L, -2, "__index");  /* metatable.__index = string */
  _lua_pop(L, 1);  /* pop metatable */
}


/*
** Open string library
*/
_LUAMOD_API int _luaopen_string (_lua_State *L) {
  _luaL_newlib(L, _strlib);
  _createmetatable(L);
  return 1;
}

