/*
** $Id: lapi.c,v 2.249 2015/04/06 12:23:48 roberto Exp $
** Lua API
** See Copyright Notice in lua.h
*/

#define _lapi_c
#define _LUA_CORE

#include "_lprefix.h"


#include <stdarg.h>
#include <string.h>

#include "_lua.h"

#include "_lapi.h"
#include "_ldebug.h"
#include "_ldo.h"
#include "_lfunc.h"
#include "_lgc.h"
#include "_lmem.h"
#include "_lobject.h"
#include "_lstate.h"
#include "_lstring.h"
#include "_ltable.h"
#include "_ltm.h"
#include "_lundump.h"
#include "_lvm.h"
#include "_lauxlib.h"


const char _lua_ident[] =
  "$LuaVersion: " _LUA_COPYRIGHT " $"
  "$LuaAuthors: " _LUA_AUTHORS " $";


/* value at a non-valid index */
#define _NONVALIDVALUE		_cast(_TValue *, _luaO_nilobject)

/* corresponding test */
#define _isvalid(o)	((o) != _luaO_nilobject)

/* test for pseudo index */
#define _ispseudo(i)		((i) <= _LUA_REGISTRYINDEX)

/* test for upvalue */
#define _isupvalue(i)		((i) < _LUA_REGISTRYINDEX)

/* test for valid but not pseudo index */
#define _isstackindex(i, o)	(_isvalid(o) && !_ispseudo(i))

#define _api_checkvalidindex(l,o)  _api_check(l, _isvalid(o), "invalid index")

#define _api_checkstackindex(l, i, o)  \
	_api_check(l, _isstackindex(i, o), "index not in the stack")


static
#ifdef _MSC_VER
__forceinline
#endif
	_TValue *_index2addr (_lua_State *L, int idx) {
  _CallInfo *ci = L->ci;
  if (idx > 0) {
    _TValue *o = ci->func + idx;
    _api_check(L, idx <= ci->top - (ci->func + 1), "unacceptable index");
    if (o >= L->top) return _NONVALIDVALUE;
    else return o;
  }
  else if (!_ispseudo(idx)) {  /* negative index */
    _api_check(L, idx != 0 && -idx <= L->top - (ci->func + 1), "invalid index");
    return L->top + idx;
  }
  else if (idx == _LUA_REGISTRYINDEX)
    return &_G(L)->l_registry;
  else {  /* upvalues */
    idx = _LUA_REGISTRYINDEX - idx;
    _api_check(L, idx <= _MAXUPVAL + 1, "upvalue index too large");
    if (_ttislcf(ci->func))  /* light C function? */
      return _NONVALIDVALUE;  /* it has no upvalues */
    else {
      _CClosure *func = _clCvalue(ci->func);
      return (idx <= func->nupvalues) ? &func->upvalue[idx-1] : _NONVALIDVALUE;
    }
  }
}


/*
** to be called by 'lua_checkstack' in protected mode, to grow stack
** capturing memory errors
*/
static void _growstack (_lua_State *L, void *ud) {
  int size = *(int *)ud;
  _luaD_growstack(L, size);
}


_LUA_API int _lua_checkstack (_lua_State *L, int n) {
  int res;
  _CallInfo *ci = L->ci;
  _lua_lock(L);
  _api_check(L, n >= 0, "negative 'n'");
  if (L->stack_last - L->top > n)  /* stack large enough? */
    res = 1;  /* yes; _check is OK */
  else {  /* no; need to grow stack */
    int inuse = _cast_int(L->top - L->stack) + _EXTRA_STACK;
    if (inuse > _LUAI_MAXSTACK - n)  /* can grow without overflow? */
      res = 0;  /* no */
    else  /* try to grow stack */
      res = (_luaD_rawrunprotected(L, &_growstack, &n) == _LUA_OK);
  }
  if (res && ci->top < L->top + n)
    ci->top = L->top + n;  /* adjust frame top */
  _lua_unlock(L);
  return res;
}


_LUA_API void _lua_xmove (_lua_State *from, _lua_State *to, int n) {
  int i;
  if (from == to) return;
  _lua_lock(to);
  _api_checknelems(from, n);
  _api_check(from, _G(from) == _G(to), "moving among independent states");
  _api_check(from, to->ci->top - to->top >= n, "not enough elements to move");
  from->top -= n;
  for (i = 0; i < n; i++) {
    _setobj2s(to, to->top, from->top + i);
    _api_incr_top(to);
  }
  _lua_unlock(to);
}


_LUA_API _lua_CFunction _lua_atpanic (_lua_State *L, _lua_CFunction panicf) {
  _lua_CFunction old;
  _lua_lock(L);
  old = _G(L)->panic;
  _G(L)->panic = panicf;
  _lua_unlock(L);
  return old;
}


_LUA_API const _lua_Number *_lua_version (_lua_State *L) {
  static const _lua_Number version = _LUA_VERSION_NUM;
  if (L == NULL) return &version;
  else return _G(L)->version;
}



/*
** basic stack manipulation
*/


/*
** convert an acceptable stack index into an absolute index
*/
_LUA_API int _lua_absindex (_lua_State *L, int idx) {
  return (idx > 0 || _ispseudo(idx))
         ? idx
         : _cast_int(L->top - L->ci->func) + idx;
}


_LUA_API int _lua_gettop (_lua_State *L) {
  return _cast_int(L->top - (L->ci->func + 1));
}


_LUA_API void _lua_settop (_lua_State *L, int idx) {
  _StkId func = L->ci->func;
  _lua_lock(L);
  if (idx >= 0) {
    _api_check(L, idx <= L->stack_last - (func + 1), "new top too large");
    while (L->top < (func + 1) + idx)
      _setnilvalue(L->top++);
    L->top = (func + 1) + idx;
  }
  else {
    _api_check(L, -(idx+1) <= (L->top - (func + 1)), "invalid new top");
    L->top += idx+1;  /* 'subtract' index (index is negative) */
  }
  _lua_unlock(L);
}


/*
** Reverse the stack segment from 'from' to 'to'
** (auxiliary to 'lua_rotate')
*/
static void _reverse (_lua_State *L, _StkId from, _StkId to) {
  for (; from < to; from++, to--) {
    _TValue temp;
    _setobj(L, &temp, from);
    _setobjs2s(L, from, to);
    _setobj2s(L, to, &temp);
  }
}


