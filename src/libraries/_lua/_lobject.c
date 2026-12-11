/*
** $Id: lobject.c,v 2.104 2015/04/11 18:30:08 roberto Exp $
** Some generic functions over Lua objects
** See Copyright Notice in lua.h
*/

#define _lobject_c
#define _LUA_CORE

#include "_lprefix.h"


#include <locale.h>
#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "_lua.h"

#include "_lctype.h"
#include "_ldebug.h"
#include "_ldo.h"
#include "_lmem.h"
#include "_lobject.h"
#include "_lstate.h"
#include "_lstring.h"
#include "_lvm.h"



_LUAI_DDEF const _TValue _luaO_nilobject_ = {_NILCONSTANT};


/*
** converts an integer to a "floating point byte", represented as
** (eeeeexxx), where the real value is (1xxx) * 2^(eeeee - 1) if
** eeeee != 0 and (xxx) otherwise.
*/
int _luaO_int2fb (unsigned int x) {
  int e = 0;  /* exponent */
  if (x < 8) return x;
  while (x >= (8 << 4)) {  /* coarse steps */
    x = (x + 0xf) >> 4;  /* x = ceil(x / 16) */
    e += 4;
  }
  while (x >= (8 << 1)) {  /* fine steps */
    x = (x + 1) >> 1;  /* x = ceil(x / 2) */
    e++;
  }
  return ((e+1) << 3) | (_cast_int(x) - 8);
}


/* converts back */
int _luaO_fb2int (int x) {
  int e = (x >> 3) & 0x1f;
  if (e == 0) return x;
  else return ((x & 7) + 8) << (e - 1);
}


/*
** Computes ceil(log2(x))
*/
int _luaO_ceillog2 (unsigned int x) {
  static const _lu_byte log_2[256] = {  /* log_2[i] = ceil(log2(i - 1)) */
    0,1,2,2,3,3,3,3,4,4,4,4,4,4,4,4,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,
    6,6,6,6,6,6,6,6,6,6,6,6,6,6,6,6,6,6,6,6,6,6,6,6,6,6,6,6,6,6,6,6,
    7,7,7,7,7,7,7,7,7,7,7,7,7,7,7,7,7,7,7,7,7,7,7,7,7,7,7,7,7,7,7,7,
    7,7,7,7,7,7,7,7,7,7,7,7,7,7,7,7,7,7,7,7,7,7,7,7,7,7,7,7,7,7,7,7,
    8,8,8,8,8,8,8,8,8,8,8,8,8,8,8,8,8,8,8,8,8,8,8,8,8,8,8,8,8,8,8,8,
    8,8,8,8,8,8,8,8,8,8,8,8,8,8,8,8,8,8,8,8,8,8,8,8,8,8,8,8,8,8,8,8,
    8,8,8,8,8,8,8,8,8,8,8,8,8,8,8,8,8,8,8,8,8,8,8,8,8,8,8,8,8,8,8,8,
    8,8,8,8,8,8,8,8,8,8,8,8,8,8,8,8,8,8,8,8,8,8,8,8,8,8,8,8,8,8,8,8
  };
  int l = 0;
  x--;
  while (x >= 256) { l += 8; x >>= 8; }
  return l + log_2[x];
}


static _lua_Integer _intarith (_lua_State *L, int op, _lua_Integer v1,
                                                   _lua_Integer v2) {
  switch (op) {
    case _LUA_OPADD: return _intop(+, v1, v2);
    case _LUA_OPSUB:return _intop(-, v1, v2);
    case _LUA_OPMUL:return _intop(*, v1, v2);
    case _LUA_OPMOD: return _luaV_mod(L, v1, v2);
    case _LUA_OPIDIV: return _luaV_div(L, v1, v2);
    case _LUA_OPBAND: return _intop(&, v1, v2);
    case _LUA_OPBOR: return _intop(|, v1, v2);
    case _LUA_OPBXOR: return _intop(^, v1, v2);
    case _LUA_OPSHL: return _luaV_shiftl(v1, v2);
    case _LUA_OPSHR: return _luaV_shiftl(v1, -v2);
    case _LUA_OPUNM: return _intop(-, 0, v1);
    case _LUA_OPBNOT: return _intop(^, ~_l_castS2U(0), v1);
    default: _lua_assert(0); return 0;
  }
}


