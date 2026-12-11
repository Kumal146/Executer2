/*
** $Id: lctype.h,v 1.12 2011/07/15 12:50:29 roberto Exp $
** 'ctype' functions for Lua
** See Copyright Notice in lua.h
*/

#ifndef _lctype_h
#define _lctype_h

#include "_lua.h"


/*
** WARNING: the functions defined here do not necessarily correspond
** to the similar functions in the standard C ctype.h. They are
** optimized for the specific needs of Lua
*/

#if !defined(__LUA_USE_CTYPE)

#if 'A' == 65 && '0' == 48
/* ASCII case: can use its own tables; faster and fixed */
#define __LUA_USE_CTYPE	0
#else
/* must use standard C ctype */
#define __LUA_USE_CTYPE	1
#endif

#endif


#if !__LUA_USE_CTYPE	/* { */

#include <limits.h>

#include "_llimits.h"


#define _ALPHABIT	0
#define _DIGITBIT	1
#define _PRINTBIT	2
#define _SPACEBIT	3
#define _XDIGITBIT	4


#define _MASK(B)		(1 << (B))


/*
** add 1 to char to allow index -1 (_EOZ)
*/
#define _testprop(c,p)	(_luai_ctype_[(c)+1] & (p))

/*
** 'lalpha' (Lua alphabetic) and 'lalnum' (Lua alphanumeric) both include '_'
*/
#define _lislalpha(c)	_testprop(c, _MASK(_ALPHABIT))
#define _lislalnum(c)	_testprop(c, (_MASK(_ALPHABIT) | _MASK(_DIGITBIT)))
#define _lisdigit(c)	_testprop(c, _MASK(_DIGITBIT))
#define _lisspace(c)	_testprop(c, _MASK(_SPACEBIT))
#define _lisprint(c)	_testprop(c, _MASK(_PRINTBIT))
#define _lisxdigit(c)	_testprop(c, _MASK(_XDIGITBIT))

/*
** this '_ltolower' only works for alphabetic characters
*/
#define _ltolower(c)	((c) | ('A' ^ 'a'))


/* two more entries for 0 and -1 (_EOZ) */
_LUAI_DDEC const _lu_byte _luai_ctype_[UCHAR_MAX + 2];


#else			/* }{ */

/*
** use standard C ctypes
*/

#include <ctype.h>


#define _lislalpha(c)	(isalpha(c) || (c) == '_')
#define _lislalnum(c)	(isalnum(c) || (c) == '_')
#define _lisdigit(c)	(isdigit(c))
#define _lisspace(c)	(isspace(c))
#define _lisprint(c)	(isprint(c))
#define _lisxdigit(c)	(isxdigit(c))

#define _ltolower(c)	(tolower(c))

#endif			/* } */

#endif

