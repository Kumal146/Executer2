/*
** $Id: lvm.c,v 2.245 2015/06/09 15:53:35 roberto Exp $
** Lua virtual machine
** See Copyright Notice in lua.h
*/

#define _lvm_c
#define _LUA_CORE

#include "_lprefix.h"

#include <float.h>
#include <limits.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "_lua.h"

#include "_ldebug.h"
#include "_ldo.h"
#include "_lfunc.h"
#include "_lgc.h"
#include "_lobject.h"
#include "_lopcodes.h"
#include "_lstate.h"
#include "_lstring.h"
#include "_ltable.h"
#include "_ltm.h"
#include "_lvm.h"


/* limit for table tag-method chains (to avoid loops) */
#define _MAXTAGLOOP	2000



/*
** '_l_intfitsf' checks whether a given integer can be converted to a
** float without rounding. Used in comparisons. Left undefined if
** all integers fit in a float precisely.
*/
#if !defined(_l_intfitsf)

/* number of bits in the mantissa of a float */
#define __NBM		(_l_mathlim(MANT_DIG))

/*
** Check whether some integers may not fit in a float, that is, whether
** (maxinteger >> __NBM) > 0 (that implies (1 << __NBM) <= maxinteger).
** (The shifts are done in parts to avoid shifting by more than the size
** of an integer. In a worst case, __NBM == 113 for long double and
** sizeof(integer) == 32.)
*/
#if ((((_LUA_MAXINTEGER >> (__NBM / 4)) >> (__NBM / 4)) >> (__NBM / 4)) \
	>> (__NBM - (3 * (__NBM / 4))))  >  0

#define _l_intfitsf(i)  \
  (-((_lua_Integer)1 << __NBM) <= (i) && (i) <= ((_lua_Integer)1 << __NBM))

#endif

#endif



/*
** Try to convert a value to a float. The float case is already handled
** by the macro '_tonumber'.
*/
int _luaV_tonumber_ (const _TValue *obj, _lua_Number *n) {
  _TValue v;
  if (_ttisinteger(obj)) {
    *n = _cast_num(_ivalue(obj));
    return 1;
  }
  else if (_cvt2num(obj) &&  /* string convertible to number? */
            _luaO_str2num(_svalue(obj), &v) == _vslen(obj) + 1) {
    *n = _nvalue(&v);  /* convert result of '_luaO_str2num' to a float */
    return 1;
  }
  else
    return 0;  /* conversion failed */
}


/*
** try to convert a value to an integer, rounding according to 'mode':
** mode == 0: accepts only integral values
** mode == 1: takes the floor of the number
** mode == 2: takes the ceil of the number
*/
int _luaV_tointeger (const _TValue *obj, _lua_Integer *p, int mode) {
  _TValue v;
 again:
  if (_ttisfloat(obj)) {
    _lua_Number n = _fltvalue(obj);
    _lua_Number f = _l_floor(n);
    if (n != f) {  /* not an integral value? */
      if (mode == 0) return 0;  /* fails if mode demands integral value */
      else if (mode > 1)  /* needs ceil? */
        f += 1;  /* convert floor to ceil (remember: n != f) */
    }
    return _lua_numbertointeger(f, p);
  }
  else if (_ttisinteger(obj)) {
    *p = _ivalue(obj);
    return 1;
  }
  else if (_cvt2num(obj) &&
            _luaO_str2num(_svalue(obj), &v) == _vslen(obj) + 1) {
    obj = &v;
    goto again;  /* convert result from '_luaO_str2num' to an integer */
  }
  return 0;  /* conversion failed */
}

void _luaV_assignf4 (_lua_Float4 *to, int index, _lua_Number n) {
  switch (index) {
    case 0: to->x = n; break;
    case 1: to->y = n; break;
    case 2: to->z = n; break;
    case 3: to->w = n; break;
    default:;
  }
}

int _luaV_swizzle (const char *key, _lua_Float4 *from, int from_sz, _lua_Float4 *to) {
    int counter = 0;
    while (key[counter] != '\0') {
        switch (key[counter]) {
            case 'x':
            if (from_sz < 1) return 0;
            _luaV_assignf4(to, counter, from->x);
            break;

            case 'y':
            if (from_sz < 2) return 0;
            _luaV_assignf4(to, counter, from->y);
            break;

            case 'z':
            if (from_sz < 3) return 0;
            _luaV_assignf4(to, counter, from->z);
            break;

            case 'w':
            if (from_sz < 4) return 0;
            _luaV_assignf4(to, counter, from->w);
            break;

            default: return 0;
        }
        counter++;
        if (counter>4) return 0;
    }
    return counter;
}

/*
** Access the contents of a vector type through int-indexing, x = 1, y = 2,
** z = 3, w = 4. This function does not treat numeric _TValue's as an
** implicit vector1, and will throw an _error.
**
** Returning 1 if the _TValue has been parsed & the _StkId has been set.
*/
static int _luaV_gritparsenumeric(_lua_State *L, const _TValue *t, const _lua_Integer key, _StkId val)
{
  int result = 1;
  if (_ttisvector4(t)) {
    _lua_Float4 f4 = _v4value(t);
    switch(key) {
      case 1: _setfltvalue(val, f4.x); break;
      case 2: _setfltvalue(val, f4.y); break;
      case 3: _setfltvalue(val, f4.z); break;
      case 4: _setfltvalue(val, f4.w); break;
      default: result = 0; break;
    }
  }
  else if (_ttisvector3(t)) {
    _lua_Float4 f4 = _v3value(t);
    switch(key) {
      case 1: _setfltvalue(val, f4.x); break;
      case 2: _setfltvalue(val, f4.y); break;
      case 3: _setfltvalue(val, f4.z); break;
      default: result = 0; break;
    }
  }
  else if (_ttisvector2(t)) {
    _lua_Float4 f4 = _v3value(t);
    switch(key) {
      case 1: _setfltvalue(val, f4.x); break;
      case 2: _setfltvalue(val, f4.y); break;
      default: result = 0; break;
    }
  }
  else if (_ttisquat(t)) {
    _lua_Float4 f4 = _qvalue(t);
    switch(key) {
      case 1: _setfltvalue(val, f4.x); break;
      case 2: _setfltvalue(val, f4.y); break;
      case 3: _setfltvalue(val, f4.z); break;
      case 4: _setfltvalue(val, f4.w); break;
      default: result = 0; break;
    }
  }
  else if (_ttisnumber(t))
    _luaG_typeerror(L, t, "index");
  else
    _luaG_runerror(L, "Attempting to index unknown value");
  return result;
}

