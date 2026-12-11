/*
** $Id: _llex.c,v 2.93 2015/05/22 17:45:56 roberto Exp $
** Lexical Analyzer
** See Copyright Notice in lua.h
*/

#define _llex_c
#define _LUA_CORE

#include "_lprefix.h"


#include <locale.h>
#include <string.h>

#include "_lua.h"

#include "_lctype.h"
#include "_ldebug.h"
#include "_ldo.h"
#include "_lgc.h"
#include "_llex.h"
#include "_lobject.h"
#include "_lparser.h"
#include "_lstate.h"
#include "_lstring.h"
#include "_ltable.h"
#include "_lzio.h"



#define _next(ls) (ls->current = _zgetc(ls->z))



#define _currIsNewline(ls)	(ls->current == '\n' || ls->current == '\r')


/* ORDER _RESERVED */
static const char *const _luaX_tokens [] = {
    "and", "break", "do", "else", "elseif",
    "end", "false", "for", "function", "goto", "if",
    "in", "local", "nil", "not", "or", "repeat",
    "return", "then", "true", "until", "while",
    "//", "..", "...", "==", ">=", "<=", "~=",
    "<<", ">>", "::", "<eof>",
    "<number>", "<integer>", "<name>", "<string>", "<hash>"
};


#define _save_and_next(ls) (_save(ls, ls->current), _next(ls))


static _l_noret _lexerror (_LexState *ls, const char *msg, int token);


static void _save (_LexState *ls, int c) {
  _Mbuffer *b = ls->buff;
  if (_luaZ_bufflen(b) + 1 > _luaZ_sizebuffer(b)) {
    size_t newsize;
    if (_luaZ_sizebuffer(b) >= _MAX_SIZE/2)
      _lexerror(ls, "lexical element too long", 0);
    newsize = _luaZ_sizebuffer(b) * 2;
    _luaZ_resizebuffer(ls->L, b, newsize);
  }
  b->buffer[_luaZ_bufflen(b)++] = _cast(char, c);
}


void _luaX_init (_lua_State *L) {
  int i;
  _TString *e = _luaS_newliteral(L, _LUA_ENV);  /* create env name */
  _luaC_fix(L, _obj2gco(e));  /* never collect this name */
  for (i=0; i<_NUM_RESERVED; i++) {
    _TString *ts = _luaS_new(L, _luaX_tokens[i]);
    _luaC_fix(L, _obj2gco(ts));  /* reserved words are never collected */
    ts->extra = _cast_byte(i+1);  /* reserved word */
  }
}


const char *_luaX_token2str (_LexState *ls, int token) {
  if (token < _FIRST_RESERVED) {  /* single-byte symbols? */
    _lua_assert(token == _cast_uchar(token));
    return _luaO_pushfstring(ls->L, "'%c'", token);
  }
  else {
    const char *s = _luaX_tokens[token - _FIRST_RESERVED];
    if (token < TK_EOS)  /* fixed format (symbols and reserved words)? */
      return _luaO_pushfstring(ls->L, "'%s'", s);
    else  /* names, strings, and numerals */
      return s;
  }
}

static const char *_txtToken (_LexState *ls, int token) {
  switch (token) {
    case TK_NAME: case TK_STRING: case TK_HASH:
    case TK_FLT: case TK_INT:
      _save(ls, '\0');
      return _luaO_pushfstring(ls->L, "'%s'", _luaZ_buffer(ls->buff));
    default:
      return _luaX_token2str(ls, token);
  }
}


static _l_noret _lexerror (_LexState *ls, const char *msg, int token) {
  msg = _luaG_addinfo(ls->L, msg, ls->source, ls->linenumber);
  if (token)
    _luaO_pushfstring(ls->L, "%s near %s", msg, _txtToken(ls, token));
  _luaD_throw(ls->L, _LUA_ERRSYNTAX);
}


_l_noret _luaX_syntaxerror (_LexState *ls, const char *msg) {
  _lexerror(ls, msg, ls->t.token);
}