/*
** Let x = AB, where A is a prefix of length 'n'. Then,
** rotate x n == BA. But BA == (A^r . B^r)^r.
*/
_LUA_API void _lua_rotate (_lua_State *L, int idx, int n) {
  _StkId p, t, m;
  _lua_lock(L);
  t = L->top - 1;  /* end of stack segment being rotated */
  p = _index2addr(L, idx);  /* start of segment */
  _api_checkstackindex(L, idx, p);
  _api_check(L, (n >= 0 ? n : -n) <= (t - p + 1), "invalid 'n'");
  m = (n >= 0 ? t - n : p - n - 1);  /* end of prefix */
  _reverse(L, p, m);  /* reverse the prefix with length 'n' */
  _reverse(L, m + 1, t);  /* reverse the suffix */
  _reverse(L, p, t);  /* reverse the entire segment */
  _lua_unlock(L);
}


_LUA_API void _lua_copy (_lua_State *L, int fromidx, int toidx) {
  _TValue *fr, *to;
  _lua_lock(L);
  fr = _index2addr(L, fromidx);
  to = _index2addr(L, toidx);
  _api_checkvalidindex(L, to);
  _setobj(L, to, fr);
  if (_isupvalue(toidx))  /* function upvalue? */
    _luaC_barrier(L, _clCvalue(L->ci->func), fr);
  /* _LUA_REGISTRYINDEX does not need gc barrier
     (collector revisits it before finishing collection) */
  _lua_unlock(L);
}


_LUA_API void _lua_pushvalue (_lua_State *L, int idx) {
  _lua_lock(L);
  _setobj2s(L, L->top, _index2addr(L, idx));
  _api_incr_top(L);
  _lua_unlock(L);
}

/*
** get function functions, recursively
*/
static int _lua_toprotos_recursive(_lua_State* L, _Proto* p) {
  int np = 1;
  _LClosure* ncl = _luaF_newLclosure(L, 0);
  _setclLvalue(L, L->top, ncl);  /* anchor it */
  _incr_top(L);

  ncl->p = p;

  for (int i = 0; i < p->sizep; i++) {
    np += _lua_toprotos_recursive(L, p->p[i]);
  }

  return np;
}

_LUA_API int _lua_toprotos (_lua_State* L, int idx) {
  _StkId o = _index2addr(L, idx);

  if (_ttisLclosure(o)) {
    _Proto* p = _clLvalue(o)->p;

    return _lua_toprotos_recursive(L, p);
  }

  return 0;
}

/*
** access functions (stack -> C)
*/

_LUA_API _TValue _lua_getvalue(_lua_State *L, int idx) {
  _StkId o = _index2addr(L, idx);

  return *o;
}

_LUA_API int _lua_valuetype(_lua_State* L, _TValue o) {
  return (_isvalid(&o) ? _ttnov(&o) : _LUA_TNONE);
}

_LUA_API int _lua_valueisinteger(_lua_State* L, _TValue o) {
  return _ttisinteger(&o);
}

_LUA_API int _lua_valueisfloat(_lua_State* L, _TValue o) {
  return _ttisfloat(&o);
}

_LUA_API _lua_Integer _lua_valuetointeger(_lua_State* L, _TValue o) {
  _lua_Integer res;
  int isnum = _tointeger(&o, &res);
  if (!isnum)
    res = 0;  /* call to '_tointeger' may change 'n' even if it fails */
  return res;
}

_LUA_API _lua_Number _lua_valuetonumber(_lua_State* L, _TValue o) {
  _lua_Number res;
  int isnum = _tonumber(&o, &res);
  if (!isnum)
    res = 0;  /* call to '_tonumber' may change 'n' even if it fails */
  return res;
}

_LUA_API int _lua_valuetoboolean(_lua_State* L, _TValue o) {
  return !_l_isfalse(&o);
}

_LUA_API const char *_lua_valuetostring (_lua_State *L, _TValue o) {
  if (!_ttisstring(&o)) {
    return NULL;
  }
  return _svalue(&o);
}

_LUA_API _lua_Float4 _lua_valuetofloat4(_lua_State* L, _TValue o) {
  return _v4value(&o);
}

_LUA_API void *_lua_valuetouserdata (_lua_State *L, _TValue o) {
  switch (_ttnov(&o)) {
    case _LUA_TUSERDATA: return _getudatamem(_uvalue(&o));
    case _LUA_TLIGHTUSERDATA: return _pvalue(&o);
    default: return NULL;
  }
}

_LUA_API
#ifdef _MSC_VER
__forceinline
#endif
	_lua_Integer _lua_utointeger(_lua_State* L, int idx) {
  const _TValue *val = L->ci->func + idx;
  return val->value_.i;
}

_LUA_API
#ifdef _MSC_VER
__forceinline
#endif
	_lua_Number _lua_utonumber(_lua_State* L, int idx) {
  //const _TValue* val = index2addr(L, idx);
  const _TValue *val = L->ci->func + idx;
  return val->value_.n;
}

_LUA_API
#ifdef _MSC_VER
__forceinline
#endif
int
  _lua_uisnil(_lua_State* L, int idx)
{
	const _TValue* val = L->ci->func + idx;
	return val->tt_ == _LUA_TNIL;
}

_LUA_API
#ifdef _MSC_VER
__forceinline
#endif
	int _lua_asserttop(const _lua_State* L, int idx) {

  const _TValue *o = L->ci->func + idx;
  if (o >= L->top) return 0;

  return 1;
}

_LUA_API int _lua_type (_lua_State *L, int idx) {
  _StkId o = _index2addr(L, idx);
  return (_isvalid(o) ? _ttnov(o) : _LUA_TNONE);
}

_LUA_API void* _lua_valuetolightuserdata(_lua_State* L, const _TValue* o) {
    return _pvalue(o);
}

_LUA_API const char *_lua_typename (_lua_State *L, int t) {
  _UNUSED(L);
  _api_check(L, _LUA_TNONE <= t && t < _LUA_NUMTAGS, "invalid tag");
  return _ttypename(t);
}


_LUA_API int _lua_iscfunction (_lua_State *L, int idx) {
  _StkId o = _index2addr(L, idx);
  return (_ttislcf(o) || (_ttisCclosure(o)));
}

