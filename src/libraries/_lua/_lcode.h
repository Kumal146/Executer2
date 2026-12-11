/*
** $Id: lcode.h,v 1.63 2013/12/30 20:47:58 roberto Exp $
** Code generator for Lua
** See Copyright Notice in lua.h
*/

#ifndef _lcode_h
#define _lcode_h

#include "_llex.h"
#include "_lobject.h"
#include "_lopcodes.h"
#include "_lparser.h"


/*
** Marks the end of a patch list. It is an invalid value both as an absolute
** address, and as a list link (would link an element to itself).
*/
#define _NO_JUMP (-1)


/*
** grep "ORDER OPR" if you change these enums  (ORDER OP)
*/
typedef enum _BinOpr {
  OPR_ADD, OPR_SUB, OPR_MUL, OPR_MOD, OPR_POW,
  OPR_DIV,
  OPR_IDIV,
  OPR_BAND, OPR_BOR, OPR_BXOR,
  OPR_SHL, OPR_SHR,
  OPR_CONCAT,
  OPR_EQ, OPR_LT, OPR_LE,
  OPR_NE, OPR_GT, OPR_GE,
  OPR_AND, OPR_OR,
  OPR_NOBINOPR
} _BinOpr;


typedef enum _UnOpr { OPR_MINUS, OPR_BNOT, OPR_NOT, OPR_LEN, OPR_NOUNOPR } _UnOpr;


#define _getcode(fs,e)	((fs)->f->code[(e)->_u.info])

#define _luaK_codeAsBx(fs,o,A,sBx)	_luaK_codeABx(fs,o,A,(sBx)+_MAXARG_sBx)

#define _luaK_setmultret(fs,e)	_luaK_setreturns(fs, e, _LUA_MULTRET)

#define _luaK_jumpto(fs,t)	_luaK_patchlist(fs, _luaK_jump(fs), t)

_LUAI_FUNC int _luaK_codeABx (_FuncState *fs, _OpCode o, int A, unsigned int Bx);
_LUAI_FUNC int _luaK_codeABC (_FuncState *fs, _OpCode o, int A, int B, int C);
_LUAI_FUNC int _luaK_codek (_FuncState *fs, int reg, int k);
_LUAI_FUNC void _luaK_fixline (_FuncState *fs, int line);
_LUAI_FUNC void _luaK_nil (_FuncState *fs, int from, int n);
_LUAI_FUNC void _luaK_reserveregs (_FuncState *fs, int n);
_LUAI_FUNC void _luaK_checkstack (_FuncState *fs, int n);
_LUAI_FUNC int _luaK_stringK (_FuncState *fs, _TString *s);
_LUAI_FUNC int _luaK_intK (_FuncState *fs, _lua_Integer n);
_LUAI_FUNC void _luaK_dischargevars (_FuncState *fs, _expdesc *e);
_LUAI_FUNC int _luaK_exp2anyreg (_FuncState *fs, _expdesc *e);
_LUAI_FUNC void _luaK_exp2anyregup (_FuncState *fs, _expdesc *e);
_LUAI_FUNC void _luaK_exp2nextreg (_FuncState *fs, _expdesc *e);
_LUAI_FUNC void _luaK_exp2val (_FuncState *fs, _expdesc *e);
_LUAI_FUNC int _luaK_exp2RK (_FuncState *fs, _expdesc *e);
_LUAI_FUNC void _luaK_self (_FuncState *fs, _expdesc *e, _expdesc *key);
_LUAI_FUNC void _luaK_indexed (_FuncState *fs, _expdesc *t, _expdesc *k);
_LUAI_FUNC void _luaK_goiftrue (_FuncState *fs, _expdesc *e);
_LUAI_FUNC void _luaK_goiffalse (_FuncState *fs, _expdesc *e);
_LUAI_FUNC void _luaK_storevar (_FuncState *fs, _expdesc *var, _expdesc *e);
_LUAI_FUNC void _luaK_setreturns (_FuncState *fs, _expdesc *e, int nresults);
_LUAI_FUNC void _luaK_setoneret (_FuncState *fs, _expdesc *e);
_LUAI_FUNC int _luaK_jump (_FuncState *fs);
_LUAI_FUNC void _luaK_ret (_FuncState *fs, int first, int nret);
_LUAI_FUNC void _luaK_patchlist (_FuncState *fs, int list, int target);
_LUAI_FUNC void _luaK_patchtohere (_FuncState *fs, int list);
_LUAI_FUNC void _luaK_patchclose (_FuncState *fs, int list, int level);
_LUAI_FUNC void _luaK_concat (_FuncState *fs, int *l1, int l2);
_LUAI_FUNC int _luaK_getlabel (_FuncState *fs);
_LUAI_FUNC void _luaK_prefix (_FuncState *fs, _UnOpr op, _expdesc *v, int line);
_LUAI_FUNC void _luaK_infix (_FuncState *fs, _BinOpr op, _expdesc *v);
_LUAI_FUNC void _luaK_posfix (_FuncState *fs, _BinOpr op, _expdesc *v1,
                            _expdesc *v2, int line);
_LUAI_FUNC void _luaK_setlist (_FuncState *fs, int base, int nelems, int tostore);


#endif