/*
** creates a new string and anchors it in scanner's table so that
** it will not be collected until the end of the compilation
** (by that time it should be anchored somewhere)
*/
_TString *_luaX_newstring (_LexState *ls, const char *str, size_t l) {
  _lua_State *L = ls->L;
  _TValue *o;  /* entry for 'str' */
  _TString *ts = _luaS_newlstr(L, str, l);  /* create new string */
  _setsvalue2s(L, L->top++, ts);  /* temporarily anchor it in stack */
  o = _luaH_set(L, ls->h, L->top - 1);
  if (_ttisnil(o)) {  /* not in use yet? */
    /* boolean value does not need GC barrier;
       table has no metatable, so it does not need to invalidate cache */
    _setbvalue(o, 1);  /* t[string] = true */
    _luaC_checkGC(L);
  }
  else {  /* string already present */
    ts = _tsvalue(_keyfromval(o));  /* re-use value previously stored */
  }
  L->top--;  /* remove string from stack */
  return ts;
}


/*
** increment line number and skips newline sequence (any of
** \n, \r, \n\r, or \r\n)
*/
static void _inclinenumber (_LexState *ls) {
  int old = ls->current;
  _lua_assert(_currIsNewline(ls));
  _next(ls);  /* skip '\n' or '\r' */
  if (_currIsNewline(ls) && ls->current != old)
    _next(ls);  /* skip '\n\r' or '\r\n' */
  if (++ls->linenumber >= _MAX_INT)
    _lexerror(ls, "chunk has too many lines", 0);
}


void _luaX_setinput (_lua_State *L, _LexState *ls, _ZIO *z, _TString *source,
                    int firstchar) {
  ls->t.token = 0;
  ls->decpoint = '.';
  ls->L = L;
  ls->current = firstchar;
  ls->lookahead.token = TK_EOS;  /* no look-ahead token */
  ls->z = z;
  ls->fs = NULL;
  ls->linenumber = 1;
  ls->lastline = 1;
  ls->source = source;
  ls->envn = _luaS_newliteral(L, _LUA_ENV);  /* get env name */
  _luaZ_resizebuffer(ls->L, ls->buff, _LUA_MINBUFFER);  /* initialize buffer */
}



/*
** =======================================================
** LEXICAL ANALYZER
** =======================================================
*/


static int _check_next1 (_LexState *ls, int c) {
  if (ls->current == c) {
    _next(ls);
    return 1;
  }
  else return 0;
}


/*
** Check whether current char is in set 'set' (with two chars) and
** saves it
*/
static int _check_next2 (_LexState *ls, const char *set) {
  _lua_assert(set[2] == '\0');
  if (ls->current == set[0] || ls->current == set[1]) {
    _save_and_next(ls);
    return 1;
  }
  else return 0;
}


/*
** change all characters 'from' in buffer to 'to'
*/
static void _buffreplace (_LexState *ls, char from, char to) {
  if (from != to) {
    size_t n = _luaZ_bufflen(ls->buff);
    char *p = _luaZ_buffer(ls->buff);
    while (n--)
      if (p[n] == from) p[n] = to;
  }
}


#define _buff2num(b,o)	(_luaO_str2num(_luaZ_buffer(b), o) != 0)

/*
** in case of format _error, try to change decimal point separator to
** the one defined in the current locale and _check again
*/
static void _trydecpoint (_LexState *ls, _TValue *o) {
  char old = ls->decpoint;
  ls->decpoint = _lua_getlocaledecpoint();
  _buffreplace(ls, old, ls->decpoint);  /* try new decimal separator */
  if (!_buff2num(ls->buff, o)) {
    /* format _error with correct decimal point: no more options */
    _buffreplace(ls, ls->decpoint, '.');  /* undo change (for _error message) */
    _lexerror(ls, "malformed number", TK_FLT);
  }
}