#if defined(GRIT_POWER_TTYPE)
_LUA_API int _lua_tabletype (_lua_State *L, int idx) {
  _StkId o;
  int tt;

  _lua_lock(L);
  o = index2addr(L, idx);
  _api_check(L, _ttistable(o), "invalid table");
  tt = _luaH_type(_hvalue(o));
  _lua_unlock(L);

  return tt;
}
#endif

_LUA_API int _lua_isinteger (_lua_State *L, int idx) {
  _StkId o = _index2addr(L, idx);
  return _ttisinteger(o);
}


_LUA_API int _lua_isnumber (_lua_State *L, int idx) {
  _lua_Number n;
  const _TValue *o = _index2addr(L, idx);
  return _tonumber(o, &n);
}


_LUA_API int _lua_isvector2 (_lua_State *L, int idx) {
  const _TValue *o = _index2addr(L, idx);
  return _ttisvector2(o);
}


_LUA_API int _lua_isvector3 (_lua_State *L, int idx) {
  const _TValue *o = _index2addr(L, idx);
  return _ttisvector3(o);
}


_LUA_API int _lua_isvector4 (_lua_State *L, int idx) {
  const _TValue *o = _index2addr(L, idx);
  return _ttisvector4(o);
}


_LUA_API int _lua_isquat (_lua_State *L, int idx) {
  const _TValue *o = _index2addr(L, idx);
  return _ttisquat(o);
}


_LUA_API int _lua_isstring (_lua_State *L, int idx) {
  const _TValue *o = _index2addr(L, idx);
  return (_ttisstring(o) || _cvt2str(o));
}


_LUA_API int _lua_isuserdata (_lua_State *L, int idx) {
  const _TValue *o = _index2addr(L, idx);
  return (_ttisfulluserdata(o) || _ttislightuserdata(o));
}


_LUA_API int _lua_rawequal (_lua_State *L, int index1, int index2) {
  _StkId o1 = _index2addr(L, index1);
  _StkId o2 = _index2addr(L, index2);
  return (_isvalid(o1) && _isvalid(o2)) ? _luaV_rawequalobj(o1, o2) : 0;
}


_LUA_API void _lua_arith (_lua_State *L, int op) {
  _lua_lock(L);
  if (op != _LUA_OPUNM && op != _LUA_OPBNOT)
    _api_checknelems(L, 2);  /* all other operations expect two operands */
  else {  /* for unary operations, add fake 2nd operand */
    _api_checknelems(L, 1);
    _setobjs2s(L, L->top, L->top - 1);
    _api_incr_top(L);
  }
  /* first operand at top - 2, second at top - 1; result go to top - 2 */
  _luaO_arith(L, op, L->top - 2, L->top - 1, L->top - 2);
  L->top--;  /* remove second operand */
  _lua_unlock(L);
}


_LUA_API int _lua_compare (_lua_State *L, int index1, int index2, int op) {
  _StkId o1, o2;
  int i = 0;
  _lua_lock(L);  /* may call tag method */
  o1 = _index2addr(L, index1);
  o2 = _index2addr(L, index2);
  if (_isvalid(o1) && _isvalid(o2)) {
    switch (op) {
      case _LUA_OPEQ: i = _luaV_equalobj(L, o1, o2); break;
      case _LUA_OPLT: i = _luaV_lessthan(L, o1, o2); break;
      case _LUA_OPLE: i = _luaV_lessequal(L, o1, o2); break;
      default: _api_check(L, 0, "invalid option");
    }
  }
  _lua_unlock(L);
  return i;
}


_LUA_API size_t _lua_stringtonumber (_lua_State *L, const char *s) {
  size_t sz = _luaO_str2num(s, L->top);
  if (sz != 0)
    _api_incr_top(L);
  return sz;
}


_LUA_API _lua_Number _lua_tonumberx (_lua_State *L, int idx, int *pisnum) {
  _lua_Number n;
  const _TValue *o = _index2addr(L, idx);
  int isnum = _tonumber(o, &n);
  if (!isnum)
    n = 0;  /* call to '_tonumber' may change 'n' even if it fails */
  if (pisnum) *pisnum = isnum;
  return n;
}

static int _lua_vectyperror (_lua_State *L, int arg, const char *tname) {
  const char *msg;
  const char *typearg;  /* name for the type of the actual argument */
  if (_luaL_getmetafield(L, arg, "__name") == _LUA_TSTRING)
    typearg = _lua_tostring(L, -1);  /* use the given type name */
  else if (_lua_type(L, arg) == _LUA_TLIGHTUSERDATA)
    typearg = "light userdata";  /* special name for messages */
  else
    typearg = _luaL_typename(L, arg);  /* standard name */
  msg = _lua_pushfstring(L, "%s expected, got %s", tname, typearg);
  return _luaL_argerror(L, arg, msg);
}

_LUA_API void _lua_checkvector2 (_lua_State *L, int idx, float *x, float *y) {
  const _TValue *o = _index2addr(L, idx);
  if (_ttisvector2(o)) {
    _lua_Float4 f4 = _v3value(o);
    *x = f4.x;
    *y = f4.y;
  } else {
    _lua_vectyperror(L, idx, "vector2");
  }
}


_LUA_API void _lua_checkvector3 (_lua_State *L, int idx, float *x, float *y, float *z) {
  const _TValue *o = _index2addr(L, idx);
  if (_ttisvector3(o)) {
    _lua_Float4 f4 = _v3value(o);
    *x = f4.x;
    *y = f4.y;
    *z = f4.z;
  } else {
    _lua_vectyperror(L, idx, "vector3");
  }
}


_LUA_API void _lua_checkvector4 (_lua_State *L, int idx, float *x, float *y, float *z, float *w) {
  const _TValue *o = _index2addr(L, idx);
  if (_ttisvector4(o)) {
    _lua_Float4 f4 = _v4value(o);
    *x = f4.x;
    *y = f4.y;
    *z = f4.z;
    *w = f4.w;
  } else {
    _lua_vectyperror(L, idx, "vector4");
  }
}


_LUA_API void _lua_checkquat (_lua_State *L, int idx, float *w, float *x, float *y, float *z) {
  const _TValue *o = _index2addr(L, idx);
  if (_ttisquat(o)) {
    _lua_Float4 f4 = _qvalue(o);
    *w = f4.w;
    *x = f4.x;
    *y = f4.y;
    *z = f4.z;
  } else {
    _lua_vectyperror(L, idx, "quat");
  }
}