/*
** Access the contents of a vector type through string-indexing. Returning 1 if
** the _TValue has been parsed & the _StkId has been set.
*/
static int _luaV_gritparsestring(_lua_State *L, const _TValue* t, const char* key, _StkId val, int parseFields) {
  int result = 1;

  _lua_Float4 out;
  if (_ttisvector4(t)) {
    _lua_Float4 f4 = _v4value(t);
    switch (_luaV_swizzle(key, &f4, 4, &out)) {
      case 1: _setfltvalue(val, out.x); break;
      case 2: _setv2value(val, out); break;
      case 3: _setv3value(val, out); break;
      case 4: _setv4value(val, out); break;
      default:
      result = 0;
      if (parseFields && strcmp(key, "dim") == 0) {
        _setfltvalue(val, 4); result = 1;
      }
    }
  }
  else if (_ttisvector3(t)) {
    _lua_Float4 f4 = _v3value(t);
    switch (_luaV_swizzle(key, &f4, 3, &out)) {
      case 1: _setfltvalue(val, out.x); break;
      case 2: _setv2value(val, out); break;
      case 3: _setv3value(val, out); break;
      case 4: _setv4value(val, out); break;
      default:
      result = 0;
      if (parseFields && strcmp(key, "dim") == 0) {
        _setfltvalue(val, 3); result = 1;
      }
      break;
    }
  }
  else if (_ttisvector2(t)) {
    _lua_Float4 f4 = _v2value(t);
    switch (_luaV_swizzle(key, &f4, 2, &out)) {
      case 1: _setfltvalue(val, out.x); break;
      case 2: _setv2value(val, out); break;
      case 3: _setv3value(val, out); break;
      case 4: _setv4value(val, out); break;
      default:
      result = 0;
      if (parseFields && strcmp(key, "dim") == 0) {
        _setfltvalue(val, 2); result = 1;
      }
      break;
    }
  }
  else if (_ttisnumber(t)) {
    _lua_Float4 f4 = { 0, _nvalue(t), 0, 0 };
    switch (_luaV_swizzle(key, &f4, 1, &out)) {
      case 1: _setfltvalue(val, out.x); break;
      case 2: _setv2value(val, out); break;
      case 3: _setv3value(val, out); break;
      case 4: _setv4value(val, out); break;
      default:
      result = 0;
      if (parseFields && strcmp(key, "dim") == 0) {
        _setfltvalue(val, 1); result = 1;
      }
      break;
    }
  }
  else if (_ttisquat(t)) {
    _lua_Float4 f4 = _qvalue(t);
    switch (_luaV_swizzle(key, &f4, 4, &out)) {
      case 1: _setfltvalue(val, out.x); break;
      case 2: _setv2value(val, out); break;
      case 3: _setv3value(val, out); break;
      case 4: _setv4value(val, out); break;
      default:
      result = 0;
	    if (parseFields && strcmp(key, "angle") == 0) { /* axis & angle can be overridden by a metatable. */
        const float pi = 3.14159265358979323846f;
        const float the_w = f4.w / sqrtf(f4.x * f4.x + f4.y * f4.y + f4.z * f4.z + f4.w * f4.w);
        _setfltvalue(val, acos(the_w) / pi * 180 * 2); result = 1;
      }
      else if (parseFields && strcmp(key, "axis") == 0) {
        float l = sqrtf(f4.x * f4.x + f4.y * f4.y + f4.z * f4.z);
        if (l == 0.0f) {
          _luaG_runerror(L, "Identity quaternion has no axis");
          return 0;
        }

        float il = 1 / l;
        _lua_Float4 v = { 0.0, il * f4.x, il * f4.y, il * f4.z };
        _setv3value(val, v); result = 1;
      }
      break;
    }
  }
  return result;
}

/*
** Try to convert a 'for' limit to an integer, preserving the
** semantics of the loop.
** (The following explanation assumes a non-negative step; it is valid
** for negative steps mutatis mutandis.)
** If the limit can be converted to an integer, rounding down, that is
** it.
** Otherwise, _check whether the limit can be converted to a number.  If
** the number is too large, it is OK to set the limit as _LUA_MAXINTEGER,
** which means no limit.  If the number is too negative, the loop
** should not run, because any initial integer value is larger than the
** limit. So, it sets the limit to _LUA_MININTEGER. 'stopnow' corrects
** the extreme case when the initial value is _LUA_MININTEGER, in which
** case the _LUA_MININTEGER limit would still run the loop once.
*/
static int _forlimit (const _TValue *obj, _lua_Integer *p, _lua_Integer step,
                     int *stopnow) {
  *stopnow = 0;  /* usually, let loops run */
  if (!_luaV_tointeger(obj, p, (step < 0 ? 2 : 1))) {  /* not fit in integer? */
    _lua_Number n;  /* try to convert to float */
    if (!_tonumber(obj, &n)) /* _cannot convert to float? */
      return 0;  /* not a number */
    if (_luai_numlt(0, n)) {  /* if true, float is larger than max integer */
      *p = _LUA_MAXINTEGER;
      if (step < 0) *stopnow = 1;
    }
    else {  /* float is smaller than min integer */
      *p = _LUA_MININTEGER;
      if (step >= 0) *stopnow = 1;
    }
  }
  return 1;
}


/*
** Main function for table access (invoking metamethods if needed).
** Compute 'val = t[key]'
*/
void _luaV_gettable (_lua_State *L, const _TValue *t, _TValue *key, _StkId val) {
  int loop;  /* counter to avoid infinite loops */
  for (loop = 0; loop < _MAXTAGLOOP; loop++) {
    const _TValue *tm;
    if (_ttistable(t)) {  /* 't' is a table? */
      _Table *h = _hvalue(t);
      const _TValue *res = _luaH_get(h, key); /* do a primitive get */
      if (!_ttisnil(res) ||  /* result is not nil? */
          (tm = _fasttm(L, h->metatable, _TM_INDEX)) == NULL) { /* or no TM? */
        _setobj2s(L, val, res);  /* result is the raw get */
        return;
      }
      /* else will try metamethod */
    }
    else if (_ttisgrit(t)) {
      tm = _luaT_gettmbyobj(L, t, _TM_INDEX);
      if (_ttisstring(key)) {
        if (_luaV_gritparsestring(L, t, _svalue(key), val, _ttisnil(tm)))
          return;
        else if (_ttisnil(tm)) {
          _luaG_runerror(L, "invalid vector _field: %s", _svalue(key));
          return;
        }

        /* else will try metamethod */
      }
      else if (_ttisinteger(key)) {
        if (!_luaV_gritparsenumeric(L, t, _ivalue(key), val))
          _luaG_runerror(L, "invalid vector index: %d", _ivalue(key));
        return;
      }
      else {
        _luaG_runerror(L, "Attempting to index unknown value");
        return;
      }
    }
    else if (_ttisnil(tm = _luaT_gettmbyobj(L, t, _TM_INDEX))) {
      _luaG_typeerror(L, t, "index");
      return;
    }
    if (_ttisfunction(tm)) {  /* metamethod is a function */
      _luaT_callTM(L, tm, t, key, val, 1);
      return;
    }
    t = tm;  /* else repeat access over 'tm' */
  }
  _luaG_runerror(L, "gettable chain too long; possible loop");
}


/*
** Main function for table _assignment (invoking metamethods if needed).
** Compute 't[key] = val'
*/
void _luaV_settable (_lua_State *L, const _TValue *t, _TValue *key, _StkId val) {
  int loop;  /* counter to avoid infinite loops */
  for (loop = 0; loop < _MAXTAGLOOP; loop++) {
    const _TValue *tm;
    if (_ttistable(t)) {  /* 't' is a table? */
      _Table *h = _hvalue(t);
      _TValue *oldval = _cast(_TValue *, _luaH_get(h, key));
      /* if previous value is not nil, there must be a previous entry
         in the table; a metamethod has no relevance */
      if (!_ttisnil(oldval) ||
         /* previous value is nil; must _check the metamethod */
         ((tm = _fasttm(L, h->metatable, _TM_NEWINDEX)) == NULL &&
         /* no metamethod; is there a previous entry in the table? */
         (oldval != _luaO_nilobject ||
         /* no previous entry; must create one. (The _next test is
            always true; we only need the _assignment.) */
         (oldval = _luaH_newkey(L, h, key), 1)))) {
        /* no metamethod and (now) there is an entry with given key */
        _setobj2t(L, oldval, val);  /* assign new value to that entry */
        _invalidateTMcache(h);
        _luaC_barrierback(L, h, val);
        return;
      }
      /* else will try the metamethod */
    }
    /* not a table; _check metamethod */
    else if (_ttisnil(tm = _luaT_gettmbyobj(L, t, _TM_NEWINDEX))) {
      /* mutable fields of vectors/quats does not work very well in lua
       * since o.f is not an lvalue, o.f.x = 10 is a no-op
       */
        _luaG_typeerror(L, t, "index");
      return;
    }
    /* try the metamethod */
    if (_ttisfunction(tm)) {
      _luaT_callTM(L, tm, t, key, val, 0);
      return;
    }
    t = tm;  /* else repeat _assignment over 'tm' */
  }
  _luaG_runerror(L, "settable chain too long; possible loop");
}


/*
** Compare two strings 'ls' x 'rs', returning an integer smaller-equal-
** -larger than zero if 'ls' is smaller-equal-larger than 'rs'.
** The code is a little tricky because it allows '\0' in the strings
** and it uses 'strcoll' (to respect locales) for each segments
** of the strings.
*/
static int _l_strcmp (const _TString *ls, const _TString *rs) {
  const char *l = _getstr(ls);
  size_t ll = _tsslen(ls);
  const char *r = _getstr(rs);
  size_t lr = _tsslen(rs);
  for (;;) {  /* for each segment */
    int temp = strcoll(l, r);
    if (temp != 0)  /* not equal? */
      return temp;  /* done */
    else {  /* strings are equal up to a '\0' */
      size_t len = strlen(l);  /* index of first '\0' in both strings */
      if (len == lr)  /* 'rs' is finished? */
        return (len == ll) ? 0 : 1;  /* _check 'ls' */
      else if (len == ll)  /* 'ls' is finished? */
        return -1;  /* 'ls' is smaller than 'rs' ('rs' is not finished) */
      /* both strings longer than 'len'; go on comparing after the '\0' */
      len++;
      l += len; ll -= len; r += len; lr -= len;
    }
  }
}