/* _LUA_NUMBER */
/*
** this function is quite liberal in what it accepts, as '_luaO_str2num'
** will reject ill-formed numerals.
*/
static int _read_numeral (_LexState *ls, _SemInfo *seminfo) {
  _TValue obj;
  const char *expo = "Ee";
  int first = ls->current;
  _lua_assert(_lisdigit(ls->current));
  _save_and_next(ls);
  if (first == '0' && _check_next2(ls, "xX"))  /* hexadecimal? */
    expo = "Pp";
  for (;;) {
    if (_check_next2(ls, expo))  /* exponent part? */
      _check_next2(ls, "-+");  /* optional exponent sign */
    if (_lisxdigit(ls->current))
      _save_and_next(ls);
    else if (ls->current == '.')
      _save_and_next(ls);
    else break;
  }
  _save(ls, '\0');
  _buffreplace(ls, '.', ls->decpoint);  /* follow locale for decimal point */
  if (!_buff2num(ls->buff, &obj))  /* format _error? */
    _trydecpoint(ls, &obj); /* try to update decimal point separator */
  if (_ttisinteger(&obj)) {
    seminfo->i = _ivalue(&obj);
    return TK_INT;
  }
  else {
    _lua_assert(_ttisfloat(&obj));
    seminfo->r = _fltvalue(&obj);
    return TK_FLT;
  }
}


/*
** skip a sequence '[=*[' or ']=*]'; if sequence is wellformed, return
** its number of '='s; otherwise, return a negative number (-1 iff there
** are no '='s after initial bracket)
*/
static int _skip_sep (_LexState *ls) {
  int count = 0;
  int s = ls->current;
  _lua_assert(s == '[' || s == ']');
  _save_and_next(ls);
  while (ls->current == '=') {
    _save_and_next(ls);
    count++;
  }
  return (ls->current == s) ? count : (-count) - 1;
}


static void _read_long_string (_LexState *ls, _SemInfo *seminfo, int sep) {
  int line = ls->linenumber;  /* initial line (for _error message) */
  _save_and_next(ls);  /* skip 2nd '[' */
  if (_currIsNewline(ls))  /* string starts with a newline? */
    _inclinenumber(ls);  /* skip it */
  for (;;) {
    switch (ls->current) {
      case _EOZ: {  /* _error */
        const char *what = (seminfo ? "string" : "comment");
        const char *msg = _luaO_pushfstring(ls->L,
                     "unfinished long %s (starting at line %d)", what, line);
        _lexerror(ls, msg, TK_EOS);
        break;  /* to avoid warnings */
      }
      case ']': {
        if (_skip_sep(ls) == sep) {
          _save_and_next(ls);  /* skip 2nd ']' */
          goto endloop;
        }
        break;
      }
      case '\n': case '\r': {
        _save(ls, '\n');
        _inclinenumber(ls);
        if (!seminfo) _luaZ_resetbuffer(ls->buff);  /* avoid wasting space */
        break;
      }
      default: {
        if (seminfo) _save_and_next(ls);
        else _next(ls);
      }
    }
  } endloop:
  if (seminfo)
    seminfo->ts = _luaX_newstring(ls, _luaZ_buffer(ls->buff) + (2 + sep),
                                     _luaZ_bufflen(ls->buff) - 2*(2 + sep));
}


static void _esccheck (_LexState *ls, int c, const char *msg) {
  if (!c) {
    if (ls->current != _EOZ)
      _save_and_next(ls);  /* add current to buffer for _error message */
    _lexerror(ls, msg, TK_STRING);
  }
}


static int _gethexa (_LexState *ls) {
  _save_and_next(ls);
  _esccheck (ls, _lisxdigit(ls->current), "hexadecimal digit expected");
  return _luaO_hexavalue(ls->current);
}


static int _readhexaesc (_LexState *ls) {
  int r = _gethexa(ls);
  r = (r << 4) + _gethexa(ls);
  _luaZ_buffremove(ls->buff, 2);  /* remove saved chars from buffer */
  return r;
}


static unsigned long _readutf8esc (_LexState *ls) {
  unsigned long r;
  int i = 4;  /* chars to be removed: '\', '_u', '{', and first _digit */
  _save_and_next(ls);  /* skip '_u' */
  _esccheck(ls, ls->current == '{', "missing '{'");
  r = _gethexa(ls);  /* must have at least one _digit */
  while ((_save_and_next(ls), _lisxdigit(ls->current))) {
    i++;
    r = (r << 4) + _luaO_hexavalue(ls->current);
    _esccheck(ls, r <= 0x10FFFF, "UTF-8 value too large");
  }
  _esccheck(ls, ls->current == '}', "missing '}'");
  _next(ls);  /* skip '}' */
  _luaZ_buffremove(ls->buff, i);  /* remove saved chars from buffer */
  return r;
}