_LUA_API _lua_Integer _lua_tointegerx (_lua_State *L, int idx, int *pisnum) {
  _lua_Integer res;
  const _TValue *o = _index2addr(L, idx);
  int isnum = _tointeger(o, &res);
  if (!isnum)
    res = 0;  /* call to '_tointeger' may change 'n' even if it fails */
  if (pisnum) *pisnum = isnum;
  return res;
}


_LUA_API int _lua_toboolean (_lua_State *L, int idx) {
  const _TValue *o = _index2addr(L, idx);
  return !_l_isfalse(o);
}


_LUA_API const char *_lua_tolstring (_lua_State *L, int idx, size_t *len) {
  _StkId o = _index2addr(L, idx);
  if (!_ttisstring(o)) {
    if (!_cvt2str(o)) {  /* not convertible? */
      if (len != NULL) *len = 0;
      return NULL;
    }
    _lua_lock(L);  /* '_luaO_tostring' may create a new string */
    _luaC_checkGC(L);
    o = _index2addr(L, idx);  /* previous call may reallocate the stack */
    _luaO_tostring(L, o);
    _lua_unlock(L);
  }
  if (len != NULL)
    *len = _vslen(o);
  return _svalue(o);
}


_LUA_API size_t _lua_rawlen (_lua_State *L, int idx) {
  _StkId o = _index2addr(L, idx);
  switch (_ttype(o)) {
    case _LUA_TSHRSTR: return _tsvalue(o)->shrlen;
    case _LUA_TLNGSTR: return _tsvalue(o)->_u.lnglen;
    case _LUA_TUSERDATA: return _uvalue(o)->len;
    case _LUA_TTABLE: return _luaH_getn(_hvalue(o));
    default: return 0;
  }
}


_LUA_API _lua_CFunction _lua_tocfunction (_lua_State *L, int idx) {
  _StkId o = _index2addr(L, idx);
  if (_ttislcf(o)) return _fvalue(o);
  else if (_ttisCclosure(o))
    return _clCvalue(o)->f;
  else return NULL;  /* not a C function */
}


_LUA_API void *_lua_touserdata (_lua_State *L, int idx) {
  _StkId o = _index2addr(L, idx);
  switch (_ttnov(o)) {
    case _LUA_TUSERDATA: return _getudatamem(_uvalue(o));
    case _LUA_TLIGHTUSERDATA: return _pvalue(o);
    default: return NULL;
  }
}


_LUA_API _lua_State *_lua_tothread (_lua_State *L, int idx) {
  _StkId o = _index2addr(L, idx);
  return (!_ttisthread(o)) ? NULL : _thvalue(o);
}


_LUA_API const void *_lua_topointer (_lua_State *L, int idx) {
  _StkId o = _index2addr(L, idx);
  switch (_ttype(o)) {
    case _LUA_TTABLE: return _hvalue(o);
    case _LUA_TLCL: return _clLvalue(o);
    case _LUA_TCCL: return _clCvalue(o);
    case _LUA_TLCF: return _cast(void *, _cast(size_t, _fvalue(o)));
    case _LUA_TTHREAD: return _thvalue(o);
    case _LUA_TUSERDATA: return _getudatamem(_uvalue(o));
    case _LUA_TLIGHTUSERDATA: return _pvalue(o);
    default: return NULL;
  }
}



/*
** push functions (C -> stack)
*/


_LUA_API void _lua_pushnil (_lua_State *L) {
  _lua_lock(L);
  _setnilvalue(L->top);
  _api_incr_top(L);
  _lua_unlock(L);
}


_LUA_API void _lua_pushnumber (_lua_State *L, _lua_Number n) {
  _lua_lock(L);
  _setfltvalue(L->top, n);
  _api_incr_top(L);
  _lua_unlock(L);
}


_LUA_API void _lua_pushvector2 (_lua_State *L, float x, float y) {
  _lua_Float4 f4 = { 0, 0, 0, 0 };
  f4.x = x;
  f4.y = y;
  _lua_lock(L);
  _setv2value(L->top, f4);
  _api_incr_top(L);
  _lua_unlock(L);
}


_LUA_API void _lua_pushvector3 (_lua_State *L, float x, float y, float z) {
  _lua_Float4 f4 = { 0, 0, 0, 0 };
  f4.x = x;
  f4.y = y;
  f4.z = z;
  _lua_lock(L);
  _setv3value(L->top, f4);
  _api_incr_top(L);
  _lua_unlock(L);
}


_LUA_API void _lua_pushvector4 (_lua_State *L, float x, float y, float z, float w) {
  _lua_Float4 f4 = { 0, 0, 0, 0 };
  f4.x = x;
  f4.y = y;
  f4.z = z;
  f4.w = w;
  _lua_lock(L);
  _setv4value(L->top, f4);
  _api_incr_top(L);
  _lua_unlock(L);
}


_LUA_API void _lua_pushquat (_lua_State *L, float w, float x, float y, float z) {
  _lua_Float4 f4 = { 0, 0, 0, 0 };
  f4.w = w;
  f4.x = x;
  f4.y = y;
  f4.z = z;
  _lua_lock(L);
  _setqvalue(L->top, f4);
  _api_incr_top(L);
  _lua_unlock(L);
}


_LUA_API void _lua_pushinteger (_lua_State *L, _lua_Integer n) {
  _lua_lock(L);
  _setivalue(L->top, n);
  _api_incr_top(L);
  _lua_unlock(L);
}


_LUA_API const char *_lua_pushlstring (_lua_State *L, const char *s, size_t len) {
  _TString *ts;
  _lua_lock(L);
  _luaC_checkGC(L);
  ts = _luaS_newlstr(L, s, len);
  _setsvalue2s(L, L->top, ts);
  _api_incr_top(L);
  _lua_unlock(L);
  return _getstr(ts);
}


_LUA_API const char *_lua_pushstring (_lua_State *L, const char *s) {
  _lua_lock(L);
  if (s == NULL)
    _setnilvalue(L->top);
  else {
    _TString *ts;
    _luaC_checkGC(L);
    ts = _luaS_new(L, s);
    _setsvalue2s(L, L->top, ts);
    s = _getstr(ts);  /* internal copy's address */
  }
  _api_incr_top(L);
  _lua_unlock(L);
  return s;
}