static _lua_Number _numarith (_lua_State *L, int op, _lua_Number v1,
                                                  _lua_Number v2) {
  switch (op) {
    case _LUA_OPADD: return _luai_numadd(L, v1, v2);
    case _LUA_OPSUB: return _luai_numsub(L, v1, v2);
    case _LUA_OPMUL: return _luai_nummul(L, v1, v2);
    case _LUA_OPDIV: return _luai_numdiv(L, v1, v2);
    case _LUA_OPPOW: return _luai_numpow(L, v1, v2);
    case _LUA_OPIDIV: return _luai_numidiv(L, v1, v2);
    case _LUA_OPUNM: return _luai_numunm(L, v1);
    case _LUA_OPMOD: {
      _lua_Number m;
      _luai_nummod(L, v1, v2, m);
      return m;
    }
    default: _lua_assert(0); return 0;
  }
}


void _luaO_arith (_lua_State *L, int op, const _TValue *p1, const _TValue *p2,
                 _TValue *res) {
  switch (op) {
    case _LUA_OPBAND: case _LUA_OPBOR: case _LUA_OPBXOR:
    case _LUA_OPSHL: case _LUA_OPSHR:
    case _LUA_OPBNOT: {  /* operate only on integers */
      _lua_Integer i1; _lua_Integer i2;
      if (_tointeger(p1, &i1) && _tointeger(p2, &i2)) {
        _setivalue(res, _intarith(L, op, i1, i2));
        return;
      }
      else break;  /* go to the end */
    }
    case _LUA_OPDIV: case _LUA_OPPOW: {  /* operate only on floats */
      _lua_Number n1; _lua_Number n2;
      if (_tonumber(p1, &n1) && _tonumber(p2, &n2)) {
        _setfltvalue(res, _numarith(L, op, n1, n2));
        return;
      }
      else break;  /* go to the end */
    }
    default: {  /* other operations */
      _lua_Number n1; _lua_Number n2;
      if (_ttisinteger(p1) && _ttisinteger(p2)) {
        _setivalue(res, _intarith(L, op, _ivalue(p1), _ivalue(p2)));
        return;
      }
      else if (_tonumber(p1, &n1) && _tonumber(p2, &n2)) {
        _setfltvalue(res, _numarith(L, op, n1, n2));
        return;
      }
      else break;  /* go to the end */
    }
  }
  /* could not perform raw operation; try metamethod */
  _lua_assert(L != NULL);  /* should not fail when folding (compile time) */
  _luaT_trybinTM(L, p1, p2, res, _cast(_TMS, (op - _LUA_OPADD) + _TM_ADD));
}


int _luaO_hexavalue (int c) {
  if (_lisdigit(c)) return c - '0';
  else return (_ltolower(c) - 'a') + 10;
}


static int _isneg (const char **s) {
  if (**s == '-') { (*s)++; return 1; }
  else if (**s == '+') (*s)++;
  return 0;
}



/*
** {==================================================================
** Lua's implementation for '_lua_strx2number'
** ===================================================================
*/

#if !defined(_lua_strx2number)

/* maximum number of significant digits to read (to avoid overflows
   even with single floats) */
#define _MAXSIGDIG	30