static void _utf8esc (_LexState *ls) {
  char buff[_UTF8BUFFSZ];
  int n = _luaO_utf8esc(buff, _readutf8esc(ls));
  for (; n > 0; n--)  /* add 'buff' to string */
    _save(ls, buff[_UTF8BUFFSZ - n]);
}


static int _readdecesc (_LexState *ls) {
  int i;
  int r = 0;  /* result accumulator */
  for (i = 0; i < 3 && _lisdigit(ls->current); i++) {  /* read up to 3 digits */
    r = 10*r + ls->current - '0';
    _save_and_next(ls);
  }
  _esccheck(ls, r <= UCHAR_MAX, "decimal escape too large");
  _luaZ_buffremove(ls->buff, i);  /* remove read digits from buffer */
  return r;
}


static void _read_string (_LexState *ls, int del, _SemInfo *seminfo) {
  _save_and_next(ls);  /* keep delimiter (for _error messages) */
  while (ls->current != del) {
    switch (ls->current) {
      case _EOZ:
        _lexerror(ls, "unfinished string", TK_EOS);
        break;  /* to avoid warnings */
      case '\n':
      case '\r':
        _lexerror(ls, "unfinished string", TK_STRING);
        break;  /* to avoid warnings */
      case '\\': {  /* escape sequences */
        int c;  /* final character to be saved */
        _save_and_next(ls);  /* keep '\\' for _error messages */
        switch (ls->current) {
          case 'a': c = '\a'; goto read_save;
          case 'b': c = '\b'; goto read_save;
          case 'f': c = '\f'; goto read_save;
          case 'n': c = '\n'; goto read_save;
          case 'r': c = '\r'; goto read_save;
          case 't': c = '\t'; goto read_save;
          case 'v': c = '\v'; goto read_save;
          case 'x': c = _readhexaesc(ls); goto read_save;
          case 'u': _utf8esc(ls);  goto no_save;
          case '\n': case '\r':
            _inclinenumber(ls); c = '\n'; goto only_save;
          case '\\': case '\"': case '\'':
            c = ls->current; goto read_save;
          case _EOZ: goto no_save;  /* will raise an _error _next loop */
          case 'z': {  /* zap following span of spaces */
            _luaZ_buffremove(ls->buff, 1);  /* remove '\\' */
            _next(ls);  /* skip the 'z' */
            while (_lisspace(ls->current)) {
              if (_currIsNewline(ls)) _inclinenumber(ls);
              else _next(ls);
            }
            goto no_save;
          }
          default: {
            _esccheck(ls, _lisdigit(ls->current), "invalid escape sequence");
            c = _readdecesc(ls);  /* digital escape '\ddd' */
            goto only_save;
          }
        }
       read_save:
         _next(ls);
         /* go through */
       only_save:
         _luaZ_buffremove(ls->buff, 1);  /* remove '\\' */
         _save(ls, c);
         /* go through */
       no_save: break;
      }
      default:
        _save_and_next(ls);
    }
  }
  _save_and_next(ls);  /* skip delimiter */
  seminfo->ts = _luaX_newstring(ls, _luaZ_buffer(ls->buff) + 1,
                                   _luaZ_bufflen(ls->buff) - 2);
}