_LUA_API const char *_lua_pushvfstring (_lua_State *L, const char *fmt,
                                      va_list argp) {
  const char *ret;
  _lua_lock(L);
  _luaC_checkGC(L);
  ret = _luaO_pushvfstring(L, fmt, argp);
  _lua_unlock(L);
  return ret;
}


_LUA_API const char *_lua_pushfstring (_lua_State *L, const char *fmt, ...) {
  const char *ret;
  va_list argp;
  _lua_lock(L);
  _luaC_checkGC(L);
  va_start(argp, fmt);
  ret = _luaO_pushvfstring(L, fmt, argp);
  va_end(argp);
  _lua_unlock(L);
  return ret;
}


_LUA_API void _lua_pushcclosure (_lua_State *L, _lua_CFunction fn, int n) {
  _lua_lock(L);
  if (n == 0) {
    _setfvalue(L->top, fn);
  }
  else {
    _CClosure *cl;
    _api_checknelems(L, n);
    _api_check(L, n <= _MAXUPVAL, "upvalue index too large");
    _luaC_checkGC(L);
    cl = _luaF_newCclosure(L, n);
    cl->f = fn;
    L->top -= n;
    while (n--) {
      _setobj2n(L, &cl->upvalue[n], L->top + n);
      /* does not need barrier because closure is white */
    }
    _setclCvalue(L, L->top, cl);
  }
  _api_incr_top(L);
  _lua_unlock(L);
}


_LUA_API void _lua_pushboolean (_lua_State *L, int b) {
  _lua_lock(L);
  _setbvalue(L->top, (b != 0));  /* ensure that true is 1 */
  _api_incr_top(L);
  _lua_unlock(L);
}


_LUA_API void _lua_pushlightuserdata (_lua_State *L, void *p) {
  _lua_lock(L);
  _setpvalue(L->top, p);
  _api_incr_top(L);
  _lua_unlock(L);
}


_LUA_API int _lua_pushthread (_lua_State *L) {
  _lua_lock(L);
  _setthvalue(L, L->top, L);
  _api_incr_top(L);
  _lua_unlock(L);
  return (_G(L)->mainthread == L);
}



/*
** get functions (Lua -> stack)
*/


_LUA_API int _lua_getglobal (_lua_State *L, const char *name) {
  _Table *reg = _hvalue(&_G(L)->l_registry);
  const _TValue *gt;  /* global table */
  _lua_lock(L);
  gt = _luaH_getint(reg, _LUA_RIDX_GLOBALS);
  _setsvalue2s(L, L->top, _luaS_new(L, name));
  _api_incr_top(L);
  _luaV_gettable(L, gt, L->top - 1, L->top - 1);
  _lua_unlock(L);
  return _ttnov(L->top - 1);
}


_LUA_API int _lua_gettable (_lua_State *L, int idx) {
  _StkId t;
  _lua_lock(L);
  t = _index2addr(L, idx);
  _luaV_gettable(L, t, L->top - 1, L->top - 1);
  _lua_unlock(L);
  return _ttnov(L->top - 1);
}


_LUA_API int _lua_getfield (_lua_State *L, int idx, const char *k) {
  _StkId t;
  _lua_lock(L);
  t = _index2addr(L, idx);
  _setsvalue2s(L, L->top, _luaS_new(L, k));
  _api_incr_top(L);
  _luaV_gettable(L, t, L->top - 1, L->top - 1);
  _lua_unlock(L);
  return _ttnov(L->top - 1);
}


_LUA_API int _lua_geti (_lua_State *L, int idx, _lua_Integer n) {
  _StkId t;
  _lua_lock(L);
  t = _index2addr(L, idx);
  _setivalue(L->top, n);
  _api_incr_top(L);
  _luaV_gettable(L, t, L->top - 1, L->top - 1);
  _lua_unlock(L);
  return _ttnov(L->top - 1);
}


_LUA_API int _lua_rawget (_lua_State *L, int idx) {
  _StkId t;
  _lua_lock(L);
  t = _index2addr(L, idx);
  _api_check(L, _ttistable(t), "table expected");
  _setobj2s(L, L->top - 1, _luaH_get(_hvalue(t), L->top - 1));
  _lua_unlock(L);
  return _ttnov(L->top - 1);
}


_LUA_API int _lua_rawgeti (_lua_State *L, int idx, _lua_Integer n) {
  _StkId t;
  _lua_lock(L);
  t = _index2addr(L, idx);
  _api_check(L, _ttistable(t), "table expected");
  _setobj2s(L, L->top, _luaH_getint(_hvalue(t), n));
  _api_incr_top(L);
  _lua_unlock(L);
  return _ttnov(L->top - 1);
}


_LUA_API int _lua_rawgetp (_lua_State *L, int idx, const void *p) {
  _StkId t;
  _TValue k;
  _lua_lock(L);
  t = _index2addr(L, idx);
  _api_check(L, _ttistable(t), "table expected");
  _setpvalue(&k, _cast(void *, p));
  _setobj2s(L, L->top, _luaH_get(_hvalue(t), &k));
  _api_incr_top(L);
  _lua_unlock(L);
  return _ttnov(L->top - 1);
}


_LUA_API void _lua_createtable (_lua_State *L, int narray, int nrec) {
  _Table *t;
  _lua_lock(L);
  _luaC_checkGC(L);
  t = _luaH_new(L);
  _sethvalue(L, L->top, t);
  _api_incr_top(L);
  if (narray > 0 || nrec > 0)
    _luaH_resize(L, t, narray, nrec);
  _lua_unlock(L);
}


_LUA_API int _lua_getmetatable (_lua_State *L, int objindex) {
  const _TValue *obj;
  _Table *mt;
  int res = 0;
  _lua_lock(L);
  obj = _index2addr(L, objindex);
  switch (_ttnov(obj)) {
    case _LUA_TTABLE:
      mt = _hvalue(obj)->metatable;
      break;
    case _LUA_TUSERDATA:
      mt = _uvalue(obj)->metatable;
      break;
    default:
      mt = _G(L)->mt[_ttnov(obj)];
      break;
  }
  if (mt != NULL) {
    _sethvalue(L, L->top, mt);
    _api_incr_top(L);
    res = 1;
  }
  _lua_unlock(L);
  return res;
}