/*
** Check whether integer 'i' is less than float 'f'. If 'i' has an
** exact representation as a float ('_l_intfitsf'), compare numbers as
** floats. Otherwise, if 'f' is outside the range for integers, result
** is trivial. Otherwise, compare them as integers. (When 'i' has no
** float representation, either 'f' is "far away" from 'i' or 'f' has
** no precision left for a fractional part; either way, how 'f' is
** truncated is irrelevant.) When 'f' is NaN, comparisons must result
** in false.
*/
static int _LTintfloat (_lua_Integer i, _lua_Number f) {
#if defined(_l_intfitsf)
  if (!_l_intfitsf(i)) {
    if (f >= -_cast_num(_LUA_MININTEGER))  /* -minint == maxint + 1 */
      return 1;  /* f >= maxint + 1 > i */
    else if (f > _cast_num(_LUA_MININTEGER))  /* minint < f <= maxint ? */
      return (i < _cast(_lua_Integer, f));  /* compare them as integers */
    else  /* f <= minint <= i (or 'f' is NaN)  -->  not(i < f) */
      return 0;
  }
#endif
  return _luai_numlt(_cast_num(i), f);  /* compare them as floats */
}


/*
** Check whether integer 'i' is less than or equal to float 'f'.
** See comments on previous function.
*/
static int _LEintfloat (_lua_Integer i, _lua_Number f) {
#if defined(_l_intfitsf)
  if (!_l_intfitsf(i)) {
    if (f >= -_cast_num(_LUA_MININTEGER))  /* -minint == maxint + 1 */
      return 1;  /* f >= maxint + 1 > i */
    else if (f >= _cast_num(_LUA_MININTEGER))  /* minint <= f <= maxint ? */
      return (i <= _cast(_lua_Integer, f));  /* compare them as integers */
    else  /* f < minint <= i (or 'f' is NaN)  -->  not(i <= f) */
      return 0;
  }
#endif
  return _luai_numle(_cast_num(i), f);  /* compare them as floats */
}


/*
** Return 'l < r', for numbers.
*/
static int _LTnum (const _TValue *l, const _TValue *r) {
  if (_ttisinteger(l)) {
    _lua_Integer li = _ivalue(l);
    if (_ttisinteger(r))
      return li < _ivalue(r);  /* both are integers */
    else  /* 'l' is int and 'r' is float */
      return _LTintfloat(li, _fltvalue(r));  /* l < r ? */
  }
  else {
    _lua_Number lf = _fltvalue(l);  /* 'l' must be float */
    if (_ttisfloat(r))
      return _luai_numlt(lf, _fltvalue(r));  /* both are float */
    else if (_luai_numisnan(lf))  /* 'r' is int and 'l' is float */
      return 0;  /* NaN < i is always false */
    else  /* without NaN, (l < r)  <-->  not(r <= l) */
      return !_LEintfloat(_ivalue(r), lf);  /* not (r <= l) ? */
  }
}


/*
** Return 'l <= r', for numbers.
*/
static int _LEnum (const _TValue *l, const _TValue *r) {
  if (_ttisinteger(l)) {
    _lua_Integer li = _ivalue(l);
    if (_ttisinteger(r))
      return li <= _ivalue(r);  /* both are integers */
    else  /* 'l' is int and 'r' is float */
      return _LEintfloat(li, _fltvalue(r));  /* l <= r ? */
  }
  else {
    _lua_Number lf = _fltvalue(l);  /* 'l' must be float */
    if (_ttisfloat(r))
      return _luai_numle(lf, _fltvalue(r));  /* both are float */
    else if (_luai_numisnan(lf))  /* 'r' is int and 'l' is float */
      return 0;  /*  NaN <= i is always false */
    else  /* without NaN, (l <= r)  <-->  not(r < l) */
      return !_LTintfloat(_ivalue(r), lf);  /* not (r < l) ? */
  }
}


/*
** Main operation less than; return 'l < r'.
*/
int _luaV_lessthan (_lua_State *L, const _TValue *l, const _TValue *r) {
  int res;
  if (_ttisnumber(l) && _ttisnumber(r))  /* both operands are numbers? */
    return _LTnum(l, r);
  else if (_ttisstring(l) && _ttisstring(r))  /* both are strings? */
    return _l_strcmp(_tsvalue(l), _tsvalue(r)) < 0;
  else if ((res = _luaT_callorderTM(L, l, r, _TM_LT)) < 0)  /* no metamethod? */
    _luaG_ordererror(L, l, r);  /* _error */
  return res;
}


/*
** Main operation less than or equal to; return 'l <= r'. If it needs
** a metamethod and there is no '__le', try '__lt', based on
** l <= r iff !(r < l) (assuming a total order). If the metamethod
** yields during this substitution, the continuation has to know
** about it (to negate the result of r<l); bit _CIST_LEQ in the call
** status keeps that information.
*/
int _luaV_lessequal (_lua_State *L, const _TValue *l, const _TValue *r) {
  int res;
  if (_ttisnumber(l) && _ttisnumber(r))  /* both operands are numbers? */
    return _LEnum(l, r);
  else if (_ttisstring(l) && _ttisstring(r))  /* both are strings? */
    return _l_strcmp(_tsvalue(l), _tsvalue(r)) <= 0;
  else if ((res = _luaT_callorderTM(L, l, r, _TM_LE)) >= 0)  /* try 'le' */
    return res;
  else {  /* try 'lt': */
    L->ci->callstatus |= _CIST_LEQ;  /* mark it is doing 'lt' for 'le' */
    res = _luaT_callorderTM(L, r, l, _TM_LT);
    L->ci->callstatus ^= _CIST_LEQ;  /* clear mark */
    if (res < 0)
      _luaG_ordererror(L, l, r);
    return !res;  /* result is negated */
  }
}


/*
** Main operation for equality of Lua values; return 't1 == t2'.
** L == NULL means raw equality (no metamethods)
*/
int _luaV_equalobj (_lua_State *L, const _TValue *t1, const _TValue *t2) {
  const _TValue *tm;
  if (_ttype(t1) != _ttype(t2)) {  /* not the same variant? */
    if (_ttnov(t1) != _ttnov(t2) || _ttnov(t1) != _LUA_TNUMBER)
      return 0;  /* only numbers can be equal with different variants */
    else {  /* two numbers with different variants */
      _lua_Integer i1, i2;  /* compare them as integers */
      return (_tointeger(t1, &i1) && _tointeger(t2, &i2) && i1 == i2);
    }
  }
  /* values have same type and same variant */
  switch (_ttype(t1)) {
    case _LUA_TNIL: return 1;
    case _LUA_TNUMINT: return (_ivalue(t1) == _ivalue(t2));
    case _LUA_TNUMFLT: return _luai_numeq(_fltvalue(t1), _fltvalue(t2));
    case _LUA_TBOOLEAN: return _bvalue(t1) == _bvalue(t2);  /* true must be 1 !! */
    case _LUA_TLIGHTUSERDATA: return _pvalue(t1) == _pvalue(t2);
    case _LUA_TQUAT:
    case _LUA_TVECTOR4:
      if (_v4value(t1).w != _v4value(t2).w) return 0;
    case _LUA_TVECTOR3:
      if (_v4value(t1).z != _v4value(t2).z) return 0;
    case _LUA_TVECTOR2:
      if (_v4value(t1).y != _v4value(t2).y) return 0;
      if (_v4value(t1).x != _v4value(t2).x) return 0;
      return 1;
    case _LUA_TLCF: return _fvalue(t1) == _fvalue(t2);
    case _LUA_TSHRSTR: return _eqshrstr(_tsvalue(t1), _tsvalue(t2));
    case _LUA_TLNGSTR: return _luaS_eqlngstr(_tsvalue(t1), _tsvalue(t2));
    case _LUA_TUSERDATA: {
      if (_uvalue(t1) == _uvalue(t2)) return 1;
      else if (L == NULL) return 0;
      tm = _fasttm(L, _uvalue(t1)->metatable, _TM_EQ);
      if (tm == NULL)
        tm = _fasttm(L, _uvalue(t2)->metatable, _TM_EQ);
      break;  /* will try TM */
    }
    case _LUA_TTABLE: {
      if (_hvalue(t1) == _hvalue(t2)) return 1;
      else if (L == NULL) return 0;
      tm = _fasttm(L, _hvalue(t1)->metatable, _TM_EQ);
      if (tm == NULL)
        tm = _fasttm(L, _hvalue(t2)->metatable, _TM_EQ);
      break;  /* will try TM */
    }
    default:
      return _gcvalue(t1) == _gcvalue(t2);
  }
  if (tm == NULL)  /* no TM? */
    return 0;  /* objects are different */
  _luaT_callTM(L, tm, t1, t2, L->top, 1);  /* call TM */
  return !_l_isfalse(L->top);
}


