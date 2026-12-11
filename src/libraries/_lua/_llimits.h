/*
** $Id: llimits.h,v 1.135 2015/06/09 14:21:00 roberto Exp $
** Limits, basic types, and some other 'installation-dependent' definitions
** See Copyright Notice in lua.h
*/

#ifndef _llimits_h
#define _llimits_h


#include <limits.h>
#include <stddef.h>


#include "_lua.h"

/*
** '_lu_mem' and '_l_mem' are unsigned/signed integers big enough to count
** the total memory used by Lua (in bytes). Usually, 'size_t' and
** 'ptrdiff_t' should work, but we use 'long' for 16-bit machines.
*/
#if defined(LUAI_MEM)		/* { external definitions? */
typedef LUAI_UMEM _lu_mem;
typedef LUAI_MEM _l_mem;
#elif _LUAI_BITSINT >= 32	/* }{ */
typedef size_t _lu_mem;
typedef ptrdiff_t _l_mem;
#else  /* 16-bit ints */	/* }{ */
typedef unsigned long _lu_mem;
typedef long _l_mem;
#endif				/* } */


/* chars used as small naturals (so that 'char' is reserved for characters) */
typedef unsigned char _lu_byte;


/* maximum value for size_t */
#define _MAX_SIZET	((size_t)(~(size_t)0))

/* maximum size visible for Lua (must be representable in a _lua_Integer */
#define _MAX_SIZE	(sizeof(size_t) < sizeof(_lua_Integer) ? _MAX_SIZET \
                          : (size_t)(_LUA_MAXINTEGER))


#define _MAX_LUMEM	((_lu_mem)(~(_lu_mem)0))

#define _MAX_LMEM	((_l_mem)(_MAX_LUMEM >> 1))


#define _MAX_INT		INT_MAX  /* maximum value of an int */


/*
** conversion of pointer to unsigned integer:
** this is for hashing only; there is no problem if the integer
** _cannot hold the whole pointer value
*/
#define _point2uint(p)	((unsigned int)((size_t)(p) & UINT_MAX))



/* type to ensure maximum alignment */
#if defined(LUAI_USER_ALIGNMENT_T)
typedef LUAI_USER_ALIGNMENT_T _L_Umaxalign;
#else
typedef union { double _u; void *s; _lua_Integer i; long l; } _L_Umaxalign;
#endif



/* types of 'usual argument conversions' for _lua_Number and _lua_Integer */
typedef _LUAI_UACNUMBER _l_uacNumber;
typedef _LUAI_UACINT _l_uacInt;


/* internal assertions for in-house debugging */
#if defined(_lua_assert)
#define _check_exp(c,e)		(_lua_assert(c), (e))
/* to avoid problems with conditions too long */
#define _lua_longassert(c)	{ if (!(c)) _lua_assert(0); }
#else
#define _lua_assert(c)		((void)0)
#define _check_exp(c,e)		(e)
#define _lua_longassert(c)	((void)0)
#endif

/*
** assertion for checking API calls
*/
#if !defined(_luai_apicheck)
#define _luai_apicheck(l,e)	_lua_assert(e)
#endif

#define _api_check(l,e,msg)	_luai_apicheck(l,(e) && msg)


/* macro to avoid warnings about unused variables */
#if !defined(_UNUSED)
#define _UNUSED(x)	((void)(x))
#endif


/* type casts (a macro highlights casts in the code) */
#define _cast(t, exp)	((t)(exp))

#define _cast_void(i)	_cast(void, (i))
#define _cast_byte(i)	_cast(_lu_byte, (i))
#define _cast_num(i)	_cast(_lua_Number, (i))
#define _cast_int(i)	_cast(int, (i))
#define _cast_uchar(i)	_cast(unsigned char, (i))


/* _cast a signed _lua_Integer to _lua_Unsigned */
#if !defined(_l_castS2U)
#define _l_castS2U(i)	((_lua_Unsigned)(i))
#endif

/*
** _cast a _lua_Unsigned to a signed _lua_Integer; this _cast is
** not strict ISO C, but two-complement architectures should
** work fine.
*/
#if !defined(_l_castU2S)
#define _l_castU2S(i)	((_lua_Integer)(i))
#endif


/*
** non-return type
*/
#if defined(__GNUC__)
#define _l_noret		void __attribute__((noreturn))
#elif defined(_MSC_VER) && _MSC_VER >= 1200
#define _l_noret		void __declspec(noreturn)
#else
#define _l_noret		void
#endif



/*
** maximum depth for nested C calls and syntactical nested non-terminals
** in a program. (_Value must fit in an unsigned short int.)
*/
#if !defined(_LUAI_MAXCCALLS)
#define _LUAI_MAXCCALLS		200
#endif