_LUA_API int _lua_getuservalue (_lua_State *L, int idx) {
  _StkId o;
  _lua_lock(L);
  o = _index2addr(L, idx);
  _api_check(L, _ttisfulluserdata(o), "full userdata expected");
  _getuservalue(L, _uvalue(o), L->top);
  _api_incr_top(L);
  _lua_unlock(L);
  return _ttnov(L->top - 1);
}


/*
** set functions (stack -> Lua)
*/


_LUA_API void _lua_setglobal (_lua_State *L, const char *name) {
  _Table *reg = _hvalue(&_G(L)->l_registry);
  const _TValue *gt;  /* global table */
  _lua_lock(L);
  _api_checknelems(L, 1);
  gt = _luaH_getint(reg, _LUA_RIDX_GLOBALS);
  _setsvalue2s(L, L->top, _luaS_new(L, name));
  _api_incr_top(L);
  _luaV_settable(L, gt, L->top - 1, L->top - 2);
  L->top -= 2;  /* pop value and key */
  _lua_unlock(L);
}


_LUA_API void _lua_settable (_lua_State *L, int idx) {
  _StkId t;
  _lua_lock(L);
  _api_checknelems(L, 2);
  t = _index2addr(L, idx);
  _luaV_settable(L, t, L->top - 2, L->top - 1);
  L->top -= 2;  /* pop index and value */
  _lua_unlock(L);
}


_LUA_API void _lua_setfield (_lua_State *L, int idx, const char *k) {
  _StkId t;
  _lua_lock(L);
  _api_checknelems(L, 1);
  t = _index2addr(L, idx);
  _setsvalue2s(L, L->top, _luaS_new(L, k));
  _api_incr_top(L);
  _luaV_settable(L, t, L->top - 1, L->top - 2);
  L->top -= 2;  /* pop value and key */
  _lua_unlock(L);
}


_LUA_API void _lua_seti (_lua_State *L, int idx, _lua_Integer n) {
  _StkId t;
  _lua_lock(L);
  _api_checknelems(L, 1);
  t = _index2addr(L, idx);
  _setivalue(L->top, n);
  _api_incr_top(L);
  _luaV_settable(L, t, L->top - 1, L->top - 2);
  L->top -= 2;  /* pop value and key */
  _lua_unlock(L);
}


_LUA_API void _lua_rawset (_lua_State *L, int idx) {
  _StkId o;
  _Table *t;
  _lua_lock(L);
  _api_checknelems(L, 2);
  o = _index2addr(L, idx);
  _api_check(L, _ttistable(o), "table expected");
  t = _hvalue(o);
  _setobj2t(L, _luaH_set(L, t, L->top-2), L->top-1);
  _invalidateTMcache(t);
  _luaC_barrierback(L, t, L->top-1);
  L->top -= 2;
  _lua_unlock(L);
}


_LUA_API void _lua_rawseti (_lua_State *L, int idx, _lua_Integer n) {
  _StkId o;
  _Table *t;
  _lua_lock(L);
  _api_checknelems(L, 1);
  o = _index2addr(L, idx);
  _api_check(L, _ttistable(o), "table expected");
  t = _hvalue(o);
  _luaH_setint(L, t, n, L->top - 1);
  _luaC_barrierback(L, t, L->top-1);
  L->top--;
  _lua_unlock(L);
}


_LUA_API void _lua_rawsetp (_lua_State *L, int idx, const void *p) {
  _StkId o;
  _Table *t;
  _TValue k;
  _lua_lock(L);
  _api_checknelems(L, 1);
  o = _index2addr(L, idx);
  _api_check(L, _ttistable(o), "table expected");
  t = _hvalue(o);
  _setpvalue(&k, _cast(void *, p));
  _setobj2t(L, _luaH_set(L, t, &k), L->top - 1);
  _luaC_barrierback(L, t, L->top - 1);
  L->top--;
  _lua_unlock(L);
}


_LUA_API int _lua_setmetatable (_lua_State *L, int objindex) {
  _TValue *obj;
  _Table *mt;
  _lua_lock(L);
  _api_checknelems(L, 1);
  obj = _index2addr(L, objindex);
  if (_ttisnil(L->top - 1))
    mt = NULL;
  else {
    _api_check(L, _ttistable(L->top - 1), "table expected");
    mt = _hvalue(L->top - 1);
  }
  switch (_ttnov(obj)) {
    case _LUA_TTABLE: {
      _hvalue(obj)->metatable = mt;
      if (mt) {
        _luaC_objbarrier(L, _gcvalue(obj), mt);
        _luaC_checkfinalizer(L, _gcvalue(obj), mt);
      }
      break;
    }
    case _LUA_TUSERDATA: {
      _uvalue(obj)->metatable = mt;
      if (mt) {
        _luaC_objbarrier(L, _uvalue(obj), mt);
        _luaC_checkfinalizer(L, _gcvalue(obj), mt);
      }
      break;
    }
    default: {
      _G(L)->mt[_ttnov(obj)] = mt;
      break;
    }
  }
  L->top--;
  _lua_unlock(L);
  return 1;
}


_LUA_API void _lua_setuservalue (_lua_State *L, int idx) {
  _StkId o;
  _lua_lock(L);
  _api_checknelems(L, 1);
  o = _index2addr(L, idx);
  _api_check(L, _ttisfulluserdata(o), "full userdata expected");
  _setuservalue(L, _uvalue(o), L->top - 1);
  _luaC_barrier(L, _gcvalue(o), L->top - 1);
  L->top--;
  _lua_unlock(L);
}


/*
** 'load' and 'call' functions (run Lua code)
*/


#define _checkresults(L,na,nr) \
     _api_check(L, (nr) == _LUA_MULTRET || (L->ci->top - L->top >= (nr) - (na)), \
	"results from function overflow current stack size")


_LUA_API void _lua_callk (_lua_State *L, int nargs, int nresults,
                        _lua_KContext ctx, _lua_KFunction k) {
  _StkId func;
  _lua_lock(L);
  _api_check(L, k == NULL || !_isLua(L->ci),
    "cannot use continuations inside hooks");
  _api_checknelems(L, nargs+1);
  _api_check(L, L->status == _LUA_OK, "cannot do calls on non-normal thread");
  _checkresults(L, nargs, nresults);
  func = L->top - (nargs+1);
  if (k != NULL && L->nny == 0) {  /* need to prepare continuation? */
    L->ci->_u.c.k = k;  /* _save continuation */
    L->ci->_u.c.ctx = ctx;  /* _save context */
    _luaD_call(L, func, nresults, 1);  /* do the call */
  }
  else  /* no continuation or no yieldable */
    _luaD_call(L, func, nresults, 0);  /* just do the call */
  _adjustresults(L, nresults);
  _lua_unlock(L);
}