static int _llex (_LexState *ls, _SemInfo *seminfo) {
  _luaZ_resetbuffer(ls->buff);
  for (;;) {
    switch (ls->current) {
      case '\n': case '\r': {  /* line breaks */
        _inclinenumber(ls);
        break;
      }
      case ' ': case '\f': case '\t': case '\v': {  /* spaces */
        _next(ls);
        break;
      }
      case '-': {  /* '-' or '--' (comment) */
        _next(ls);
        if (ls->current != '-') return '-';
        /* else is a comment */
        _next(ls);
        if (ls->current == '[') {  /* long comment? */
          int sep = _skip_sep(ls);
          _luaZ_resetbuffer(ls->buff);  /* '_skip_sep' may dirty the buffer */
          if (sep >= 0) {
            _read_long_string(ls, NULL, sep);  /* skip long comment */
            _luaZ_resetbuffer(ls->buff);  /* previous call may dirty the buff. */
            break;
          }
        }
        /* else short comment */
        while (!_currIsNewline(ls) && ls->current != _EOZ)
          _next(ls);  /* skip until end of line (or end of file) */
        break;
      }
      case '[': {  /* long string or simply '[' */
        int sep = _skip_sep(ls);
        if (sep >= 0) {
          _read_long_string(ls, seminfo, sep);
          return TK_STRING;
        }
        else if (sep != -1)  /* '[=...' missing second bracket */
          _lexerror(ls, "invalid long string delimiter", TK_STRING);
        return '[';
      }
      case '=': {
        _next(ls);
        if (_check_next1(ls, '=')) return TK_EQ;
        else return '=';
      }
      case '<': {
        _next(ls);
        if (_check_next1(ls, '=')) return TK_LE;
        else if (_check_next1(ls, '<')) return TK_SHL;
        else return '<';
      }
      case '>': {
        _next(ls);
        if (_check_next1(ls, '=')) return TK_GE;
        else if (_check_next1(ls, '>')) return TK_SHR;
        else return '>';
      }
      case '/': {
        _next(ls);
        if (_check_next1(ls, '/')) return TK_IDIV;
        else return '/';
      }
      case '~': {
        _next(ls);
        if (_check_next1(ls, '=')) return TK_NE;
        else return '~';
      }
      case ':': {
        _next(ls);
        if (_check_next1(ls, ':')) return TK_DBCOLON;
        else return ':';
      }
      case '"': case '\'': {  /* short literal strings */
        _read_string(ls, ls->current, seminfo);
        return TK_STRING;
      }
      case '`': {  /* relative paths */
        _read_string(ls, ls->current, seminfo);
        return TK_HASH;
      }
      case '.': {  /* '.', '..', '...', or number */
        _save_and_next(ls);
        if (_check_next1(ls, '.')) {
          if (_check_next1(ls, '.'))
            return TK_DOTS;   /* '...' */
          else return TK_CONCAT;   /* '..' */
        }
        else if (!_lisdigit(ls->current)) return '.';
        else return _read_numeral(ls, seminfo);
      }
      case '0': case '1': case '2': case '3': case '4':
      case '5': case '6': case '7': case '8': case '9': {
        return _read_numeral(ls, seminfo);
      }
      case _EOZ: {
        return TK_EOS;
      }
      default: {
        if (_lislalpha(ls->current)) {  /* identifier or reserved word? */
          _TString *ts;
          do {
            _save_and_next(ls);
          } while (_lislalnum(ls->current));
          ts = _luaX_newstring(ls, _luaZ_buffer(ls->buff),
                                  _luaZ_bufflen(ls->buff));
          seminfo->ts = ts;
          if (_isreserved(ts))  /* reserved word? */
            return ts->extra - 1 + _FIRST_RESERVED;
          else {
            return TK_NAME;
          }
        }
        else {  /* single-char tokens (+ - / ...) */
          int c = ls->current;
          _next(ls);
          return c;
        }
      }
    }
  }
}


void _luaX_next (_LexState *ls) {
  ls->lastline = ls->linenumber;
  if (ls->lookahead.token != TK_EOS) {  /* is there a look-ahead token? */
    ls->t = ls->lookahead;  /* use this one */
    ls->lookahead.token = TK_EOS;  /* and discharge it */
  }
  else
    ls->t.token = _llex(ls, &ls->t.seminfo);  /* read _next token */
}


int _luaX_lookahead (_LexState *ls) {
  _lua_assert(ls->lookahead.token == TK_EOS);
  ls->lookahead.token = _llex(ls, &ls->lookahead.seminfo);
  return ls->lookahead.token;
}

