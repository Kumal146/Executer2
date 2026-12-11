/*
** $Id: luaconf.h,v 1.251 2015/05/20 17:39:23 roberto Exp $
** Configuration file for Lua
** See Copyright Notice in lua.h
*/


#ifndef _luaconf_h
#define _luaconf_h

#include <limits.h>
#include <stddef.h>
#include <math.h>


/*
** ===================================================================
** Search for "@@" to find all configurable definitions.
** ===================================================================
*/


/*
** {====================================================================
** System Configuration: macros to adapt (if needed) Lua to some
** particular platform, for instance compiling it with 32-bit numbers or
** restricting it to C89.
** =====================================================================
*/

/*
@@ LUA_32BITS enables Lua with 32-bit integers and 32-bit floats. You
** can also define LUA_32BITS in the make file, but changing here you
** ensure that all software connected to Lua will be compiled with the
** same configuration.
*/
/* #define LUA_32BITS */


/*
@@ _LUA_USE_C89 controls the use of non-ISO-C89 features.
** Define it if you want Lua to avoid the use of a few C99 features
** or Windows-specific features on Windows.
*/
/* #define _LUA_USE_C89 */


/*
** By default, Lua on Windows use (some) specific Windows features
*/
#if !defined(_LUA_USE_C89) && defined(_WIN32) && !defined(_WIN32_WCE)
#define _LUA_USE_WINDOWS  /* enable goodies for regular Windows */
#endif


#if defined(_LUA_USE_WINDOWS)
#define _LUA_DL_DLL	/* enable support for DLL */
#define _LUA_USE_C89	/* broadly, Windows is C89 */
#endif


#if defined(LUA_USE_LINUX)
#define _LUA_USE_POSIX
#define _LUA_USE_DLOPEN		/* needs an extra library: -ldl */
#define _LUA_USE_READLINE	/* needs some extra libraries */
#endif


#if defined(LUA_USE_MACOSX)
#define _LUA_USE_POSIX
#define _LUA_USE_DLOPEN		/* MacOS does not need -ldl */
#define _LUA_USE_READLINE	/* needs an extra library: -lreadline */
#endif


/*
@@ _LUA_C89_NUMBERS ensures that Lua uses the largest types available for
** C89 ('long' and 'double'); Windows always has '__int64', so it does
** not need to use this case.
*/
#if defined(_LUA_USE_C89) && !defined(_LUA_USE_WINDOWS)
#define _LUA_C89_NUMBERS
#endif



/*
@@ _LUAI_BITSINT defines the (minimum) number of bits in an 'int'.
*/
/* avoid undefined shifts */
#if ((INT_MAX >> 15) >> 15) >= 1
#define _LUAI_BITSINT	32
#else
/* 'int' always must have at least 16 bits */
#define _LUAI_BITSINT	16
#endif


/*
@@ _LUA_INT_TYPE defines the type for Lua integers.
@@ _LUA_FLOAT_TYPE defines the type for Lua floats.
** Lua should work fine with any mix of these options (if supported
** by your C compiler). The usual configurations are 64-bit integers
** and 'double' (the default), 32-bit integers and 'float' (for
** restricted platforms), and 'long'/'double' (for C compilers not
** compliant with C99, which may not have support for 'long long').
*/

/* predefined options for _LUA_INT_TYPE */
#define _LUA_INT_INT		1
#define _LUA_INT_LONG		2
#define _LUA_INT_LONGLONG	3

/* predefined options for _LUA_FLOAT_TYPE */
#define _LUA_FLOAT_FLOAT		1
#define _LUA_FLOAT_DOUBLE	2
#define _LUA_FLOAT_LONGDOUBLE	3

#if defined(LUA_32BITS)		/* { */
/*
** 32-bit integers and 'float'
*/
#if _LUAI_BITSINT >= 32  /* use 'int' if big enough */
#define _LUA_INT_TYPE	_LUA_INT_INT
#else  /* otherwise use 'long' */
#define _LUA_INT_TYPE	_LUA_INT_LONG
#endif
#define _LUA_FLOAT_TYPE	_LUA_FLOAT_FLOAT