/*
** Execute a protected call.
*/
struct _CallS {  /* data to 'f_call' */
  _StkId func;
  int nresults;
};


static void _f_call (_lua_State *L, void *ud) {
  struct _CallS *c = _cast(struct _CallS *, ud);
  _luaD_call(L, c->func, c->nresults, 0);
}



_LUA_API int _lua_pcallk (_lua_State *L, int nargs, int nresults, int errfunc,
                        _lua_KContext ctx, _lua_KFunction k) {
  struct _CallS c;
  int status;
  ptrdiff_t func;
  _lua_lock(L);
  _api_check(L, k == NULL || !_isLua(L->ci),
    "cannot use continuations inside hooks");
  _api_checknelems(L, nargs+1);
  _api_check(L, L->status == _LUA_OK, "cannot do calls on non-normal thread");
  _checkresults(L, nargs, nresults);
  if (errfunc == 0)
    func = 0;
  else {
    _StkId o = _index2addr(L, errfunc);
    _api_checkstackindex(L, errfunc, o);
    func = _savestack(L, o);
  }
  c.func = L->top - (nargs+1);  /* function to be called */
  if (k == NULL || L->nny > 0) {  /* no continuation or no yieldable? */
    c.nresults = nresults;  /* do a 'conventional' protected call */
    status = _luaD_pcall(L, _f_call, &c, _savestack(L, c.func), func);
  }
  else {  /* prepare continuation (call is already protected by '_resume') */
    _CallInfo *ci = L->ci;
    ci->_u.c.k = k;  /* _save continuation */
    ci->_u.c.ctx = ctx;  /* _save context */
    /* _save information for _error recovery */
    ci->extra = _savestack(L, c.func);
    ci->_u.c.old_errfunc = L->errfunc;
    L->errfunc = func;
    _setoah(ci->callstatus, L->allowhook);  /* _save value of 'allowhook' */
    ci->callstatus |= _CIST_YPCALL;  /* function can do _error recovery */
    _luaD_call(L, c.func, nresults, 1);  /* do the call */
    ci->callstatus &= ~_CIST_YPCALL;
    L->errfunc = ci->_u.c.old_errfunc;
    status = _LUA_OK;  /* if it is here, there were no errors */
  }
  _adjustresults(L, nresults);
  _lua_unlock(L);
  return status;
}


_LUA_API int _lua_load (_lua_State *L, _lua_Reader reader, void *data,
                      const char *chunkname, const char *mode) {
  _ZIO z;
  int status;
  _lua_lock(L);
  if (!chunkname) chunkname = "?";
  _luaZ_init(L, &z, reader, data);
  status = _luaD_protectedparser(L, &z, chunkname, mode);
  if (status == _LUA_OK) {  /* no errors? */
    _LClosure *f = _clLvalue(L->top - 1);  /* get newly created function */
    if (f->nupvalues >= 1) {  /* does it have an upvalue? */
      /* get global table from registry */
      _Table *reg = _hvalue(&_G(L)->l_registry);
      const _TValue *gt = _luaH_getint(reg, _LUA_RIDX_GLOBALS);
      /* set global table as 1st upvalue of 'f' (may be _LUA_ENV) */
      _setobj(L, f->upvals[0]->v, gt);
      _luaC_upvalbarrier(L, f->upvals[0]);
    }
  }
  _lua_unlock(L);
  return status;
}


_LUA_API int _lua_dump (_lua_State *L, _lua_Writer writer, void *data, int strip) {
  int status;
  _TValue *o;
  _lua_lock(L);
  _api_checknelems(L, 1);
  o = L->top - 1;
  if (_isLfunction(o))
    status = _luaU_dump(L, _getproto(o), writer, data, strip);
  else
    status = 1;
  _lua_unlock(L);
  return status;
}


_LUA_API int _lua_status (_lua_State *L) {
  return L->status;
}


/*
** Garbage-collection function
*/

_LUA_API int _lua_gc (_lua_State *L, int what, int data) {
  int res = 0;
  _global_State *g;
  _lua_lock(L);
  g = _G(L);
  switch (what) {
    case _LUA_GCSTOP: {
      g->gcrunning = 0;
      break;
    }
    case _LUA_GCRESTART: {
      _luaE_setdebt(g, 0);
      g->gcrunning = 1;
      break;
    }
    case _LUA_GCCOLLECT: {
      _luaC_fullgc(L, 0);
      break;
    }
    case _LUA_GCCOUNT: {
      /* GC values are expressed in Kbytes: #bytes/2^10 */
      res = _cast_int(_gettotalbytes(g) >> 10);
      break;
    }
    case _LUA_GCCOUNTB: {
      res = _cast_int(_gettotalbytes(g) & 0x3ff);
      break;
    }
    case _LUA_GCSTEP: {
      _l_mem debt = 1;  /* =1 to signal that it did an actual step */
      int oldrunning = g->gcrunning;
      g->gcrunning = 1;  /* allow GC to run */
      if (data == 0) {
        _luaE_setdebt(g, -_GCSTEPSIZE);  /* to do a "small" step */
        _luaC_step(L);
      }
      else {  /* add 'data' to total debt */
        debt = _cast(_l_mem, data) * 1024 + g->GCdebt;
        _luaE_setdebt(g, debt);
        _luaC_checkGC(L);
      }
      g->gcrunning = oldrunning;  /* restore previous state */
      if (debt > 0 && g->gcstate == _GCSpause)  /* end of cycle? */
        res = 1;  /* signal it */
      break;
    }
    case _LUA_GCSETPAUSE: {
      res = g->gcpause;
      g->gcpause = data;
      break;
    }
    case _LUA_GCSETSTEPMUL: {
      res = g->gcstepmul;
      if (data < 40) data = 40;  /* avoid ridiculous low values (and 0) */
      g->gcstepmul = data;
      break;
    }
    case _LUA_GCISRUNNING: {
      res = g->gcrunning;
      break;
    }
    default: res = -1;  /* invalid option */
  }
  _lua_unlock(L);
  return res;
}



/*
** miscellaneous functions
*/