/* macro used by '_luaV_concat' to ensure that element at 'o' is a string */
#define _tostring(L,o)  \
	(_ttisstring(o) || (_cvt2str(o) && (_luaO_tostring(L, o), 1)))

#define _isemptystr(o)	(_ttisshrstring(o) && _tsvalue(o)->shrlen == 0)

/*
** Main operation for concatenation: concat 'total' values in the stack,
** from 'L->top - total' up to 'L->top - 1'.
*/
void _luaV_concat (_lua_State *L, int total) {
  _lua_assert(total >= 2);
  do {
    _StkId top = L->top;
    int n = 2;  /* number of elements handled in this pass (at least 2) */
    if (!(_ttisstring(top-2) || _cvt2str(top-2)) || !_tostring(L, top-1))
      _luaT_trybinTM(L, top-2, top-1, top-2, _TM_CONCAT);
    else if (_isemptystr(top - 1))  /* second operand is empty? */
      _cast_void(_tostring(L, top - 2));  /* result is first operand */
    else if (_isemptystr(top - 2)) {  /* first operand is an empty string? */
      _setobjs2s(L, top - 2, top - 1);  /* result is second op. */
    }
    else {
      /* at least two non-empty string values; get as many as possible */
      size_t tl = _vslen(top - 1);
      char *buffer;
      int i;
      /* collect total length */
      for (i = 1; i < total && _tostring(L, top-i-1); i++) {
        size_t l = _vslen(top - i - 1);
        if (l >= (_MAX_SIZE/sizeof(char)) - tl)
          _luaG_runerror(L, "string length overflow");
        tl += l;
      }
      buffer = _luaZ_openspace(L, &_G(L)->buff, tl);
      tl = 0;
      n = i;
      do {  /* copy all strings to buffer */
        size_t l = _vslen(top - i);
        memcpy(buffer+tl, _svalue(top-i), l * sizeof(char));
        tl += l;
      } while (--i > 0);
      _setsvalue2s(L, top-n, _luaS_newlstr(L, buffer, tl));  /* create result */
    }
    total -= n-1;  /* got 'n' strings to create 1 new */
    L->top -= n-1;  /* popped 'n' strings and pushed one */
  } while (total > 1);  /* repeat until only 1 result left */
}

/*
** Main operation 'ra' = #rb'.
*/
void _luaV_objlen (_lua_State *L, _StkId ra, const _TValue *rb) {
  const _TValue *tm;
  switch (_ttype(rb)) {
  case _LUA_TVECTOR2: {
	  _lua_Float4 f4 = _v2value(rb);
	  _setfltvalue(ra, sqrtf(f4.x*f4.x + f4.y*f4.y));
	  return;
  }
  case _LUA_TVECTOR3: {
	  _lua_Float4 f4 = _v3value(rb);
	  _setfltvalue(ra, sqrtf(f4.x*f4.x + f4.y*f4.y + f4.z*f4.z));
	  return;
  }
  case _LUA_TVECTOR4:
  case _LUA_TQUAT: {
	  _lua_Float4 f4 = _qvalue(rb);
	  _setfltvalue(ra, sqrtf(f4.w*f4.w + f4.x*f4.x + f4.y*f4.y + f4.z*f4.z));
	  return;
  }
    case _LUA_TTABLE: {
      _Table *h = _hvalue(rb);
      tm = _fasttm(L, h->metatable, _TM_LEN);
      if (tm) break;  /* metamethod? break switch to call it */
      _setivalue(ra, _luaH_getn(h));  /* else primitive len */
      return;
    }
    case _LUA_TSHRSTR: {
      _setivalue(ra, _tsvalue(rb)->shrlen);
      return;
    }
    case _LUA_TLNGSTR: {
      _setivalue(ra, _tsvalue(rb)->_u.lnglen);
      return;
    }
    default: {  /* try metamethod */
      tm = _luaT_gettmbyobj(L, rb, _TM_LEN);
      if (_ttisnil(tm)) { /* no metamethod? */
        if (_ttype(rb) == _LUA_TNUMBER) {
          _setfltvalue(ra, fabs(_nvalue(rb)));
        } else {
          _luaG_typeerror(L, rb, "get length of");
		}
	  }
      break;
    }
  }
  _luaT_callTM(L, tm, rb, rb, ra, 1);
}


/*
** Integer division; return 'm // n', that is, floor(m/n).
** C division truncates its result (rounds towards zero).
** 'floor(q) == trunc(q)' when 'q >= 0' or when 'q' is integer,
** otherwise 'floor(q) == trunc(q) - 1'.
*/
_lua_Integer _luaV_div (_lua_State *L, _lua_Integer m, _lua_Integer n) {
  if (_l_castS2U(n) + 1u <= 1u) {  /* special cases: -1 or 0 */
    if (n == 0)
      _luaG_runerror(L, "attempt to divide by zero");
    return _intop(-, 0, m);   /* n==-1; avoid overflow with 0x80000...//-1 */
  }
  else {
    _lua_Integer q = m / n;  /* perform C division */
    if ((m ^ n) < 0 && m % n != 0)  /* 'm/n' would be negative non-integer? */
      q -= 1;  /* correct result for different rounding */
    return q;
  }
}


/*
** Integer modulus; return 'm % n'. (Assume that C '%' with
** negative operands follows C99 behavior. See previous comment
** about _luaV_div.)
*/
_lua_Integer _luaV_mod (_lua_State *L, _lua_Integer m, _lua_Integer n) {
  if (_l_castS2U(n) + 1u <= 1u) {  /* special cases: -1 or 0 */
    if (n == 0)
      _luaG_runerror(L, "attempt to perform 'n%%0'");
    return 0;   /* m % -1 == 0; avoid overflow with 0x80000...%-1 */
  }
  else {
    _lua_Integer r = m % n;
    if (r != 0 && (m ^ n) < 0)  /* 'm/n' would be non-integer negative? */
      r += n;  /* correct result for different rounding */
    return r;
  }
}


/* number of bits in an integer */
#define _NBITS	_cast_int(sizeof(_lua_Integer) * CHAR_BIT)

/*
** Shift left operation. (Shift right just negates 'y'.)
*/
_lua_Integer _luaV_shiftl (_lua_Integer x, _lua_Integer y) {
  if (y < 0) {  /* shift right? */
    if (y <= -_NBITS) return 0;
    else return _intop(>>, x, -y);
  }
  else {  /* shift left */
    if (y >= _NBITS) return 0;
    else return _intop(<<, x, y);
  }
}


/*
** _check whether cached closure in prototype 'p' may be reused, that is,
** whether there is a cached closure with the same upvalues needed by
** new closure to be created.
*/
static _LClosure *_getcached (_Proto *p, _UpVal **encup, _StkId base) {
  _LClosure *c = p->cache;
  if (c != NULL) {  /* is there a cached closure? */
    int nup = p->sizeupvalues;
    _Upvaldesc *uv = p->upvalues;
    int i;
    for (i = 0; i < nup; i++) {  /* _check whether it has right upvalues */
      _TValue *v = uv[i].instack ? base + uv[i].idx : encup[uv[i].idx]->v;
      if (c->upvals[i]->v != v)
        return NULL;  /* wrong upvalue; _cannot reuse closure */
    }
  }
  return c;  /* return cached closure (or NULL if no cached closure) */
}