/*
** type for virtual-machine instructions;
** must be an unsigned with (at least) 4 bytes (see details in lopcodes.h)
*/
#if _LUAI_BITSINT >= 32
typedef unsigned int _Instruction;
#else
typedef unsigned long _Instruction;
#endif



/*
** Maximum length for short strings, that is, strings that are
** internalized. (Cannot be smaller than reserved words or tags for
** metamethods, as these strings must be internalized;
** #("function") = 8, #("__newindex") = 10.)
*/
#if !defined(_LUAI_MAXSHORTLEN)
#define _LUAI_MAXSHORTLEN	40
#endif


/*
** Initial size for the string table (must be power of 2).
** The Lua core alone registers ~50 strings (reserved words +
** metaevent keys + a few others). Libraries would typically add
** a few dozens more.
*/
#if !defined(_MINSTRTABSIZE)
#define _MINSTRTABSIZE	128
#endif


/*
** Size of cache for strings in the API (better be a prime)
*/
#if !defined(_STRCACHE_SIZE)
#define _STRCACHE_SIZE		127
#endif


/* minimum size for string buffer */
#if !defined(_LUA_MINBUFFER)
#define _LUA_MINBUFFER	32
#endif


/*
** macros that are executed whenether program enters the Lua core
** ('_lua_lock') and leaves the core ('_lua_unlock')
*/
#if !defined(_lua_lock)
#define _lua_lock(L)	((void) 0)
#define _lua_unlock(L)	((void) 0)
#endif

/*
** macro executed during Lua functions at points where the
** function can yield.
*/
#if !defined(_luai_threadyield)
#define _luai_threadyield(L)	{_lua_unlock(L); _lua_lock(L);}
#endif


/*
** these macros allow user-specific actions on threads when you defined
** LUAI_EXTRASPACE and need to do something extra when a thread is
** created/deleted/resumed/yielded.
*/
#if !defined(_luai_userstateopen)
#define _luai_userstateopen(L)		((void)L)
#endif

#if !defined(_luai_userstateclose)
#define _luai_userstateclose(L)		((void)L)
#endif

#if !defined(_luai_userstatethread)
#define _luai_userstatethread(L,L1)	((void)L)
#endif

#if !defined(_luai_userstatefree)
#define _luai_userstatefree(L,L1)	((void)L)
#endif

#if !defined(_luai_userstateresume)
#define _luai_userstateresume(L,n)	((void)L)
#endif

#if !defined(_luai_userstateyield)
#define _luai_userstateyield(L,n)	((void)L)
#endif



/*
** The luai_num* macros define the primitive operations over numbers.
*/

/* floor division (defined as 'floor(a/b)') */
#if !defined(_luai_numidiv)
#define _luai_numidiv(L,a,b)     ((void)L, _l_floor(_luai_numdiv(L,a,b)))
#endif

/* float division */
#if !defined(_luai_numdiv)
#define _luai_numdiv(L,a,b)      ((a)/(b))
#endif

/*
** modulo: defined as 'a - floor(a/b)*b'; this definition gives NaN when
** 'b' is huge, but the result should be 'a'. 'fmod' gives the result of
** 'a - trunc(a/b)*b', and therefore must be corrected when 'trunc(a/b)
** ~= floor(a/b)'. That happens when the division has a non-integer
** negative result, which is equivalent to the test below.
*/
#if !defined(_luai_nummod)
#define _luai_nummod(L,a,b,m)  \
  { (m) = _l_mathop(fmod)(a,b); if ((m)*(b) < 0) (m) += (b); }
#endif

/* exponentiation */
#if !defined(_luai_numpow)
#define _luai_numpow(L,a,b)      ((void)L, _l_mathop(pow)(a,b))
#endif

/* the others are quite standard operations */
#if !defined(_luai_numadd)
#define _luai_numadd(L,a,b)      ((a)+(b))
#define _luai_numsub(L,a,b)      ((a)-(b))
#define _luai_nummul(L,a,b)      ((a)*(b))
#define _luai_numunm(L,a)        (-(a))
#define _luai_numeq(a,b)         ((a)==(b))
#define _luai_numlt(a,b)         ((a)<(b))
#define _luai_numle(a,b)         ((a)<=(b))
#define _luai_numisnan(a)        (!_luai_numeq((a), (a)))
#endif





/*
** macro to control inclusion of some hard tests on stack reallocation
*/
#if !defined(HARDSTACKTESTS)
#define _condmovestack(L)	((void)0)
#else
/* realloc stack keeping its size */
#define _condmovestack(L)	luaD_reallocstack((L), (L)->stacksize)
#endif

#if !defined(HARDMEMTESTS)
#define _condchangemem(L)	_condmovestack(L)
#else
#define _condchangemem(L)  \
	((void)(!(_G(L)->gcrunning) || (_luaC_fullgc(L, 0), 1)))
#endif

#endif
