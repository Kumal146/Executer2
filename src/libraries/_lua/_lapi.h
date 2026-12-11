/*
** $Id: lapi.h,v 2.9 2015/03/06 19:49:50 roberto Exp $
** Auxiliary functions from Lua API
** See Copyright Notice in lua.h
*/

#ifndef _lapi_h
#define _lapi_h


#include "_llimits.h"
#include "_lstate.h"

#define _api_incr_top(L)   {L->top++; _api_check(L, L->top <= L->ci->top, \
				"stack overflow");}

#define _adjustresults(L,nres) \
    { if ((nres) == _LUA_MULTRET && L->ci->top < L->top) L->ci->top = L->top; }

#define _api_checknelems(L,n)	_api_check(L, (n) < (L->top - L->ci->func), \
				  "not enough elements in the stack")


#endif