/*
** create a new Lua closure, push it in the stack, and initialize
** its upvalues. Note that the closure is not cached if prototype is
** already black (which means that 'cache' was already cleared by the
** GC).
*/
static void _pushclosure (_lua_State *L, _Proto *p, _UpVal **encup, _StkId base,
                         _StkId ra) {
  int nup = p->sizeupvalues;
  _Upvaldesc *uv = p->upvalues;
  int i;
  _LClosure *ncl = _luaF_newLclosure(L, nup);
  ncl->p = p;
  _setclLvalue(L, ra, ncl);  /* anchor new closure in stack */
  for (i = 0; i < nup; i++) {  /* fill in its upvalues */
    if (uv[i].instack)  /* upvalue refers to local variable? */
      ncl->upvals[i] = _luaF_findupval(L, base + uv[i].idx);
    else  /* get upvalue from enclosing function */
      ncl->upvals[i] = encup[uv[i].idx];
    ncl->upvals[i]->refcount++;
    /* new closure is white, so we do not need a barrier here */
  }
  if (!_isblack(p))  /* cache will not break GC invariant? */
    p->cache = ncl;  /* _save it on cache for reuse */
}


/*
** finish execution of an opcode interrupted by an yield
*/
void _luaV_finishOp (_lua_State *L) {
  _CallInfo *ci = L->ci;
  _StkId base = ci->_u.l.base;
  _Instruction inst = *(ci->_u.l.savedpc - 1);  /* interrupted instruction */
  _OpCode op = _GET_OPCODE(inst);
  switch (op) {  /* finish its execution */
    case OP_ADD: case OP_SUB: case OP_MUL: case OP_DIV: case OP_IDIV:
    case OP_BAND: case OP_BOR: case OP_BXOR: case OP_SHL: case OP_SHR:
    case OP_MOD: case OP_POW:
    case OP_UNM: case OP_BNOT: case OP_LEN:
    case OP_GETTABUP: case OP_GETTABLE: case OP_SELF: {
      _setobjs2s(L, base + _GETARG_A(inst), --L->top);
      break;
    }
    case OP_LE: case OP_LT: case OP_EQ: {
      int res = !_l_isfalse(L->top - 1);
      L->top--;
      if (ci->callstatus & _CIST_LEQ) {  /* "<=" using "<" instead? */
        _lua_assert(op == OP_LE);
        ci->callstatus ^= _CIST_LEQ;  /* clear mark */
        res = !res;  /* negate result */
      }
      _lua_assert(_GET_OPCODE(*ci->_u.l.savedpc) == OP_JMP);
      if (res != _GETARG_A(inst))  /* condition failed? */
        ci->_u.l.savedpc++;  /* skip jump instruction */
      break;
    }
    case OP_CONCAT: {
      _StkId top = L->top - 1;  /* top when '_luaT_trybinTM' was called */
      int b = _GETARG_B(inst);      /* first element to concatenate */
      int total = _cast_int(top - 1 - (base + b));  /* yet to concatenate */
      _setobj2s(L, top - 2, top);  /* put TM result in proper position */
      if (total > 1) {  /* are there elements to concat? */
        L->top = top - 1;  /* top is one after last element (at top-2) */
        _luaV_concat(L, total);  /* concat them (may yield again) */
      }
      /* move final result to final position */
      _setobj2s(L, ci->_u.l.base + _GETARG_A(inst), L->top - 1);
      L->top = ci->top;  /* restore top */
      break;
    }
    case OP_TFORCALL: {
      _lua_assert(_GET_OPCODE(*ci->_u.l.savedpc) == OP_TFORLOOP);
      L->top = ci->top;  /* correct top */
      break;
    }
    case OP_CALL: {
      if (_GETARG_C(inst) - 1 >= 0)  /* nresults >= 0? */
        L->top = ci->top;  /* adjust results */
      break;
    }
    case OP_TAILCALL: case OP_SETTABUP: case OP_SETTABLE:
      break;
    default: _lua_assert(0);
  }
}




/*
** {==================================================================
** Function '_luaV_execute': main interpreter loop
** ===================================================================
*/


/*
** some macros for common tasks in '_luaV_execute'
*/

#if !defined(_luai_runtimecheck)
#define _luai_runtimecheck(L, c)		/* void */
#endif


#define _RA(i)	(base+_GETARG_A(i))
/* to be used after possible stack reallocation */
#define _RB(i)	_check_exp(_getBMode(_GET_OPCODE(i)) == OpArgR, base+_GETARG_B(i))
#define _RC(i)	_check_exp(_getCMode(_GET_OPCODE(i)) == OpArgR, base+_GETARG_C(i))
#define _RKB(i)	_check_exp(_getBMode(_GET_OPCODE(i)) == OpArgK, \
	_ISK(_GETARG_B(i)) ? k+_INDEXK(_GETARG_B(i)) : base+_GETARG_B(i))
#define _RKC(i)	_check_exp(_getCMode(_GET_OPCODE(i)) == OpArgK, \
	_ISK(_GETARG_C(i)) ? k+_INDEXK(_GETARG_C(i)) : base+_GETARG_C(i))
#define _KBx(i)  \
  (k + (_GETARG_Bx(i) != 0 ? _GETARG_Bx(i) - 1 : _GETARG_Ax(*ci->_u.l.savedpc++)))


/* execute a jump instruction */
#define _dojump(ci,i,e) \
  { int a = _GETARG_A(i); \
    if (a > 0) _luaF_close(L, ci->_u.l.base + a - 1); \
    ci->_u.l.savedpc += _GETARG_sBx(i) + e; }

/* for test instructions, execute the jump instruction that follows it */
#define _donextjump(ci)	{ i = *ci->_u.l.savedpc; _dojump(ci, i, 1); }


#define _Protect(x)	{ {x;}; base = ci->_u.l.base; }

#define _checkGC(L,c)  \
  _Protect( _luaC_condGC(L,{L->top = (c);  /* limit of live values */ \
                          _luaC_step(L); \
                          L->top = ci->top;})  /* restore top */ \
           _luai_threadyield(L); )


#define _vmdispatch(o)	switch(o)
#define _vmcase(l)	case l:
#define _vmbreak		break

static _TString *_resolve_absolute_path (_lua_State *L, const char *file, const char *rel)
{
  // Resolves and canonicalises rel (in the context of the dir part of file).
  // Handles .. and .
  // Breaks up both file and rel into a list of dirs.
  // Chops the filename from file.
  // Compresses this to handle .. and .
  // Reconsitutes into an absolute path.
  unsigned file_len, rel_len;
  char **pieces, **pieces2;
  char *str;
  unsigned i;
  unsigned piece_id = 0;
  unsigned pieces2_id = 0;
  _TString *r;

  char *file2, *rel2;
  file_len = strlen(file);
  rel_len = strlen(rel);
  file2 = malloc(file_len+1);
  rel2 = malloc(rel_len+1);
  strcpy(file2, file);
  strcpy(rel2, rel);
  // Conservative upper limit on the number of pieces.
  // Even this is a tiny amount of memory though, so we're fine.
  pieces = malloc(sizeof(char*) * (file_len + rel_len));
  pieces2 = malloc(sizeof(char*) * (file_len + rel_len));

  if (rel2[0] != '/') {
    unsigned last_slash = 0;
    _lua_assert(file2[0] == '/');
    // Note: this strips everything after the last /
    for (i=1 ; i<file_len ; ++i) {
      if (file2[i] == '/') {
        file2[i] = '\0';
        pieces[piece_id++] = &file2[last_slash+1];
        last_slash = i;
      }
    }
    last_slash = -1;
    for (i=0 ; i<rel_len ; ++i) {
      if (rel2[i] == '/') {
        rel2[i] = '\0';
        pieces[piece_id++] = &rel2[last_slash+1];
        last_slash = i;
      }
    }
    pieces[piece_id++] = &rel2[last_slash+1];
  } else {
    unsigned last_slash = 0;
    for (i=1 ; i<rel_len ; ++i) {
      if (rel2[i] == '/') {
        rel2[i] = '\0';
        pieces[piece_id++] = &rel2[last_slash+1];
        last_slash = i;
      }
    }
    pieces[piece_id++] = &rel2[last_slash+1];
  }

  // compress out the . and ..
  {
    unsigned sz = 2; // leading / and terminating '\0'
    for (i=0 ; i<piece_id ; ++i) {
      if (!strcmp(pieces[i], ".")) {
        // skip it
      } else if (!strcmp(pieces[i], "")) {
        // skip it
      } else if (!strcmp(pieces[i], "..")) {
        // condition ensures that /../foo is handled (by ignoring the ..)
        if (pieces2_id == 0) {
          free(pieces2);
          free(pieces);
          free(file2);
          free(rel2);
          _luaG_runerror(L, "Too many .. in path.");
        }
        pieces2_id--;
      } else {
        pieces2[pieces2_id++] = pieces[i];
        sz += strlen(pieces[i]) + 1; // include _next / or '\0'
      }
    }
    str = malloc(sz);
  }
  free(pieces);

  // now concatenate into a string
  {
    unsigned str_id = 0;
    unsigned i = 0;
    str[str_id++] = '/';
    for (i=0 ; i<pieces2_id ; ++i) {
      unsigned j=0;
      char *piece;
      unsigned piece_len;
      piece = pieces2[i];
      piece_len = strlen(piece);
      if (i > 0) str[str_id++] = '/';
      for (j=0 ; j<piece_len ; ++j)
        str[str_id++] = piece[j];
    }
    str[str_id++] = '\0';
  }
  free(pieces2);

  r = _luaS_new(L, str);
  free(str);

  free(file2);
  free(rel2);
  return r;
}