/*
** convert an hexadecimal numeric string to a number, following
** C99 specification for 'strtod'
*/
static _lua_Number _lua_strx2number (const char *s, char **endptr) {
  int dot = _lua_getlocaledecpoint();
  _lua_Number r = 0.0;  /* result (accumulator) */
  int sigdig = 0;  /* number of significant digits */
  int nosigdig = 0;  /* number of non-significant digits */
  int e = 0;  /* exponent correction */
  int neg;  /* 1 if number is negative */
  int hasdot = 0;  /* true after seen a dot */
  *endptr = _cast(char *, s);  /* nothing is valid yet */
  while (_lisspace(_cast_uchar(*s))) s++;  /* skip initial spaces */
  neg = _isneg(&s);  /* _check signal */
  if (!(*s == '0' && (*(s + 1) == 'x' || *(s + 1) == 'X')))  /* _check '0x' */
    return 0.0;  /* invalid format (no '0x') */
  for (s += 2; ; s++) {  /* skip '0x' and read numeral */
    if (*s == dot) {
      if (hasdot) break;  /* second dot? stop loop */
      else hasdot = 1;
    }
    else if (_lisxdigit(_cast_uchar(*s))) {
      if (sigdig == 0 && *s == '0')  /* non-significant _digit (zero)? */
        nosigdig++;
      else if (++sigdig <= _MAXSIGDIG)  /* can read it without overflow? */
          r = (r * _cast_num(16.0)) + _luaO_hexavalue(*s);
      else e++; /* too many digits; ignore, but still count for exponent */
      if (hasdot) e--;  /* decimal _digit? correct exponent */
    }
    else break;  /* neither a dot nor a _digit */
  }
  if (nosigdig + sigdig == 0)  /* no digits? */
    return 0.0;  /* invalid format */
  *endptr = _cast(char *, s);  /* valid up to here */
  e *= 4;  /* each _digit multiplies/divides value by 2^4 */
  if (*s == 'p' || *s == 'P') {  /* exponent part? */
    int _exp1 = 0;  /* exponent value */
    int neg1;  /* exponent signal */
    s++;  /* skip 'p' */
    neg1 = _isneg(&s);  /* signal */
    if (!_lisdigit(_cast_uchar(*s)))
      return 0.0;  /* invalid; must have at least one _digit */
    while (_lisdigit(_cast_uchar(*s)))  /* read exponent */
      _exp1 = _exp1 * 10 + *(s++) - '0';
    if (neg1) _exp1 = -_exp1;
    e += _exp1;
    *endptr = _cast(char *, s);  /* valid up to here */
  }
  if (neg) r = -r;
  return _l_mathop(ldexp)(r, e);
}

#endif
/* }====================================================== */


static const char *_l_str2d (const char *s, _lua_Number *result) {
  char *endptr;
  if (strpbrk(s, "nN"))  /* reject 'inf' and 'nan' */
    return NULL;
  else if (strpbrk(s, "xX"))  /* hex? */
    *result = _lua_strx2number(s, &endptr);
  else
    *result = _lua_str2number(s, &endptr);
  if (endptr == s) return NULL;  /* nothing recognized */
  while (_lisspace(_cast_uchar(*endptr))) endptr++;
  return (*endptr == '\0' ? endptr : NULL);  /* OK if no trailing characters */
}


static const char *_l_str2int (const char *s, _lua_Integer *result) {
  _lua_Unsigned a = 0;
  int empty = 1;
  int neg;
  while (_lisspace(_cast_uchar(*s))) s++;  /* skip initial spaces */
  neg = _isneg(&s);
  if (s[0] == '0' &&
      (s[1] == 'x' || s[1] == 'X')) {  /* hex? */
    s += 2;  /* skip '0x' */
    for (; _lisxdigit(_cast_uchar(*s)); s++) {
      a = a * 16 + _luaO_hexavalue(*s);
      empty = 0;
    }
  }
  else {  /* decimal */
    for (; _lisdigit(_cast_uchar(*s)); s++) {
      a = a * 10 + *s - '0';
      empty = 0;
    }
  }
  while (_lisspace(_cast_uchar(*s))) s++;  /* skip trailing spaces */
  if (empty || *s != '\0') return NULL;  /* something wrong in the numeral */
  else {
    *result = _l_castU2S((neg) ? 0u - a : a);
    return s;
  }
}


size_t _luaO_str2num (const char *s, _TValue *o) {
  _lua_Integer i; _lua_Number n;
  const char *e;
  if ((e = _l_str2int(s, &i)) != NULL) {  /* try as an integer */
    _setivalue(o, i);
  }
  else if ((e = _l_str2d(s, &n)) != NULL) {  /* else try as a float */
    _setfltvalue(o, n);
  }
  else
    return 0;  /* conversion failed */
  return (e - s) + 1;  /* success; return string size */
}


int _luaO_utf8esc (char *buff, unsigned long x) {
  int n = 1;  /* number of bytes put in buffer (backwards) */
  _lua_assert(x <= 0x10FFFF);
  if (x < 0x80)  /* ascii? */
    buff[_UTF8BUFFSZ - 1] = _cast(char, x);
  else {  /* need continuation bytes */
    unsigned int mfb = 0x3f;  /* maximum that fits in first byte */
    do {  /* add continuation bytes */
      buff[_UTF8BUFFSZ - (n++)] = _cast(char, 0x80 | (x & 0x3f));
      x >>= 6;  /* remove added bits */
      mfb >>= 1;  /* now there is one less bit available in first byte */
    } while (x > mfb);  /* still needs continuation byte? */
    buff[_UTF8BUFFSZ - n] = _cast(char, (~mfb << 1) | x);  /* add first byte */
  }
  return n;
}


