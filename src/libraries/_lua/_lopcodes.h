/*
** $Id: lopcodes.h,v 1.148 2014/10/25 11:50:46 roberto Exp $
** Opcodes for Lua virtual machine
** See Copyright Notice in lua.h
*/

#ifndef _lopcodes_h
#define _lopcodes_h

#include "_llimits.h"


/*===========================================================================
  We assume that instructions are unsigned numbers.
  All instructions have an opcode in the first 6 bits.
  Instructions can have the following fields:
	'A' : 8 bits
	'B' : 9 bits
	'C' : 9 bits
	'Ax' : 26 bits ('A', 'B', and 'C' together)
	'Bx' : 18 bits ('B' and 'C' together)
	'sBx' : signed Bx

  A signed argument is represented in excess K; that is, the number
  value is the unsigned value minus K. K is exactly the maximum value
  for that argument (so that -max is represented by 0, and +max is
  represented by 2*max), which is half the maximum for the corresponding
  unsigned argument.
===========================================================================*/


enum _OpMode { iABC, iABx, iAsBx, iAx };  /* basic instruction format */


/*
** size and position of opcode arguments.
*/
#define _SIZE_C		9
#define _SIZE_B		9
#define _SIZE_Bx		(_SIZE_C + _SIZE_B)
#define _SIZE_A		8
#define _SIZE_Ax		(_SIZE_C + _SIZE_B + _SIZE_A)

#define _SIZE_OP		6

#define _POS_OP		0
#define _POS_A		(_POS_OP + _SIZE_OP)
#define _POS_C		(_POS_A + _SIZE_A)
#define _POS_B		(_POS_C + _SIZE_C)
#define _POS_Bx		_POS_C
#define _POS_Ax		_POS_A


/*
** limits for opcode arguments.
** we use (signed) int to manipulate most arguments,
** so they must fit in _LUAI_BITSINT-1 bits (-1 for sign)
*/
#if _SIZE_Bx < _LUAI_BITSINT-1
#define _MAXARG_Bx        ((1<<_SIZE_Bx)-1)
#define _MAXARG_sBx        (_MAXARG_Bx>>1)         /* 'sBx' is signed */
#else
#define _MAXARG_Bx        _MAX_INT
#define _MAXARG_sBx        _MAX_INT
#endif

#if _SIZE_Ax < _LUAI_BITSINT-1
#define _MAXARG_Ax	((1<<_SIZE_Ax)-1)
#else
#define _MAXARG_Ax	_MAX_INT
#endif


#define _MAXARG_A        ((1<<_SIZE_A)-1)
#define _MAXARG_B        ((1<<_SIZE_B)-1)
#define _MAXARG_C        ((1<<_SIZE_C)-1)


/* creates a _mask with 'n' 1 bits at position 'p' */
#define _MASK1(n,p)	((~((~(_Instruction)0)<<(n)))<<(p))

/* creates a _mask with 'n' 0 bits at position 'p' */
#define _MASK0(n,p)	(~_MASK1(n,p))

/*
** the following macros help to manipulate instructions
*/

#define _GET_OPCODE(i)	(_cast(_OpCode, ((i)>>_POS_OP) & _MASK1(_SIZE_OP,0)))
#define _SET_OPCODE(i,o)	((i) = (((i)&_MASK0(_SIZE_OP,_POS_OP)) | \
		((_cast(_Instruction, o)<<_POS_OP)&_MASK1(_SIZE_OP,_POS_OP))))

#define _getarg(i,pos,size)	(_cast(int, ((i)>>pos) & _MASK1(size,0)))
#define _setarg(i,v,pos,size)	((i) = (((i)&_MASK0(size,pos)) | \
                ((_cast(_Instruction, v)<<pos)&_MASK1(size,pos))))

#define _GETARG_A(i)	_getarg(i, _POS_A, _SIZE_A)
#define _SETARG_A(i,v)	_setarg(i, v, _POS_A, _SIZE_A)

#define _GETARG_B(i)	_getarg(i, _POS_B, _SIZE_B)
#define _SETARG_B(i,v)	_setarg(i, v, _POS_B, _SIZE_B)

#define _GETARG_C(i)	_getarg(i, _POS_C, _SIZE_C)
#define _SETARG_C(i,v)	_setarg(i, v, _POS_C, _SIZE_C)

#define _GETARG_Bx(i)	_getarg(i, _POS_Bx, _SIZE_Bx)
#define _SETARG_Bx(i,v)	_setarg(i, v, _POS_Bx, _SIZE_Bx)