#elif defined(_LUA_C89_NUMBERS)	/* }{ */
/*
** largest types available for C89 ('long' and 'double')
*/
#define _LUA_INT_TYPE	_LUA_INT_LONG
#define _LUA_FLOAT_TYPE	_LUA_FLOAT_DOUBLE

#endif				/* } */


/*
** default configuration for 64-bit Lua ('long long' and 'double')
*/
#if !defined(_LUA_INT_TYPE)
#define _LUA_INT_TYPE	_LUA_INT_LONGLONG
#endif

#if !defined(_LUA_FLOAT_TYPE)
#define _LUA_FLOAT_TYPE	_LUA_FLOAT_DOUBLE
#endif								/* } */

/* }================================================================== */




/*
** {==================================================================
** Configuration for Paths.
** ===================================================================
*/

/*
@@ _LUA_PATH_DEFAULT is the default path that Lua uses to look for
** Lua libraries.
@@ _LUA_CPATH_DEFAULT is the default path that Lua uses to look for
** C libraries.
** CHANGE them if your machine has a non-conventional directory
** hierarchy or if you want to install your libraries in
** non-conventional directories.
*/
#define _LUA_VDIR	_LUA_VERSION_MAJOR "." _LUA_VERSION_MINOR
#if defined(_WIN32)	/* { */
/*
** In Windows, any exclamation mark ('!') in the path is replaced by the
** path of the directory of the executable file of the current process.
*/
#define _LUA_LDIR	"!\\lua\\"
#define _LUA_CDIR	"!\\"
#define _LUA_SHRDIR	"!\\..\\share\\lua\\" _LUA_VDIR "\\"
#define _LUA_PATH_DEFAULT  \
		_LUA_LDIR"?.lua;"  _LUA_LDIR"?\\init.lua;" \
		_LUA_CDIR"?.lua;"  _LUA_CDIR"?\\init.lua;" \
		_LUA_SHRDIR"?.lua;" _LUA_SHRDIR"?\\init.lua;" \
		".\\?.lua;" ".\\?\\init.lua"
#define _LUA_CPATH_DEFAULT \
		_LUA_CDIR"?.dll;" \
		_LUA_CDIR"..\\lib\\lua\\" _LUA_VDIR "\\?.dll;" \
		_LUA_CDIR"loadall.dll;" ".\\?.dll"

#else			/* }{ */

#define _LUA_ROOT	"/usr/local/"
#define _LUA_LDIR	_LUA_ROOT "share/lua/" _LUA_VDIR "/"
#define _LUA_CDIR	_LUA_ROOT "lib/lua/" _LUA_VDIR "/"
#define _LUA_PATH_DEFAULT  \
		_LUA_LDIR"?.lua;"  _LUA_LDIR"?/init.lua;" \
		_LUA_CDIR"?.lua;"  _LUA_CDIR"?/init.lua;" \
		"./?.lua;" "./?/init.lua"
#define _LUA_CPATH_DEFAULT \
		_LUA_CDIR"?.so;" _LUA_CDIR"loadall.so;" "./?.so"
#endif			/* } */


/*
@@ _LUA_DIRSEP is the directory separator (for submodules).
** CHANGE it if your machine does not use "/" as the directory separator
** and is not Windows. (On Windows Lua automatically uses "\".)
*/
#if defined(_WIN32)
#define _LUA_DIRSEP	"\\"
#else
#define _LUA_DIRSEP	"/"
#endif

/* }================================================================== */


/*
** {==================================================================
** Marks for exported symbols in the C code
** ===================================================================
*/

/*
@@ _LUA_API is a mark for all core API functions.
@@ _LUALIB_API is a mark for all auxiliary library functions.
@@ _LUAMOD_API is a mark for all standard library opening functions.
** CHANGE them if you need to define those functions in some special way.
** For instance, if you want to create one Windows DLL with the core and
** the libraries, you may want to use the following definition (define
** LUA_BUILD_AS_DLL to get it).
*/
#if defined(LUA_BUILD_AS_DLL)	/* { */

#if defined(_LUA_CORE) || defined(_LUA_LIB)	/* { */
#define _LUA_API __declspec(dllexport)
#else						/* }{ */
#define _LUA_API __declspec(dllimport)
#endif						/* } */

