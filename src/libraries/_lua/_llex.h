/*
** $Id: _llex.h,v 1.78 2014/10/29 15:38:24 roberto Exp $
** Lexical Analyzer
** See Copyright Notice in lua.h
*/

#ifndef _llex_h
#define _llex_h

#include "_lobject.h"
#include "_lzio.h"


#define _FIRST_RESERVED	257


#if !defined(_LUA_ENV)
#define _LUA_ENV		"_ENV"
#endif


/*
* WARNING: if you change the order of this enumeration,
* grep "ORDER _RESERVED"
*/
enum _RESERVED {
  /* terminal symbols denoted by reserved words */
  TK_AND = _FIRST_RESERVED, TK_BREAK,
  TK_DO, TK_ELSE, TK_ELSEIF, TK_END, TK_FALSE, TK_FOR, TK_FUNCTION,
  TK_GOTO, TK_IF, TK_IN, TK_LOCAL, TK_NIL, TK_NOT, TK_OR, TK_REPEAT,
  TK_RETURN, TK_THEN, TK_TRUE, TK_UNTIL, TK_WHILE,
  /* other terminal symbols */
  TK_IDIV, TK_CONCAT, TK_DOTS, TK_EQ, TK_GE, TK_LE, TK_NE,
  TK_SHL, TK_SHR,
  TK_DBCOLON, TK_EOS,
  TK_FLT, TK_INT, TK_NAME, TK_STRING, TK_HASH
};

/* number of reserved words */
#define _NUM_RESERVED	(_cast(int, TK_WHILE-_FIRST_RESERVED+1))


typedef union {
  _lua_Number r;
  _lua_Integer i;
  _TString *ts;
} _SemInfo;  /* semantics information */


typedef struct _Token {
  int token;
  _SemInfo seminfo;
} _Token;


/* state of the lexer plus state of the parser when shared by all
   functions */
typedef struct _LexState {
  int current;  /* current character (charint) */
  int linenumber;  /* input line counter */
  int lastline;  /* line of last token 'consumed' */
  _Token t;  /* current token */
  _Token lookahead;  /* look ahead token */
  struct _FuncState *fs;  /* current function (parser) */
  struct _lua_State *L;
  _ZIO *z;  /* input stream */
  _Mbuffer *buff;  /* buffer for tokens */
  _Table *h;  /* to avoid collection/reuse strings */
  struct _Dyndata *dyd;  /* dynamic structures used by the parser */
  _TString *source;  /* current source name */
  _TString *envn;  /* environment variable name */
  char decpoint;  /* locale decimal point */
} _LexState;


_LUAI_FUNC void _luaX_init (_lua_State *L);
_LUAI_FUNC void _luaX_setinput (_lua_State *L, _LexState *ls, _ZIO *z,
                              _TString *source, int firstchar);
_LUAI_FUNC _TString *_luaX_newstring (_LexState *ls, const char *str, size_t l);
_LUAI_FUNC void _luaX_next (_LexState *ls);
_LUAI_FUNC int _luaX_lookahead (_LexState *ls);
_LUAI_FUNC _l_noret _luaX_syntaxerror (_LexState *ls, const char *s);
_LUAI_FUNC const char *_luaX_token2str (_LexState *ls, int token);


#endif