#define _GETARG_Ax(i)	_getarg(i, _POS_Ax, _SIZE_Ax)
#define _SETARG_Ax(i,v)	_setarg(i, v, _POS_Ax, _SIZE_Ax)

#define _GETARG_sBx(i)	(_GETARG_Bx(i)-_MAXARG_sBx)
#define _SETARG_sBx(i,b)	_SETARG_Bx((i),_cast(unsigned int, (b)+_MAXARG_sBx))


#define _CREATE_ABC(o,a,b,c)	((_cast(_Instruction, o)<<_POS_OP) \
			| (_cast(_Instruction, a)<<_POS_A) \
			| (_cast(_Instruction, b)<<_POS_B) \
			| (_cast(_Instruction, c)<<_POS_C))

#define _CREATE_ABx(o,a,bc)	((_cast(_Instruction, o)<<_POS_OP) \
			| (_cast(_Instruction, a)<<_POS_A) \
			| (_cast(_Instruction, bc)<<_POS_Bx))

#define _CREATE_Ax(o,a)		((_cast(_Instruction, o)<<_POS_OP) \
			| (_cast(_Instruction, a)<<_POS_Ax))


/*
** Macros to operate RK indices
*/

/* this bit 1 means constant (0 means register) */
#define _BITRK		(1 << (_SIZE_B - 1))

/* test whether value is a constant */
#define _ISK(x)		((x) & _BITRK)

/* gets the index of the constant */
#define _INDEXK(r)	((int)(r) & ~_BITRK)

#define _MAXINDEXRK	(_BITRK - 1)

/* code a constant index as a RK value */
#define _RKASK(x)	((x) | _BITRK)


/*
** invalid register that fits in 8 bits
*/
#define _NO_REG		_MAXARG_A


/*
** R(x) - register
** Kst(x) - constant (in constant table)
** RK(x) == if _ISK(x) then Kst(_INDEXK(x)) else R(x)
*/


/*
** grep "ORDER OP" if you change these enums
*/

typedef enum {
	/*----------------------------------------------------------------------
	name		args	description
	------------------------------------------------------------------------*/
	OP_MOVE,/*	A B	R(A) := R(B)					*/
	OP_LOADK,/*	A Bx	R(A) := Kst(Bx)					*/
	OP_LOADKPATH,/*	A Bx	R(A) := Kst(Bx)					*/
	OP_LOADKX,/*	A 	R(A) := Kst(extra arg)				*/
	OP_LOADBOOL,/*	A B C	R(A) := (Bool)B; if (C) pc++			*/
	OP_LOADNIL,/*	A B	R(A), R(A+1), ..., R(A+B) := nil		*/
	OP_GETUPVAL,/*	A B	R(A) := UpValue[B]				*/

	OP_GETTABUP,/*	A B C	R(A) := UpValue[B][RK(C)]			*/
	OP_GETTABLE,/*	A B C	R(A) := R(B)[RK(C)]				*/

	OP_SETTABUP,/*	A B C	UpValue[A][RK(B)] := RK(C)			*/
	OP_SETUPVAL,/*	A B	UpValue[B] := R(A)				*/
	OP_SETTABLE,/*	A B C	R(A)[RK(B)] := RK(C)				*/

	OP_NEWTABLE,/*	A B C	R(A) := {} (size = B,C)				*/

	OP_SELF,/*	A B C	R(A+1) := R(B); R(A) := R(B)[RK(C)]		*/

	OP_ADD,/*	A B C	R(A) := RK(B) + RK(C)				*/
	OP_SUB,/*	A B C	R(A) := RK(B) - RK(C)				*/
	OP_MUL,/*	A B C	R(A) := RK(B) * RK(C)				*/
	OP_MOD,/*	A B C	R(A) := RK(B) % RK(C)				*/
	OP_POW,/*	A B C	R(A) := RK(B) ^ RK(C)				*/
	OP_DIV,/*	A B C	R(A) := RK(B) / RK(C)				*/
	OP_IDIV,/*	A B C	R(A) := RK(B) // RK(C)				*/
	OP_BAND,/*	A B C	R(A) := RK(B) & RK(C)				*/
	OP_BOR,/*	A B C	R(A) := RK(B) | RK(C)				*/
	OP_BXOR,/*	A B C	R(A) := RK(B) ~ RK(C)				*/
	OP_SHL,/*	A B C	R(A) := RK(B) << RK(C)				*/
	OP_SHR,/*	A B C	R(A) := RK(B) >> RK(C)				*/
	OP_UNM,/*	A B	R(A) := -R(B)					*/
	OP_BNOT,/*	A B	R(A) := ~R(B)					*/
	OP_NOT,/*	A B	R(A) := not R(B)				*/
	OP_LEN,/*	A B	R(A) := length of R(B)				*/

	OP_CONCAT,/*	A B C	R(A) := R(B).. ... ..R(C)			*/

	OP_JMP,/*	A sBx	pc+=sBx; if (A) close all upvalues >= R(A - 1)	*/
	OP_EQ,/*	A B C	if ((RK(B) == RK(C)) ~= A) then pc++		*/
	OP_LT,/*	A B C	if ((RK(B) <  RK(C)) ~= A) then pc++		*/
	OP_LE,/*	A B C	if ((RK(B) <= RK(C)) ~= A) then pc++		*/

	OP_TEST,/*	A C	if not (R(A) <=> C) then pc++			*/
	OP_TESTSET,/*	A B C	if (R(B) <=> C) then R(A) := R(B) else pc++	*/

	OP_CALL,/*	A B C	R(A), ... ,R(A+C-2) := R(A)(R(A+1), ... ,R(A+B-1)) */
	OP_TAILCALL,/*	A B C	return R(A)(R(A+1), ... ,R(A+B-1))		*/
	OP_RETURN,/*	A B	return R(A), ... ,R(A+B-2)	(see note)	*/

	OP_FORLOOP,/*	A sBx	R(A)+=R(A+2);
				if R(A) <?= R(A+1) then { pc+=sBx; R(A+3)=R(A) }*/
	OP_FORPREP,/*	A sBx	R(A)-=R(A+2); pc+=sBx				*/

	OP_TFORCALL,/*	A C	R(A+3), ... ,R(A+2+C) := R(A)(R(A+1), R(A+2));	*/
	OP_TFORLOOP,/*	A sBx	if R(A+1) ~= nil then { R(A)=R(A+1); pc += sBx }*/

	OP_SETLIST,/*	A B C	R(A)[(C-1)*FPF+i] := R(A+i), 1 <= i <= B	*/

	OP_CLOSURE,/*	A Bx	R(A) := closure(KPROTO[Bx])			*/

	OP_VARARG,/*	A B	R(A), R(A+1), ..., R(A+B-2) = vararg		*/

	OP_EXTRAARG/*	Ax	extra (larger) argument for previous opcode	*/
} _OpCode;