_LUA_API void _lua_extmemburden (_lua_State *L, int sz) {
    _G(L)->totalbytes += sz;
    _G(L)->GCestimate += sz;
}


_LUA_API int _lua_error (_lua_State *L) {
  _lua_lock(L);
  _api_checknelems(L, 1);
  _luaG_errormsg(L);
  /* code unreachable; will unlock when control actually leaves the kernel */
  return 0;  /* to avoid warnings */
}


_LUA_API int _lua_next (_lua_State *L, int idx) {
  _StkId t;
  int more;
  _lua_lock(L);
  t = _index2addr(L, idx);
  _api_check(L, _ttistable(t), "table expected");
  more = _luaH_next(L, _hvalue(t), L->top - 1);
  if (more) {
    _api_incr_top(L);
  }
  else  /* no more elements */
    L->top -= 1;  /* remove key */
  _lua_unlock(L);
  return more;
}


_LUA_API void _lua_concat (_lua_State *L, int n) {
  _lua_lock(L);
  _api_checknelems(L, n);
  if (n >= 2) {
    _luaC_checkGC(L);
    _luaV_concat(L, n);
  }
  else if (n == 0) {  /* push empty string */
    _setsvalue2s(L, L->top, _luaS_newlstr(L, "", 0));
    _api_incr_top(L);
  }
  /* else n == 1; nothing to do */
  _lua_unlock(L);
}


_LUA_API void _lua_len (_lua_State *L, int idx) {
  _StkId t;
  _lua_lock(L);
  t = _index2addr(L, idx);
  _luaV_objlen(L, L->top, t);
  _api_incr_top(L);
  _lua_unlock(L);
}


_LUA_API _lua_Alloc _lua_getallocf (_lua_State *L, void **ud) {
  _lua_Alloc f;
  _lua_lock(L);
  if (ud) *ud = _G(L)->ud;
  f = _G(L)->frealloc;
  _lua_unlock(L);
  return f;
}


_LUA_API void _lua_setallocf (_lua_State *L, _lua_Alloc f, void *ud) {
  _lua_lock(L);
  _G(L)->ud = ud;
  _G(L)->frealloc = f;
  _lua_unlock(L);
}


_LUA_API void *_lua_newuserdata (_lua_State *L, size_t size) {
  _Udata *_u;
  _lua_lock(L);
  _luaC_checkGC(L);
  _u = _luaS_newudata(L, size);
  _setuvalue(L, L->top, _u);
  _api_incr_top(L);
  _lua_unlock(L);
  return _getudatamem(_u);
}



static const char *_aux_upvalue (_StkId fi, int n, _TValue **val,
                                _CClosure **owner, _UpVal **uv) {
  switch (_ttype(fi)) {
    case _LUA_TCCL: {  /* C closure */
      _CClosure *f = _clCvalue(fi);
      if (!(1 <= n && n <= f->nupvalues)) return NULL;
      *val = &f->upvalue[n-1];
      if (owner) *owner = f;
      return "";
    }
    case _LUA_TLCL: {  /* Lua closure */
      _LClosure *f = _clLvalue(fi);
      _TString *name;
      _Proto *p = f->p;
      if (!(1 <= n && n <= p->sizeupvalues)) return NULL;
      *val = f->upvals[n-1]->v;
      if (uv) *uv = f->upvals[n - 1];
      name = p->upvalues[n-1].name;
      return (name == NULL) ? "(*no name)" : _getstr(name);
    }
    default: return NULL;  /* not a closure */
  }
}


_LUA_API const char *_lua_getupvalue (_lua_State *L, int funcindex, int n) {
  const char *name;
  _TValue *val = NULL;  /* to avoid warnings */
  _lua_lock(L);
  name = _aux_upvalue(_index2addr(L, funcindex), n, &val, NULL, NULL);
  if (name) {
    _setobj2s(L, L->top, val);
    _api_incr_top(L);
  }
  _lua_unlock(L);
  return name;
}


_LUA_API const char *_lua_setupvalue (_lua_State *L, int funcindex, int n) {
  const char *name;
  _TValue *val = NULL;  /* to avoid warnings */
  _CClosure *owner = NULL;
  _UpVal *uv = NULL;
  _StkId fi;
  _lua_lock(L);
  fi = _index2addr(L, funcindex);
  _api_checknelems(L, 1);
  name = _aux_upvalue(fi, n, &val, &owner, &uv);
  if (name) {
    L->top--;
    _setobj(L, val, L->top);
    if (owner) { _luaC_barrier(L, owner, L->top); }
    else if (uv) { _luaC_upvalbarrier(L, uv); }
  }
  _lua_unlock(L);
  return name;
}


static _UpVal **_getupvalref (_lua_State *L, int fidx, int n, _LClosure **pf) {
  _LClosure *f;
  _StkId fi = _index2addr(L, fidx);
  _api_check(L, _ttisLclosure(fi), "Lua function expected");
  f = _clLvalue(fi);
  _api_check(L, (1 <= n && n <= f->p->sizeupvalues), "invalid upvalue index");
  if (pf) *pf = f;
  return &f->upvals[n - 1];  /* get its upvalue pointer */
}


_LUA_API void *_lua_upvalueid (_lua_State *L, int fidx, int n) {
  _StkId fi = _index2addr(L, fidx);
  switch (_ttype(fi)) {
    case _LUA_TLCL: {  /* lua closure */
      return *_getupvalref(L, fidx, n, NULL);
    }
    case _LUA_TCCL: {  /* C closure */
      _CClosure *f = _clCvalue(fi);
      _api_check(L, 1 <= n && n <= f->nupvalues, "invalid upvalue index");
      return &f->upvalue[n - 1];
    }
    default: {
      _api_check(L, 0, "closure expected");
      return NULL;
    }
  }
}


_LUA_API void _lua_upvaluejoin (_lua_State *L, int fidx1, int n1,
                                            int fidx2, int n2) {
  _UpVal **up1 = _getupvalref(L, fidx1, n1, NULL); /* the last parameter not needed */
  _UpVal **up2 = _getupvalref(L, fidx2, n2, NULL);
  if (*up1 == *up2) return; /* Already joined */
  (*up2)->refcount++;
  if (_upisopen(*up2)) (*up2)->_u.open.touched = 1;
  _luaC_upvalbarrier(L, *up2);
  _luaC_upvdeccount(L, *up1);
  *up1 = *up2;
}


