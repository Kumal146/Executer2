/*
** $Id: lopcodes.c,v 1.55 2015/01/05 13:48:33 roberto Exp $
** Opcodes for Lua virtual machine
** See Copyright Notice in lua.h
*/

#define _lopcodes_c
#define _LUA_CORE

#include "_lprefix.h"


#include <stddef.h>

#include "_lopcodes.h"


/* ORDER OP */

_LUAI_DDEF const char *const _luaP_opnames[_NUM_OPCODES+1] = {
  "MOVE",
  "LOADK",
  "LOADKPATH",
  "LOADKX",
  "LOADBOOL",
  "LOADNIL",
  "GETUPVAL",
  "GETTABUP",
  "GETTABLE",
  "SETTABUP",
  "SETUPVAL",
  "SETTABLE",
  "NEWTABLE",
  "SELF",
  "ADD",
  "SUB",
  "MUL",
  "MOD",
  "POW",
  "DIV",
  "IDIV",
  "BAND",
  "BOR",
  "BXOR",
  "SHL",
  "SHR",
  "UNM",
  "BNOT",
  "NOT",
  "LEN",
  "CONCAT",
  "JMP",
  "EQ",
  "LT",
  "LE",
  "TEST",
  "TESTSET",
  "CALL",
  "TAILCALL",
  "RETURN",
  "FORLOOP",
  "FORPREP",
  "TFORCALL",
  "TFORLOOP",
  "SETLIST",
  "CLOSURE",
  "VARARG",
  "EXTRAARG",
  NULL
};


#define _opmode(t,a,b,c,m) (((t)<<7) | ((a)<<6) | ((b)<<4) | ((c)<<2) | (m))

_LUAI_DDEF const _lu_byte _luaP_opmodes[_NUM_OPCODES] = {
/*       T  A    B       C     mode		   opcode	*/
  _opmode(0, 1, OpArgR, OpArgN, iABC)		/* OP_MOVE */
 ,_opmode(0, 1, OpArgK, OpArgN, iABx)		/* OP_LOADK */
 ,_opmode(0, 1, OpArgK, OpArgN, iABx)		/* OP_LOADKPATH */
 ,_opmode(0, 1, OpArgN, OpArgN, iABx)		/* OP_LOADKX */
 ,_opmode(0, 1, OpArgU, OpArgU, iABC)		/* OP_LOADBOOL */
 ,_opmode(0, 1, OpArgU, OpArgN, iABC)		/* OP_LOADNIL */
 ,_opmode(0, 1, OpArgU, OpArgN, iABC)		/* OP_GETUPVAL */
 ,_opmode(0, 1, OpArgU, OpArgK, iABC)		/* OP_GETTABUP */
 ,_opmode(0, 1, OpArgR, OpArgK, iABC)		/* OP_GETTABLE */
 ,_opmode(0, 0, OpArgK, OpArgK, iABC)		/* OP_SETTABUP */
 ,_opmode(0, 0, OpArgU, OpArgN, iABC)		/* OP_SETUPVAL */
 ,_opmode(0, 0, OpArgK, OpArgK, iABC)		/* OP_SETTABLE */
 ,_opmode(0, 1, OpArgU, OpArgU, iABC)		/* OP_NEWTABLE */
 ,_opmode(0, 1, OpArgR, OpArgK, iABC)		/* OP_SELF */
 ,_opmode(0, 1, OpArgK, OpArgK, iABC)		/* OP_ADD */
 ,_opmode(0, 1, OpArgK, OpArgK, iABC)		/* OP_SUB */
 ,_opmode(0, 1, OpArgK, OpArgK, iABC)		/* OP_MUL */
 ,_opmode(0, 1, OpArgK, OpArgK, iABC)		/* OP_MOD */
 ,_opmode(0, 1, OpArgK, OpArgK, iABC)		/* OP_POW */
 ,_opmode(0, 1, OpArgK, OpArgK, iABC)		/* OP_DIV */
 ,_opmode(0, 1, OpArgK, OpArgK, iABC)		/* OP_IDIV */
 ,_opmode(0, 1, OpArgK, OpArgK, iABC)		/* OP_BAND */
 ,_opmode(0, 1, OpArgK, OpArgK, iABC)		/* OP_BOR */
 ,_opmode(0, 1, OpArgK, OpArgK, iABC)		/* OP_BXOR */
 ,_opmode(0, 1, OpArgK, OpArgK, iABC)		/* OP_SHL */
 ,_opmode(0, 1, OpArgK, OpArgK, iABC)		/* OP_SHR */
 ,_opmode(0, 1, OpArgR, OpArgN, iABC)		/* OP_UNM */
 ,_opmode(0, 1, OpArgR, OpArgN, iABC)		/* OP_BNOT */
 ,_opmode(0, 1, OpArgR, OpArgN, iABC)		/* OP_NOT */
 ,_opmode(0, 1, OpArgR, OpArgN, iABC)		/* OP_LEN */
 ,_opmode(0, 1, OpArgR, OpArgR, iABC)		/* OP_CONCAT */
 ,_opmode(0, 0, OpArgR, OpArgN, iAsBx)		/* OP_JMP */
 ,_opmode(1, 0, OpArgK, OpArgK, iABC)		/* OP_EQ */
 ,_opmode(1, 0, OpArgK, OpArgK, iABC)		/* OP_LT */
 ,_opmode(1, 0, OpArgK, OpArgK, iABC)		/* OP_LE */
 ,_opmode(1, 0, OpArgN, OpArgU, iABC)		/* OP_TEST */
 ,_opmode(1, 1, OpArgR, OpArgU, iABC)		/* OP_TESTSET */
 ,_opmode(0, 1, OpArgU, OpArgU, iABC)		/* OP_CALL */
 ,_opmode(0, 1, OpArgU, OpArgU, iABC)		/* OP_TAILCALL */
 ,_opmode(0, 0, OpArgU, OpArgN, iABC)		/* OP_RETURN */
 ,_opmode(0, 1, OpArgR, OpArgN, iAsBx)		/* OP_FORLOOP */
 ,_opmode(0, 1, OpArgR, OpArgN, iAsBx)		/* OP_FORPREP */
 ,_opmode(0, 0, OpArgN, OpArgU, iABC)		/* OP_TFORCALL */
 ,_opmode(0, 1, OpArgR, OpArgN, iAsBx)		/* OP_TFORLOOP */
 ,_opmode(0, 0, OpArgU, OpArgU, iABC)		/* OP_SETLIST */
 ,_opmode(0, 1, OpArgU, OpArgN, iABx)		/* OP_CLOSURE */
 ,_opmode(0, 1, OpArgU, OpArgN, iABC)		/* OP_VARARG */
 ,_opmode(0, 0, OpArgU, OpArgU, iAx)		/* OP_EXTRAARG */
};