#define _NUM_OPCODES	(_cast(int, OP_EXTRAARG) + 1)



/*===========================================================================
  Notes:
  (*) In OP_CALL, if (B == 0) then B = top. If (C == 0), then 'top' is
  set to last_result+1, so _next open instruction (OP_CALL, OP_RETURN,
  OP_SETLIST) may use 'top'.

  (*) In OP_VARARG, if (B == 0) then use actual number of varargs and
  set top (like in OP_CALL with C == 0).

  (*) In OP_RETURN, if (B == 0) then return up to 'top'.

  (*) In OP_SETLIST, if (B == 0) then B = 'top'; if (C == 0) then _next
  'instruction' is EXTRAARG(real C).

  (*) In OP_LOADKX, the _next 'instruction' is always EXTRAARG.

  (*) For comparisons, A specifies what condition the test should accept
  (true or false).

  (*) All 'skips' (pc++) assume that _next instruction is a jump.

===========================================================================*/


/*
** masks for instruction properties. The format is:
** bits 0-1: op mode
** bits 2-3: C arg mode
** bits 4-5: B arg mode
** bit 6: instruction set register A
** bit 7: operator is a test (_next instruction must be a jump)
*/

enum _OpArgMask {
	OpArgN,  /* argument is not used */
	OpArgU,  /* argument is used */
	OpArgR,  /* argument is a register or a jump offset */
	OpArgK   /* argument is a constant or register/constant */
};

_LUAI_DDEC const _lu_byte _luaP_opmodes[_NUM_OPCODES];

#define _getOpMode(m)	(_cast(enum _OpMode, _luaP_opmodes[m] & 3))
#define _getBMode(m)	(_cast(enum _OpArgMask, (_luaP_opmodes[m] >> 4) & 3))
#define _getCMode(m)	(_cast(enum _OpArgMask, (_luaP_opmodes[m] >> 2) & 3))
#define _testAMode(m)	(_luaP_opmodes[m] & (1 << 6))
#define _testTMode(m)	(_luaP_opmodes[m] & (1 << 7))


_LUAI_DDEC const char* const _luaP_opnames[_NUM_OPCODES + 1];  /* opcode names */


/* number of list items to accumulate before a SETLIST instruction */
#define _LFIELDS_PER_FLUSH	50


#endif