/* maximum length of the conversion of a number to a string */
#define _MAXNUMBER2STR	50


/*
** Convert a number object to a string
*/
void _luaO_tostring (_lua_State *L, _StkId obj) {
  char buff[_LUAI_MAXVECTOR42STR];
  size_t len;
  if (_ttisnumber(obj) && _ttisinteger(obj))
    len = _lua_integer2str(buff, _ivalue(obj));
  else if (_ttisnumber(obj)) {
    len = _lua_number2str(buff, _fltvalue(obj));
#if !defined(LUA_COMPAT_FLOATSTRING)
    if (buff[strspn(buff, "-0123456789")] == '\0') {  /* looks like an int? */
      buff[len++] = _lua_getlocaledecpoint();
      buff[len++] = '0';  /* adds '.0' to result */
    }
#endif
  } else if (_ttisvector2(obj)) {
	  len = _lua_vector22str(buff, _v2value(obj));
  } else if (_ttisvector3(obj)) {
	  len = _lua_vector32str(buff, _v3value(obj));
  } else if (_ttisvector4(obj)) {
	  len = _lua_vector42str(buff, _v4value(obj));
  } else if (_ttisquat(obj)) {
	  len = _lua_quat2str(buff, _qvalue(obj));
  }
  _setsvalue2s(L, obj, _luaS_newlstr(L, buff, len));
}


static void _pushstr (_lua_State *L, const char *str, size_t l) {
  _setsvalue2s(L, L->top++, _luaS_newlstr(L, str, l));
}


/* this function handles only '%d', '%c', '%f', '%p', and '%s' 
   conventional formats, plus Lua-specific '%I' and '%U' */
const char *_luaO_pushvfstring (_lua_State *L, const char *fmt, va_list argp) {
  int n = 0;
  for (;;) {
    const char *e = strchr(fmt, '%');
    if (e == NULL) break;
    _luaD_checkstack(L, 2);  /* fmt + item */
    _pushstr(L, fmt, e - fmt);
    switch (*(e+1)) {
      case 's': {
        const char *s = va_arg(argp, char *);
        if (s == NULL) s = "(null)";
        _pushstr(L, s, strlen(s));
        break;
      }
      case 'c': {
        char buff = _cast(char, va_arg(argp, int));
        if (_lisprint(_cast_uchar(buff)))
          _pushstr(L, &buff, 1);
        else  /* non-printable character; print its code */
          _luaO_pushfstring(L, "<\\%d>", _cast_uchar(buff));
        break;
      }
      case 'd': {
        _setivalue(L->top++, va_arg(argp, int));
        _luaO_tostring(L, L->top - 1);
        break;
      }
      case 'I': {
        _setivalue(L->top++, _cast(_lua_Integer, va_arg(argp, _l_uacInt)));
        _luaO_tostring(L, L->top - 1);
        break;
      }
      case 'f': {
        _setfltvalue(L->top++, _cast_num(va_arg(argp, _l_uacNumber)));
        _luaO_tostring(L, L->top - 1);
        break;
      }
      case 'p': {
        char buff[4*sizeof(void *) + 8]; /* should be enough space for a '%p' */
        int l = sprintf(buff, "%p", va_arg(argp, void *));
        _pushstr(L, buff, l);
        break;
      }
      case 'U': {
        char buff[_UTF8BUFFSZ];
        int l = _luaO_utf8esc(buff, _cast(long, va_arg(argp, long)));
        _pushstr(L, buff + _UTF8BUFFSZ - l, l);
        break;
      }
      case '%': {
        _pushstr(L, "%", 1);
        break;
      }
      default: {
        _luaG_runerror(L, "invalid option '%%%c' to 'lua_pushfstring'",
                         *(e + 1));
      }
    }
    n += 2;
    fmt = e+2;
  }
  _luaD_checkstack(L, 1);
  _pushstr(L, fmt, strlen(fmt));
  if (n > 0) _luaV_concat(L, n + 1);
  return _svalue(L->top - 1);
}