void _luaV_execute (_lua_State *L) {
  _CallInfo *ci = L->ci;
  _LClosure *cl;
  _TValue *k;
  _StkId base;
 newframe:  /* reentry point when frame changes (call/return) */
  _lua_assert(ci == L->ci);
  cl = _clLvalue(ci->func);
  k = cl->p->k;
  base = ci->_u.l.base;
  /* main loop of interpreter */
  for (;;) {
    _Instruction i = *(ci->_u.l.savedpc++);
    _StkId ra;
    if ((L->hookmask & (_LUA_MASKLINE | _LUA_MASKCOUNT)) &&
        (--L->hookcount == 0 || L->hookmask & _LUA_MASKLINE)) {
      _Protect(_luaG_traceexec(L));
    }
    /* WARNING: several calls may realloc the stack and invalidate 'ra' */
    ra = _RA(i);
    _lua_assert(base == ci->_u.l.base);
    _lua_assert(base <= L->top && L->top < L->stack + L->stacksize);
    _vmdispatch (_GET_OPCODE(i)) {
      _vmcase(OP_MOVE) {
        _setobjs2s(L, ra, _RB(i));
        _vmbreak;
      }
      _vmcase(OP_LOADK) {
        _TValue *rb = k + _GETARG_Bx(i);
        _setobj2s(L, ra, rb);
        _vmbreak;
      }
      _vmcase(OP_LOADKPATH) {
        _TString *str;
        _TValue *rb;
        const char *rel;
		rb = k + _GETARG_Bx(i);
        _lua_assert(_ttisstring(rb));
		rel = _getstr(_tsvalue(rb));
        if (rel[0] == '/') {
          str = _resolve_absolute_path(L, "/", rel);
        } else {
          const char *src = "/";
		  _CallInfo *frame;
          for (frame=ci ; frame!=&L->base_ci ; frame=frame->previous) {
			_Closure *cl;
            _StkId func;
			_Proto *p;
			const char *file;
			func = frame->func;
            _lua_assert(_ttisfunction(func));
            if (!_ttisclosure(func)) continue;
            cl = _clvalue(func);
            if (!cl) continue;
            if (cl->c.tt == _LUA_TCCL) continue;
            p = cl->l.p;
            if (!p) continue;
            if (!p->source) continue;
            file = _getstr(p->source);
            if (file[0] == '@') {
              src = &file[1];
              break;
            }
          }
          str = _resolve_absolute_path(L, src, rel);
        }
        _setsvalue(L, ra, str);
        _checkGC(L, ra + 1);
        _vmbreak;
      }
      _vmcase(OP_LOADKX) {
        _TValue *rb;
        _lua_assert(_GET_OPCODE(*ci->_u.l.savedpc) == OP_EXTRAARG);
        rb = k + _GETARG_Ax(*ci->_u.l.savedpc++);
        _setobj2s(L, ra, rb);
        _vmbreak;
      }
      _vmcase(OP_LOADBOOL) {
        _setbvalue(ra, _GETARG_B(i));
        if (_GETARG_C(i)) ci->_u.l.savedpc++;  /* skip _next instruction (if C) */
        _vmbreak;
      }
      _vmcase(OP_LOADNIL) {
        int b = _GETARG_B(i);
        do {
          _setnilvalue(ra++);
        } while (b--);
        _vmbreak;
      }
      _vmcase(OP_GETUPVAL) {
        int b = _GETARG_B(i);
        _setobj2s(L, ra, cl->upvals[b]->v);
        _vmbreak;
      }
      _vmcase(OP_GETTABUP) {
        int b = _GETARG_B(i);
        _Protect(_luaV_gettable(L, cl->upvals[b]->v, _RKC(i), ra));
        _vmbreak;
      }
      _vmcase(OP_GETTABLE) {
        _Protect(_luaV_gettable(L, _RB(i), _RKC(i), ra));
        _vmbreak;
      }
      _vmcase(OP_SETTABUP) {
        int a = _GETARG_A(i);
        _Protect(_luaV_settable(L, cl->upvals[a]->v, _RKB(i), _RKC(i)));
        _vmbreak;
      }
      _vmcase(OP_SETUPVAL) {
        _UpVal *uv = cl->upvals[_GETARG_B(i)];
        _setobj(L, uv->v, ra);
        _luaC_upvalbarrier(L, uv);
        _vmbreak;
      }
      _vmcase(OP_SETTABLE) {
        _Protect(_luaV_settable(L, ra, _RKB(i), _RKC(i)));
        _vmbreak;
      }
      _vmcase(OP_NEWTABLE) {
        int b = _GETARG_B(i);
        int c = _GETARG_C(i);
        _Table *t = _luaH_new(L);
        _sethvalue(L, ra, t);
        if (b != 0 || c != 0)
          _luaH_resize(L, t, _luaO_fb2int(b), _luaO_fb2int(c));
        _checkGC(L, ra + 1);
        _vmbreak;
      }
      _vmcase(OP_SELF) {
        _StkId rb = _RB(i);
        _setobjs2s(L, ra+1, rb);
        _Protect(_luaV_gettable(L, rb, _RKC(i), ra));
        _vmbreak;
      }
      _vmcase(OP_ADD) {
        _TValue *rb = _RKB(i);
        _TValue *rc = _RKC(i);
        _lua_Number nb; _lua_Number nc;
        if (_ttisinteger(rb) && _ttisinteger(rc)) {
          _lua_Integer ib = _ivalue(rb); _lua_Integer ic = _ivalue(rc);
          _setivalue(ra, _intop(+, ib, ic));
        }
        else if (_tonumber(rb, &nb) && _tonumber(rc, &nc)) {
          _setfltvalue(ra, _luai_numadd(L, nb, nc));
        }
        else { _Protect(_luaT_trybinTM(L, rb, rc, ra, _TM_ADD)); }
        _vmbreak;
      }
      _vmcase(OP_SUB) {
        _TValue *rb = _RKB(i);
        _TValue *rc = _RKC(i);
        _lua_Number nb; _lua_Number nc;
        if (_ttisinteger(rb) && _ttisinteger(rc)) {
          _lua_Integer ib = _ivalue(rb); _lua_Integer ic = _ivalue(rc);
          _setivalue(ra, _intop(-, ib, ic));
        }
        else if (_tonumber(rb, &nb) && _tonumber(rc, &nc)) {
          _setfltvalue(ra, _luai_numsub(L, nb, nc));
        }
        else { _Protect(_luaT_trybinTM(L, rb, rc, ra, _TM_SUB)); }
        _vmbreak;
      }
      _vmcase(OP_MUL) {
        _TValue *rb = _RKB(i);
        _TValue *rc = _RKC(i);
        _lua_Number nb; _lua_Number nc;
        if (_ttisinteger(rb) && _ttisinteger(rc)) {
          _lua_Integer ib = _ivalue(rb); _lua_Integer ic = _ivalue(rc);
          _setivalue(ra, _intop(*, ib, ic));
        }
        else if (_tonumber(rb, &nb) && _tonumber(rc, &nc)) {
          _setfltvalue(ra, _luai_nummul(L, nb, nc));
        }
        else { _Protect(_luaT_trybinTM(L, rb, rc, ra, _TM_MUL)); }
        _vmbreak;
      }
      _vmcase(OP_DIV) {  /* float division (always with floats) */
        _TValue *rb = _RKB(i);
        _TValue *rc = _RKC(i);
        _lua_Number nb; _lua_Number nc;
		if (_tonumber(rb, &nb) && _tonumber(rc, &nc)) {
			_setfltvalue(ra, _luai_numdiv(L, nb, nc));
		}
        else {
			_Protect(_luaT_trybinTM(L, rb, rc, ra, _TM_DIV));
		}
        _vmbreak;
      }
      _vmcase(OP_BAND) {
        _TValue *rb = _RKB(i);
        _TValue *rc = _RKC(i);
        _lua_Integer ib; _lua_Integer ic;
        if (_tointeger(rb, &ib) && _tointeger(rc, &ic)) {
          _setivalue(ra, _intop(&, ib, ic));
        }
        else { _Protect(_luaT_trybinTM(L, rb, rc, ra, _TM_BAND)); }
        _vmbreak;
      }
      _vmcase(OP_BOR) {
        _TValue *rb = _RKB(i);
        _TValue *rc = _RKC(i);
        _lua_Integer ib; _lua_Integer ic;
        if (_tointeger(rb, &ib) && _tointeger(rc, &ic)) {
          _setivalue(ra, _intop(|, ib, ic));
        }
        else { _Protect(_luaT_trybinTM(L, rb, rc, ra, _TM_BOR)); }
        _vmbreak;
      }
      _vmcase(OP_BXOR) {
        _TValue *rb = _RKB(i);
        _TValue *rc = _RKC(i);
        _lua_Integer ib; _lua_Integer ic;
        if (_tointeger(rb, &ib) && _tointeger(rc, &ic)) {
          _setivalue(ra, _intop(^, ib, ic));
        }
        else { _Protect(_luaT_trybinTM(L, rb, rc, ra, _TM_BXOR)); }
        _vmbreak;
      }
      _vmcase(OP_SHL) {
        _TValue *rb = _RKB(i);
        _TValue *rc = _RKC(i);
        _lua_Integer ib; _lua_Integer ic;
        if (_tointeger(rb, &ib) && _tointeger(rc, &ic)) {
          _setivalue(ra, _luaV_shiftl(ib, ic));
        }
        else { _Protect(_luaT_trybinTM(L, rb, rc, ra, _TM_SHL)); }
        _vmbreak;
      }
      _vmcase(OP_SHR) {
        _TValue *rb = _RKB(i);
        _TValue *rc = _RKC(i);
        _lua_Integer ib; _lua_Integer ic;
        if (_tointeger(rb, &ib) && _tointeger(rc, &ic)) {
          _setivalue(ra, _luaV_shiftl(ib, -ic));
        }
        else { _Protect(_luaT_trybinTM(L, rb, rc, ra, _TM_SHR)); }
        _vmbreak;
      }
      _vmcase(OP_MOD) {
        _TValue *rb = _RKB(i);
        _TValue *rc = _RKC(i);
        _lua_Number nb; _lua_Number nc;
        if (_ttisinteger(rb) && _ttisinteger(rc)) {
          _lua_Integer ib = _ivalue(rb); _lua_Integer ic = _ivalue(rc);
          _setivalue(ra, _luaV_mod(L, ib, ic));
        }
        else if (_tonumber(rb, &nb) && _tonumber(rc, &nc)) {
          _lua_Number m;
          _luai_nummod(L, nb, nc, m);
          _setfltvalue(ra, m);
        }
        else { _Protect(_luaT_trybinTM(L, rb, rc, ra, _TM_MOD)); }
        _vmbreak;
      }
      _vmcase(OP_IDIV) {  /* floor division */
        _TValue *rb = _RKB(i);
        _TValue *rc = _RKC(i);
        _lua_Number nb; _lua_Number nc;
        if (_ttisinteger(rb) && _ttisinteger(rc)) {
          _lua_Integer ib = _ivalue(rb); _lua_Integer ic = _ivalue(rc);
          _setivalue(ra, _luaV_div(L, ib, ic));
        }
        else if (_tonumber(rb, &nb) && _tonumber(rc, &nc)) {
          _setfltvalue(ra, _luai_numidiv(L, nb, nc));
        }
        else { _Protect(_luaT_trybinTM(L, rb, rc, ra, _TM_IDIV)); }
        _vmbreak;
      }
      _vmcase(OP_POW) {
        _TValue *rb = _RKB(i);
        _TValue *rc = _RKC(i);
        _lua_Number nb; _lua_Number nc;
        if (_tonumber(rb, &nb) && _tonumber(rc, &nc)) {
          _setfltvalue(ra, _luai_numpow(L, nb, nc));
        }
        else { _Protect(_luaT_trybinTM(L, rb, rc, ra, _TM_POW)); }
        _vmbreak;
      }
      _vmcase(OP_UNM) {
        _TValue *rb = _RB(i);
        _lua_Number nb;
        if (_ttisinteger(rb)) {
          _lua_Integer ib = _ivalue(rb);
          _setivalue(ra, _intop(-, 0, ib));
        }
        else if (_tonumber(rb, &nb)) {
          _setfltvalue(ra, _luai_numunm(L, nb));
        }
        else {
          _Protect(_luaT_trybinTM(L, rb, rb, ra, _TM_UNM));
        }
        _vmbreak;
      }
      _vmcase(OP_BNOT) {
        _TValue *rb = _RB(i);
        _lua_Integer ib;
        if (_tointeger(rb, &ib)) {
          _setivalue(ra, _intop(^, ~_l_castS2U(0), ib));
        }
        else {
          _Protect(_luaT_trybinTM(L, rb, rb, ra, _TM_BNOT));
        }
        _vmbreak;
      }
      _vmcase(OP_NOT) {
        int res = _l_isfalse(_RB(i));  /* _next _assignment may change this value */
        _setbvalue(ra, res);
        _vmbreak;
      }
      _vmcase(OP_LEN) {
        _Protect(_luaV_objlen(L, ra, _RB(i)));
        _vmbreak;
      }
      _vmcase(OP_CONCAT) {
        int b = _GETARG_B(i);
        int c = _GETARG_C(i);
        _StkId rb;
        L->top = base + c + 1;  /* mark the end of concat operands */
        _Protect(_luaV_concat(L, c - b + 1));
        ra = _RA(i);  /* 'luav_concat' may invoke TMs and move the stack */
        rb = base + b;
        _setobjs2s(L, ra, rb);
        _checkGC(L, (ra >= rb ? ra + 1 : rb));
        L->top = ci->top;  /* restore top */
        _vmbreak;
      }
      _vmcase(OP_JMP) {
        _dojump(ci, i, 0);
        _vmbreak;
      }
      _vmcase(OP_EQ) {
        _TValue *rb = _RKB(i);
        _TValue *rc = _RKC(i);
        _Protect(
          if (_cast_int(_luaV_equalobj(L, rb, rc)) != _GETARG_A(i))
            ci->_u.l.savedpc++;
          else
            _donextjump(ci);
        )
        _vmbreak;
      }
      _vmcase(OP_LT) {
        _Protect(
          if (_luaV_lessthan(L, _RKB(i), _RKC(i)) != _GETARG_A(i))
            ci->_u.l.savedpc++;
          else
            _donextjump(ci);
        )
        _vmbreak;
      }
      _vmcase(OP_LE) {
        _Protect(
          if (_luaV_lessequal(L, _RKB(i), _RKC(i)) != _GETARG_A(i))
            ci->_u.l.savedpc++;
          else
            _donextjump(ci);
        )
        _vmbreak;
      }
      _vmcase(OP_TEST) {
        if (_GETARG_C(i) ? _l_isfalse(ra) : !_l_isfalse(ra))
            ci->_u.l.savedpc++;
          else
          _donextjump(ci);
        _vmbreak;
      }
      _vmcase(OP_TESTSET) {
        _TValue *rb = _RB(i);
        if (_GETARG_C(i) ? _l_isfalse(rb) : !_l_isfalse(rb))
          ci->_u.l.savedpc++;
        else {
          _setobjs2s(L, ra, rb);
          _donextjump(ci);
        }
        _vmbreak;
      }
      _vmcase(OP_CALL) {
        int b = _GETARG_B(i);
        int nresults = _GETARG_C(i) - 1;
        if (b != 0) L->top = ra+b;  /* else previous instruction set top */
        if (_luaD_precall(L, ra, nresults)) {  /* C function? */
          if (nresults >= 0) L->top = ci->top;  /* adjust results */
          base = ci->_u.l.base;
        }
        else {  /* Lua function */
          ci = L->ci;
          ci->callstatus |= _CIST_REENTRY;
          goto newframe;  /* restart _luaV_execute over new Lua function */
        }
        _vmbreak;
      }
      _vmcase(OP_TAILCALL) {
        int b = _GETARG_B(i);
        if (b != 0) L->top = ra+b;  /* else previous instruction set top */
        _lua_assert(_GETARG_C(i) - 1 == _LUA_MULTRET);
        if (_luaD_precall(L, ra, _LUA_MULTRET))  /* C function? */
          base = ci->_u.l.base;
        else {
          /* tail call: put called frame (n) in place of caller one (o) */
          _CallInfo *nci = L->ci;  /* called frame */
          _CallInfo *oci = nci->previous;  /* caller frame */
          _StkId nfunc = nci->func;  /* called function */
          _StkId ofunc = oci->func;  /* caller function */
          /* last stack slot filled by 'precall' */
          _StkId lim = nci->_u.l.base + _getproto(nfunc)->numparams;
          int aux;
          /* close all upvalues from previous call */
          if (cl->p->sizep > 0) _luaF_close(L, oci->_u.l.base);
          /* move new frame into old one */
          for (aux = 0; nfunc + aux < lim; aux++)
            _setobjs2s(L, ofunc + aux, nfunc + aux);
          oci->_u.l.base = ofunc + (nci->_u.l.base - nfunc);  /* correct base */
          oci->top = L->top = ofunc + (L->top - nfunc);  /* correct top */
          oci->_u.l.savedpc = nci->_u.l.savedpc;
          oci->callstatus |= _CIST_TAIL;  /* function was tail called */
          ci = L->ci = oci;  /* remove new frame */
          _lua_assert(L->top == oci->_u.l.base + _getproto(ofunc)->maxstacksize);
          goto newframe;  /* restart _luaV_execute over new Lua function */
        }
        _vmbreak;
      }
      _vmcase(OP_RETURN) {
        int b = _GETARG_B(i);
        if (cl->p->sizep > 0) _luaF_close(L, base);
        b = _luaD_poscall(L, ra, (b != 0 ? b - 1 : L->top - ra));
        if (!(ci->callstatus & _CIST_REENTRY))  /* 'ci' still the called one */
          return;  /* external invocation: return */
        else {  /* invocation via reentry: continue execution */
          ci = L->ci;
          if (b) L->top = ci->top;
          _lua_assert(_isLua(ci));
          _lua_assert(_GET_OPCODE(*((ci)->_u.l.savedpc - 1)) == OP_CALL);
          goto newframe;  /* restart _luaV_execute over new Lua function */
        }
      }
      _vmcase(OP_FORLOOP) {
        if (_ttisinteger(ra)) {  /* integer loop? */
          _lua_Integer step = _ivalue(ra + 2);
          _lua_Integer idx = _ivalue(ra) + step; /* increment index */
          _lua_Integer limit = _ivalue(ra + 1);
          if ((0 < step) ? (idx <= limit) : (limit <= idx)) {
            ci->_u.l.savedpc += _GETARG_sBx(i);  /* jump back */
            _chgivalue(ra, idx);  /* update internal index... */
            _setivalue(ra + 3, idx);  /* ...and external index */
          }
        }
        else {  /* floating loop */
          _lua_Number step = _fltvalue(ra + 2);
          _lua_Number idx = _luai_numadd(L, _fltvalue(ra), step); /* inc. index */
          _lua_Number limit = _fltvalue(ra + 1);
          if (_luai_numlt(0, step) ? _luai_numle(idx, limit)
                                  : _luai_numle(limit, idx)) {
            ci->_u.l.savedpc += _GETARG_sBx(i);  /* jump back */
            _chgfltvalue(ra, idx);  /* update internal index... */
            _setfltvalue(ra + 3, idx);  /* ...and external index */
          }
        }
        _vmbreak;
      }
      _vmcase(OP_FORPREP) {
        _TValue *init = ra;
        _TValue *plimit = ra + 1;
        _TValue *pstep = ra + 2;
        _lua_Integer ilimit;
        int stopnow;
        if (_ttisinteger(init) && _ttisinteger(pstep) &&
            _forlimit(plimit, &ilimit, _ivalue(pstep), &stopnow)) {
          /* all values are integer */
          _lua_Integer initv = (stopnow ? 0 : _ivalue(init));
          _setivalue(plimit, ilimit);
          _setivalue(init, initv - _ivalue(pstep));
        }
        else {  /* try making all values floats */
          _lua_Number ninit; _lua_Number nlimit; _lua_Number nstep;
          if (!_tonumber(plimit, &nlimit))
            _luaG_runerror(L, "'for' limit must be a number");
          _setfltvalue(plimit, nlimit);
          if (!_tonumber(pstep, &nstep))
            _luaG_runerror(L, "'for' step must be a number");
          _setfltvalue(pstep, nstep);
          if (!_tonumber(init, &ninit))
            _luaG_runerror(L, "'for' initial value must be a number");
          _setfltvalue(init, _luai_numsub(L, ninit, nstep));
        }
        ci->_u.l.savedpc += _GETARG_sBx(i);
        _vmbreak;
      }
      _vmcase(OP_TFORCALL) {
        _StkId cb = ra + 3;  /* call base */
        _setobjs2s(L, cb+2, ra+2);
        _setobjs2s(L, cb+1, ra+1);
        _setobjs2s(L, cb, ra);
        L->top = cb + 3;  /* func. + 2 args (state and index) */
        _Protect(_luaD_call(L, cb, _GETARG_C(i), 1));
        L->top = ci->top;
        i = *(ci->_u.l.savedpc++);  /* go to _next instruction */
        ra = _RA(i);
        _lua_assert(_GET_OPCODE(i) == OP_TFORLOOP);
        goto l_tforloop;
      }
      _vmcase(OP_TFORLOOP) {
        l_tforloop:
        if (!_ttisnil(ra + 1)) {  /* continue loop? */
          _setobjs2s(L, ra, ra + 1);  /* _save control variable */
           ci->_u.l.savedpc += _GETARG_sBx(i);  /* jump back */
        }
        _vmbreak;
      }
      _vmcase(OP_SETLIST) {
        int n = _GETARG_B(i);
        int c = _GETARG_C(i);
        unsigned int last;
        _Table *h;
        if (n == 0) n = _cast_int(L->top - ra) - 1;
        if (c == 0) {
          _lua_assert(_GET_OPCODE(*ci->_u.l.savedpc) == OP_EXTRAARG);
          c = _GETARG_Ax(*ci->_u.l.savedpc++);
        }
        _luai_runtimecheck(L, _ttistable(ra));
        h = _hvalue(ra);
        last = ((c-1)*_LFIELDS_PER_FLUSH) + n;
        if (last > h->sizearray)  /* needs more space? */
          _luaH_resizearray(L, h, last);  /* pre-allocate it at once */
        for (; n > 0; n--) {
          _TValue *val = ra+n;
          _luaH_setint(L, h, last--, val);
          _luaC_barrierback(L, h, val);
        }
        L->top = ci->top;  /* correct top (in case of previous open call) */
        _vmbreak;
      }
      _vmcase(OP_CLOSURE) {
        _Proto *p = cl->p->p[_GETARG_Bx(i)];
        _LClosure *ncl = _getcached(p, cl->upvals, base);  /* cached closure */
        if (ncl == NULL)  /* no _match? */
          _pushclosure(L, p, cl->upvals, base, ra);  /* create a new one */
        else
          _setclLvalue(L, ra, ncl);  /* push cashed closure */
        _checkGC(L, ra + 1);
        _vmbreak;
      }
      _vmcase(OP_VARARG) {
        int b = _GETARG_B(i) - 1;
        int j;
        int n = _cast_int(base - ci->func) - cl->p->numparams - 1;
        if (b < 0) {  /* B == 0? */
          b = n;  /* get all var. arguments */
          _Protect(_luaD_checkstack(L, n));
          ra = _RA(i);  /* previous call may change the stack */
          L->top = ra + n;
        }
        for (j = 0; j < b; j++) {
          if (j < n) {
            _setobjs2s(L, ra + j, base - n + j);
          }
          else {
            _setnilvalue(ra + j);
          }
        }
        _vmbreak;
      }
      _vmcase(OP_EXTRAARG) {
        _lua_assert(0);
        _vmbreak;
      }
    }
  }
}

/* }================================================================== */