#else				/* }{ */

#define _LUA_API		extern

#endif				/* } */


/* more often than not the libs go together with the core */
#define _LUALIB_API	_LUA_API
#define _LUAMOD_API	_LUALIB_API


/*
@@ _LUAI_FUNC is a mark for all extern functions that are not to be
** exported to outside modules.
@@ _LUAI_DDEF and _LUAI_DDEC are marks for all extern (const) variables
** that are not to be exported to outside modules (_LUAI_DDEF for
** definitions and _LUAI_DDEC for declarations).
** CHANGE them if you need to mark them in some special way. Elf/gcc
** (versions 3.2 and later) mark them as "hidden" to optimize access
** when Lua is compiled as a shared library. Not all elf targets support
** this attribute. Unfortunately, gcc does not offer a way to _check
** whether the target offers that support, and those without support
** give a warning about it. To avoid these warnings, change to the
** default definition.
*/
#if defined(__GNUC__) && ((__GNUC__*100 + __GNUC_MINOR__) >= 302) && \
    defined(__ELF__)		/* { */
#define _LUAI_FUNC	__attribute__((visibility("hidden"))) extern
#else				/* }{ */
#define _LUAI_FUNC	extern
#endif				/* } */

#define _LUAI_DDEC	_LUAI_FUNC
#define _LUAI_DDEF	/* empty */

/* }================================================================== */


/*
** {==================================================================
** Compatibility with previous versions
** ===================================================================
*/

/*
@@ LUA_COMPAT_5_2 controls other macros for compatibility with Lua 5.2.
@@ LUA_COMPAT_5_1 controls other macros for compatibility with Lua 5.1.
** You can define it to get all options, or change specific options
** to fit your specific needs.
*/
#if defined(LUA_COMPAT_5_2)	/* { */

/*
@@ _LUA_COMPAT_MATHLIB controls the presence of several deprecated
** functions in the mathematical library.
*/
#define _LUA_COMPAT_MATHLIB

/*
@@ _LUA_COMPAT_BITLIB controls the presence of library 'bit32'.
*/
#define _LUA_COMPAT_BITLIB

/*
@@ _LUA_COMPAT_IPAIRS controls the effectiveness of the __ipairs metamethod.
*/
#define _LUA_COMPAT_IPAIRS

/*
@@ _LUA_COMPAT_APIINTCASTS controls the presence of macros for
** manipulating other integer types (_lua_pushunsigned, _lua_tounsigned,
** _luaL_checkint, _luaL_checklong, etc.)
*/
#define _LUA_COMPAT_APIINTCASTS

#endif				/* } */


#if defined(LUA_COMPAT_5_1)	/* { */

/* Incompatibilities from 5.2 -> 5.3 */
#define _LUA_COMPAT_MATHLIB
#define _LUA_COMPAT_APIINTCASTS

/*
@@ _LUA_COMPAT_UNPACK controls the presence of global '_unpack'.
** You can replace it with 'table._unpack'.
*/
#define _LUA_COMPAT_UNPACK

/*
@@ _LUA_COMPAT_LOADERS controls the presence of table 'package.loaders'.
** You can replace it with 'package.searchers'.
*/
#define _LUA_COMPAT_LOADERS

/*
@@ macro '_lua_cpcall' emulates deprecated function _lua_cpcall.
** You can call your C function directly (with light C functions).
*/
#define _lua_cpcall(L,f,_u)  \
	(_lua_pushcfunction(L, (f)), \
	 lua_pushlightuserdata(L,(_u)), \
	 _lua_pcall(L,1,0,0))


/*
@@ _LUA_COMPAT_LOG10 defines the function 'log10' in the math library.
** You can rewrite 'log10(x)' as 'log(x, 10)'.
*/
#define _LUA_COMPAT_LOG10

/*
@@ _LUA_COMPAT_LOADSTRING defines the function 'loadstring' in the base
** library. You can rewrite 'loadstring(s)' as 'load(s)'.
*/
#define _LUA_COMPAT_LOADSTRING

/*
@@ _LUA_COMPAT_MAXN defines the function '_maxn' in the table library.
*/
#define _LUA_COMPAT_MAXN