const char *_luaO_pushfstring (_lua_State *L, const char *fmt, ...) {
  const char *msg;
  va_list argp;
  va_start(argp, fmt);
  msg = _luaO_pushvfstring(L, fmt, argp);
  va_end(argp);
  return msg;
}


/* number of chars of a literal string without the ending \0 */
#define _LL(x)	(sizeof(x)/sizeof(char) - 1)

#define _RETS	"..."
#define _PRE	"[string \""
#define _POS	"\"]"

#define _addstr(a,b,l)	( memcpy(a,b,(l) * sizeof(char)), a += (l) )

void _luaO_chunkid (char *out, const char *source, size_t bufflen) {
  size_t l = strlen(source);
  if (*source == '=') {  /* 'literal' source */
    if (l <= bufflen)  /* small enough? */
      memcpy(out, source + 1, l * sizeof(char));
    else {  /* truncate it */
      _addstr(out, source + 1, bufflen - 1);
      *out = '\0';
    }
  }
  else if (*source == '@') {  /* file name */
    if (l <= bufflen)  /* small enough? */
      memcpy(out, source + 1, l * sizeof(char));
    else {  /* add '...' before rest of name */
      _addstr(out, _RETS, _LL(_RETS));
      bufflen -= _LL(_RETS);
      memcpy(out, source + 1 + l - bufflen, bufflen * sizeof(char));
    }
  }
  else {  /* string; format as [string "source"] */
    const char *nl = strchr(source, '\n');  /* find first new line (if any) */
    _addstr(out, _PRE, _LL(_PRE));  /* add prefix */
    bufflen -= _LL(_PRE _RETS _POS) + 1;  /* _save space for prefix+suffix+'\0' */
    if (l < bufflen && nl == NULL) {  /* small one-line source? */
      _addstr(out, source, l);  /* keep it */
    }
    else {
      if (nl != NULL) l = nl - source;  /* stop at first newline */
      if (l > bufflen) l = bufflen;
      _addstr(out, source, l);
      _addstr(out, _RETS, _LL(_RETS));
    }
    memcpy(out, _POS, (_LL(_POS) + 1) * sizeof(char));
  }
}


int _lua_quat2str (char *s, _lua_Float4 n) {
  return sprintf(s, "quat(%.7g, %.7g, %.7g, %.7g)", n.w, n.x, n.y, n.z);
}

_lua_Float4 _lua_str2quat (char *s, char *p)
{
  _lua_Float4 stupid = {0.0f,0.0f,0.0f,0.0f};
  (void)s; (void)p;
  fprintf(stderr, "lua_str2quat not yet implemented\n");
  abort();
  return stupid; /* shut up msvc */
}

int _lua_vector22str (char *s, _lua_Float4 n) {
  return sprintf(s, "vector2(%.7g, %.7g)", n.x, n.y);
}

_lua_Float4 _lua_str2vector2 (char *s, char *p)
{
  _lua_Float4 stupid = {0.0f,0.0f,0.0f,0.0f};
  (void)s; (void)p;
  fprintf(stderr, "lua_str2vector2 not yet implemented\n");
  abort();
  return stupid; /* shut up msvc */
}

int _lua_vector32str (char *s, _lua_Float4 n) {
  return sprintf(s, "vector3(%.7g, %.7g, %.7g)", n.x, n.y, n.z);
}

_lua_Float4 _lua_str2vector3 (char *s, char *p)
{
  _lua_Float4 stupid = {0.0f,0.0f,0.0f,0.0f};
  (void)s; (void)p;
  fprintf(stderr, "lua_str2vector3 not yet implemented\n");
  abort();
  return stupid; /* shut up msvc */
}

int _lua_vector42str (char *s, _lua_Float4 n) {
  return sprintf(s, "vector4(%.7g, %.7g, %.7g, %.7g)", n.x, n.y, n.z, n.w);
}

_lua_Float4 _lua_str2vector4 (char *s, char *p)
{
  _lua_Float4 stupid = {0.0f,0.0f,0.0f,0.0f};
  (void)s; (void)p;
  fprintf(stderr, "lua_str2vector4 not yet implemented\n");
  abort();
  return stupid; /* shut up msvc */
}