/*
@@ The following macros supply trivial compatibility for some
** changes in the API. The macros themselves document how to
** change your code to avoid using them.
*/
#define _lua_strlen(L,i)		_lua_rawlen(L, (i))

#define _lua_objlen(L,i)		_lua_rawlen(L, (i))

#define _lua_equal(L,idx1,idx2)		lua_compare(L,(idx1),(idx2),_LUA_OPEQ)
#define _lua_lessthan(L,idx1,idx2)	lua_compare(L,(idx1),(idx2),_LUA_OPLT)

/*
@@ _LUA_COMPAT_MODULE controls compatibility with previous
** module functions 'module' (Lua) and '_luaL_register' (C).
*/
#define _LUA_COMPAT_MODULE

#endif				/* } */


/*
@@ LUA_COMPAT_FLOATSTRING makes Lua format integral floats without a
@@ a float mark ('.0').
** This macro is not on by default even in compatibility mode,
** because this is not really an incompatibility.
*/
/* #define LUA_COMPAT_FLOATSTRING */

/* }================================================================== */



/*
** {==================================================================
** Configuration for Numbers.
** Change these definitions if no predefined LUA_FLOAT_* / LUA_INT_*
** satisfy your needs.
** ===================================================================
*/

/*
@@ _LUA_NUMBER is the floating-point type used by Lua.
@@ _LUAI_UACNUMBER is the result of an 'usual argument conversion'
@@ over a floating number.
@@ _l_mathlim(x) corrects limit name 'x' to the proper float type
** by prefixing it with one of FLT/DBL/LDBL.
@@ _LUA_NUMBER_FRMLEN is the length modifier for writing floats.
@@ _LUA_NUMBER_FMT is the format for writing floats.
@@ _lua_number2str converts a float to a string.
@@ _l_mathop allows the addition of an 'l' or 'f' to all math operations.
@@ _lua_str2number converts a decimal numeric string to a number.
*/

#if _LUA_FLOAT_TYPE == _LUA_FLOAT_FLOAT		/* { single float */

#define _LUA_NUMBER	float

#define _l_mathlim(n)		(FLT_##n)

#define _LUAI_UACNUMBER	double

#define _LUA_NUMBER_FRMLEN	""
#define _LUA_NUMBER_FMT		"%.7g"

#define _l_mathop(op)		op##f

#define _lua_str2number(s,p)	strtof((s), (p))


#elif _LUA_FLOAT_TYPE == _LUA_FLOAT_LONGDOUBLE	/* }{ long double */

#define _LUA_NUMBER	long double

#define _l_mathlim(n)		(LDBL_##n)

#define _LUAI_UACNUMBER	long double

#define _LUA_NUMBER_FRMLEN	"L"
#define _LUA_NUMBER_FMT		"%.19Lg"

#define _l_mathop(op)		op##l

#define _lua_str2number(s,p)	strtold((s), (p))

#elif _LUA_FLOAT_TYPE == _LUA_FLOAT_DOUBLE	/* }{ double */

#define _LUA_NUMBER	double

#define _l_mathlim(n)		(DBL_##n)

#define _LUAI_UACNUMBER	double

#define _LUA_NUMBER_FRMLEN	""
#define _LUA_NUMBER_FMT		"%.14g"

#define _l_mathop(op)		op

#define _lua_str2number(s,p)	strtod((s), (p))

#else						/* }{ */

#error "numeric float type not defined"

#endif					/* } */


#define _l_floor(x)		(_l_mathop(floor)(x))

#define _lua_number2str(s,n)	sprintf((s), _LUA_NUMBER_FMT, (n))


/*
@@ _lua_numbertointeger converts a float number to an integer, or
** returns 0 if float is not within the range of a _lua_Integer.
** (The range comparisons are tricky because of rounding. The tests
** here assume a two-complement representation, where MININTEGER always
** has an exact representation as a float; MAXINTEGER may not have one,
** and therefore its conversion to float may have an ill-defined value.)
*/
#define _lua_numbertointeger(n,p) \
  ((n) >= (_LUA_NUMBER)(_LUA_MININTEGER) && \
   (n) < -(_LUA_NUMBER)(_LUA_MININTEGER) && \
      (*(p) = (_LUA_INTEGER)(n), 1))



/*
@@ _LUA_INTEGER is the integer type used by Lua.
**
@@ _LUA_UNSIGNED is the unsigned version of _LUA_INTEGER.
**
@@ _LUAI_UACINT is the result of an 'usual argument conversion'
@@ over a lUA_INTEGER.
@@ _LUA_INTEGER_FRMLEN is the length modifier for reading/writing integers.
@@ _LUA_INTEGER_FMT is the format for writing integers.
@@ _LUA_MAXINTEGER is the maximum value for a _LUA_INTEGER.
@@ _LUA_MININTEGER is the minimum value for a _LUA_INTEGER.
@@ _lua_integer2str converts an integer to a string.
*/


/* The following definitions are good for most cases here */

#define _LUA_INTEGER_FMT		"%" _LUA_INTEGER_FRMLEN "d"
#define _lua_integer2str(s,n)	sprintf((s), _LUA_INTEGER_FMT, (n))

#define _LUAI_UACINT		_LUA_INTEGER

/*
** use _LUAI_UACINT here to avoid problems with promotions (which
** can turn a comparison between unsigneds into a signed comparison)
*/
#define _LUA_UNSIGNED		unsigned _LUAI_UACINT


/* now the variable definitions */

#if _LUA_INT_TYPE == _LUA_INT_INT		/* { int */

#define _LUA_INTEGER		int
#define _LUA_INTEGER_FRMLEN	""

#define _LUA_MAXINTEGER		INT_MAX
#define _LUA_MININTEGER		INT_MIN

#elif _LUA_INT_TYPE == _LUA_INT_LONG	/* }{ long */

#define _LUA_INTEGER		long
#define _LUA_INTEGER_FRMLEN	"l"

#define _LUA_MAXINTEGER		LONG_MAX
#define _LUA_MININTEGER		LONG_MIN

#elif _LUA_INT_TYPE == _LUA_INT_LONGLONG	/* }{ long long */

#if defined(LLONG_MAX)		/* { */
/* use ISO C99 stuff */

#define _LUA_INTEGER		long long
#define _LUA_INTEGER_FRMLEN	"ll"

#define _LUA_MAXINTEGER		LLONG_MAX
#define _LUA_MININTEGER		LLONG_MIN

#elif defined(_LUA_USE_WINDOWS) /* }{ */
/* in Windows, can use specific Windows types */

#define _LUA_INTEGER		__int64
#define _LUA_INTEGER_FRMLEN	"I64"

#define _LUA_MAXINTEGER		_I64_MAX
#define _LUA_MININTEGER		_I64_MIN

#else				/* }{ */

#error "Compiler does not support 'long long'. Use option '-DLUA_32BITS' \
  or '-DLUA_C89_NUMBERS' (see file 'luaconf.h' for details)"

#endif				/* } */

#else				/* }{ */

#error "numeric integer type not defined"

#endif				/* } */

/* }================================================================== */


/*
** {==================================================================
** Dependencies with C99 and other C details
** ===================================================================
*/

/*
@@ _lua_strx2number converts an hexadecimal numeric string to a number.
** In C99, 'strtod' does that conversion. Otherwise, you can
** leave '_lua_strx2number' undefined and Lua will provide its own
** implementation.
*/
#if !defined(_LUA_USE_C89)
#define _lua_strx2number(s,p)	_lua_str2number(s,p)
#endif


/*
@@ _lua_number2strx converts a float to an hexadecimal numeric string. 
** In C99, 'sprintf' (with format specifiers '%a'/'%A') does that.
** Otherwise, you can leave '_lua_number2strx' undefined and Lua will
** provide its own implementation.
*/
#if !defined(_LUA_USE_C89)
#define _lua_number2strx(L,b,f,n)	sprintf(b,f,n)
#endif


/*
** 'strtof' and 'opf' variants for math functions are not valid in
** C89. Otherwise, the macro 'HUGE_VALF' is a good proxy for testing the
** availability of these variants. ('math.h' is already included in
** all files that use these macros.)
*/
#if defined(_LUA_USE_C89) || (defined(HUGE_VAL) && !defined(HUGE_VALF))
#undef _l_mathop  /* variants not available */
#undef _lua_str2number
#define _l_mathop(op)		(_lua_Number)op  /* no variant */
#define _lua_str2number(s,p)	((_lua_Number)strtod((s), (p)))
#endif


/*
@@ _LUA_KCONTEXT is the type of the context ('ctx') for continuation
** functions.  It must be a numerical type; Lua will use 'intptr_t' if
** available, otherwise it will use 'ptrdiff_t' (the nearest thing to
** 'intptr_t' in C89)
*/
#define _LUA_KCONTEXT	ptrdiff_t

#if !defined(_LUA_USE_C89) && defined(__STDC_VERSION__) && \
    __STDC_VERSION__ >= 199901L
#include <stdint.h>
#if defined(INTPTR_MAX)  /* even in C99 this type is optional */
#undef _LUA_KCONTEXT
#define _LUA_KCONTEXT	intptr_t
#endif
#endif


/*
@@ _lua_getlocaledecpoint gets the locale "radix character" (decimal point).
** Change that if you do not want to use C locales. (Code using this
** macro must include header 'locale.h'.)
*/
#if !defined(_lua_getlocaledecpoint)
#define _lua_getlocaledecpoint()		(localeconv()->decimal_point[0])
#endif

/* }================================================================== */


/*
** {==================================================================
** Language Variations
** =====================================================================
*/

/*
@@ LUA_NOCVTN2S/LUA_NOCVTS2N control how Lua performs some
** coercions. Define LUA_NOCVTN2S to turn off automatic coercion from
** numbers to strings. Define LUA_NOCVTS2N to turn off automatic
** coercion from strings to numbers.
*/
/* #define LUA_NOCVTN2S */
/* #define LUA_NOCVTS2N */


/*
@@ LUA_USE_APICHECK turns on several consistency checks on the C API.
** Define it as a help when debugging C code.
*/
#if defined(LUA_USE_APICHECK)
#include <assert.h>
#define _luai_apicheck(l,e)	assert(e)
#endif

/* }================================================================== */


/*
** {==================================================================
** Macros that affect the API and must be stable (that is, must be the
** same when you compile Lua and when you compile code that links to
** Lua). You probably do not want/need to change them.
** =====================================================================
*/

/*
@@ _LUAI_MAXSTACK limits the size of the Lua stack.
** CHANGE it if you need a different limit. This limit is arbitrary;
** its only purpose is to stop Lua from consuming unlimited stack
** space (and to reserve some numbers for pseudo-indices).
*/
#if _LUAI_BITSINT >= 32
#define _LUAI_MAXSTACK		1000000
#else
#define _LUAI_MAXSTACK		15000
#endif


/*
@@ _LUA_EXTRASPACE defines the size of a raw memory area associated with
** a Lua state with very fast access.
** CHANGE it if you need a different size.
*/
#define _LUA_EXTRASPACE		(sizeof(void *))


/*
@@ _LUA_IDSIZE gives the maximum size for the description of the source
@@ of a function in debug information.
** CHANGE it if you want a different size.
*/
#define _LUA_IDSIZE	60


/*
@@ _LUAL_BUFFERSIZE is the buffer size used by the lauxlib buffer system.
** CHANGE it if it uses too much C-stack space. (For long double,
** 'string.format("%.99f", 1e4932)' needs ~5030 bytes, so a
** smaller buffer would force a memory allocation for each call to
** 'string.format'.)
*/
#if defined(_LUA_FLOAT_LONGDOUBLE)
#define _LUAL_BUFFERSIZE		8192
#else
#define _LUAL_BUFFERSIZE   ((int)(0x80 * sizeof(void*) * sizeof(_lua_Integer)))
#endif

/* }================================================================== */


/*
@@ _LUA_QL describes how _error messages quote program elements.
** Lua does not use these macros anymore; they are here for
** compatibility only.
*/
#define _LUA_QL(x)	"'" x "'"
#define _LUA_QS		_LUA_QL("%s")




/* =================================================================== */

/*
** Local configuration. You can use this space to add your redefinitions
** without modifying the main part of the file.
*/





#endif

