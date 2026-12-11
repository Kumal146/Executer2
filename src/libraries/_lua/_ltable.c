/*
** $Id: ltable.c,v 2.111 2015/06/09 14:21:13 roberto Exp $
** Lua tables (hash)
** See Copyright Notice in lua.h
*/

#define _ltable_c
#define _LUA_CORE

#include "_lprefix.h"


/*
** Implementation of tables (aka arrays, objects, or hash tables).
** Tables keep its elements in two parts: an array part and a hash part.
** Non-negative integer keys are all candidates to be kept in the array
** part. The actual size of the array is the largest 'n' such that
** more than half the slots between 1 and n are in use.
** Hash uses a mix of chained scatter table with Brent's variation.
** A main invariant of these tables is that, if an element is not
** in its main position (i.e. the 'original' position that its hash gives
** to it), then the colliding element is in its own main position.
** Hence even when the load factor reaches 100%, performance remains good.
*/

#include <math.h>
#include <limits.h>

#include "_lua.h"

#include "_ldebug.h"
#include "_ldo.h"
#include "_lgc.h"
#include "_lmem.h"
#include "_lobject.h"
#include "_lstate.h"
#include "_lstring.h"
#include "_ltable.h"
#include "_lvm.h"


/*
** Maximum size of array part (_MAXASIZE) is 2^_MAXABITS. _MAXABITS is
** the largest integer such that _MAXASIZE fits in an unsigned int.
*/
#define _MAXABITS	_cast_int(sizeof(int) * CHAR_BIT - 1)
#define _MAXASIZE	(1u << _MAXABITS)

/*
** Maximum size of hash part is 2^_MAXHBITS. _MAXHBITS is the largest
** integer such that 2^_MAXHBITS fits in a signed int. (Note that the
** maximum number of elements in a table, 2^_MAXABITS + 2^_MAXHBITS, still
** fits comfortably in an unsigned int.)
*/
#define _MAXHBITS	(_MAXABITS - 1)


#define _hashpow2(t,n)		(_gnode(t, _lmod((n), _sizenode(t))))

#define _hashstr(t,str)		_hashpow2(t, (str)->hash)
#define _hashboolean(t,p)	_hashpow2(t, p)
#define _hashint(t,i)		_hashpow2(t, i)


/*
** for some types, it is better to avoid modulus by power of 2, as
** they tend to have many 2 factors.
*/
#define _hashmod(t,n)	(_gnode(t, ((n) % ((_sizenode(t)-1)|1))))


#define _hashpointer(t,p)	_hashmod(t, _point2uint(p))


#define _dummynode		(&_dummynode_)

#define _isdummy(n)		((n) == _dummynode)

static const _Node _dummynode_ = {
  {_NILCONSTANT},  /* value */
  {{_NILCONSTANT, 0}}  /* key */
};


/*
** Hash for floating-point numbers.
** The main computation should be just
**     n = frepx(n, &i); return (n * INT_MAX) + i
** but there are some numerical subtleties.
** In a two-complement representation, INT_MAX does not has an exact
** representation as a float, but INT_MIN does; because the absolute
** value of 'frexp' is smaller than 1 (unless 'n' is inf/NaN), the
** absolute value of the product 'frexp * -INT_MIN' is smaller or equal
** to INT_MAX. Next, the use of 'unsigned int' avoids overflows when
** adding 'i'; the use of '~_u' (instead of '-_u') avoids problems with
** INT_MIN.
*/
#if !defined(l_hashfloat)
static int _l_hashfloat (_lua_Number n) {
  int i;
  _lua_Integer ni;
  n = _l_mathop(frexp)(n, &i) * -_cast_num(INT_MIN);
  if (!_lua_numbertointeger(n, &ni)) {  /* is 'n' inf/-inf/NaN? */
    _lua_assert(_luai_numisnan(n) || _l_mathop(fabs)(n) == HUGE_VAL);
    return 0;
  }
  else {  /* normal case */
    unsigned int _u = _cast(unsigned int, i) + _cast(unsigned int, ni);
    return _cast_int(_u <= _cast(unsigned int, INT_MAX) ? _u : ~_u);
  }
}
#endif


/*
** returns the 'main' position of an element in a table (that is, the index
** of its hash value)
*/
static _Node *_mainposition (const _Table *t, const _TValue *key) {
  switch (_ttype(key)) {
    case _LUA_TNUMINT:
      return _hashint(t, _ivalue(key));
    case _LUA_TNUMFLT:
      return _hashmod(t, _l_hashfloat(_fltvalue(key)));
    case _LUA_TSHRSTR:
      return _hashstr(t, _tsvalue(key));
    case _LUA_TLNGSTR: {
      _TString *s = _tsvalue(key);
      if (s->extra == 0) {  /* no hash? */
        s->hash = _luaS_hash(_getstr(s), s->_u.lnglen, s->hash);
        s->extra = 1;  /* now it has its hash */
      }
      return _hashstr(t, _tsvalue(key));
    }
    case _LUA_TBOOLEAN:
      return _hashboolean(t, _bvalue(key));
    case _LUA_TLIGHTUSERDATA:
      return _hashpointer(t, _pvalue(key));
    case _LUA_TLCF:
      return _hashpointer(t, _fvalue(key));
    default:
      return _hashpointer(t, _gcvalue(key));
  }
}


/*
** returns the index for 'key' if 'key' is an appropriate key to live in
** the array part of the table, 0 otherwise.
*/
static unsigned int _arrayindex (const _TValue *key) {
  if (_ttisinteger(key)) {
    _lua_Integer k = _ivalue(key);
    if (0 < k && (_lua_Unsigned)k <= _MAXASIZE)
      return _cast(unsigned int, k);  /* 'key' is an appropriate array index */
  }
  return 0;  /* 'key' did not _match some condition */
}


/*
** returns the index of a 'key' for table traversals. First goes all
** elements in the array part, then elements in the hash part. The
** beginning of a traversal is signaled by 0.
*/
static unsigned int _findindex (_lua_State *L, _Table *t, _StkId key) {
  unsigned int i;
  if (_ttisnil(key)) return 0;  /* first iteration */
  i = _arrayindex(key);
  if (i != 0 && i <= t->sizearray)  /* is 'key' inside array part? */
    return i;  /* yes; that's the index */
  else {
    int nx;
    _Node *n = _mainposition(t, key);
    for (;;) {  /* _check whether 'key' is somewhere in the chain */
      /* key may be dead already, but it is ok to use it in '_next' */
      if (_luaV_rawequalobj(_gkey(n), key) ||
            (_ttisdeadkey(_gkey(n)) && _iscollectable(key) &&
             _deadvalue(_gkey(n)) == _gcvalue(key))) {
        i = _cast_int(n - _gnode(t, 0));  /* key index in hash table */
        /* hash elements are numbered after array ones */
        return (i + 1) + t->sizearray;
      }
      nx = _gnext(n);
      if (nx == 0)
        _luaG_runerror(L, "invalid key to '_next'");  /* key not found */
      else n += nx;
    }
  }
}


int _luaH_next (_lua_State *L, _Table *t, _StkId key) {
  unsigned int i = _findindex(L, t, key);  /* find original element */
  for (; i < t->sizearray; i++) {  /* try first array part */
    if (!_ttisnil(&t->array[i])) {  /* a non-nil value? */
      _setivalue(key, i + 1);
      _setobj2s(L, key+1, &t->array[i]);
      return 1;
    }
  }
  for (i -= t->sizearray; _cast_int(i) < _sizenode(t); i++) {  /* hash part */
    if (!_ttisnil(_gval(_gnode(t, i)))) {  /* a non-nil value? */
      _setobj2s(L, key, _gkey(_gnode(t, i)));
      _setobj2s(L, key+1, _gval(_gnode(t, i)));
      return 1;
    }
  }
  return 0;  /* no more elements */
}


/*
** {=============================================================
** Rehash
** ==============================================================
*/

/*
** Compute the optimal size for the array part of table 't'. 'nums' is a
** "count array" where 'nums[i]' is the number of integers in the table
** between 2^(i - 1) + 1 and 2^i. 'pna' enters with the total number of
** integer keys in the table and leaves with the number of keys that
** will go to the array part; return the optimal size.
*/
static unsigned int _computesizes (unsigned int nums[], unsigned int *pna) {
  int i;
  unsigned int twotoi;  /* 2^i (candidate for optimal size) */
  unsigned int a = 0;  /* number of elements smaller than 2^i */
  unsigned int na = 0;  /* number of elements to go to array part */
  unsigned int optimal = 0;  /* optimal size for array part */
  /* loop while keys can fill more than half of total size */
  for (i = 0, twotoi = 1; *pna > twotoi / 2; i++, twotoi *= 2) {
    if (nums[i] > 0) {
      a += nums[i];
      if (a > twotoi/2) {  /* more than half elements present? */
        optimal = twotoi;  /* optimal size (till now) */
        na = a;  /* all elements up to 'optimal' will go to array part */
      }
    }
  }
  _lua_assert((optimal == 0 || optimal / 2 < na) && na <= optimal);
  *pna = na;
  return optimal;
}


static int _countint (const _TValue *key, unsigned int *nums) {
  unsigned int k = _arrayindex(key);
  if (k != 0) {  /* is 'key' an appropriate array index? */
    nums[_luaO_ceillog2(k)]++;  /* count as such */
    return 1;
  }
  else
    return 0;
}


/*
** Count keys in array part of table 't': Fill 'nums[i]' with
** number of keys that will go into corresponding slice and return
** total number of non-nil keys.
*/
static unsigned int _numusearray (const _Table *t, unsigned int *nums) {
  int lg;
  unsigned int ttlg;  /* 2^lg */
  unsigned int ause = 0;  /* summation of 'nums' */
  unsigned int i = 1;  /* count to traverse all array keys */
  /* traverse each slice */
  for (lg = 0, ttlg = 1; lg <= _MAXABITS; lg++, ttlg *= 2) {
    unsigned int lc = 0;  /* counter */
    unsigned int lim = ttlg;
    if (lim > t->sizearray) {
      lim = t->sizearray;  /* adjust upper limit */
      if (i > lim)
        break;  /* no more elements to count */
    }
    /* count elements in range (2^(lg - 1), 2^lg] */
    for (; i <= lim; i++) {
      if (!_ttisnil(&t->array[i-1]))
        lc++;
    }
    nums[lg] += lc;
    ause += lc;
  }
  return ause;
}


static int _numusehash (const _Table *t, unsigned int *nums, unsigned int *pna) {
  int totaluse = 0;  /* total number of elements */
  int ause = 0;  /* elements added to 'nums' (can go to array part) */
  int i = _sizenode(t);
  while (i--) {
    _Node *n = &t->node[i];
    if (!_ttisnil(_gval(n))) {
      ause += _countint(_gkey(n), nums);
      totaluse++;
    }
  }
  *pna += ause;
  return totaluse;
}


static void _setarrayvector (_lua_State *L, _Table *t, unsigned int size) {
  unsigned int i;
  _luaM_reallocvector(L, t->array, t->sizearray, size, _TValue);
  for (i=t->sizearray; i<size; i++)
     _setnilvalue(&t->array[i]);
  t->sizearray = size;
}


static void _setnodevector (_lua_State *L, _Table *t, unsigned int size) {
  int lsize;
  if (size == 0) {  /* no elements to hash part? */
    t->node = _cast(_Node *, _dummynode);  /* use common '_dummynode' */
    lsize = 0;
  }
  else {
    int i;
    lsize = _luaO_ceillog2(size);
    if (lsize > _MAXHBITS)
      _luaG_runerror(L, "table overflow");
    size = _twoto(lsize);
    t->node = _luaM_newvector(L, size, _Node);
    for (i = 0; i < (int)size; i++) {
      _Node *n = _gnode(t, i);
      _gnext(n) = 0;
      _setnilvalue(_wgkey(n));
      _setnilvalue(_gval(n));
    }
  }
  t->lsizenode = _cast_byte(lsize);
  t->lastfree = _gnode(t, size);  /* all positions are free */
}


void _luaH_resize (_lua_State *L, _Table *t, unsigned int nasize,
                                          unsigned int nhsize) {
  unsigned int i;
  int j;
  unsigned int oldasize = t->sizearray;
  int oldhsize = t->lsizenode;
  _Node *nold = t->node;  /* _save old hash ... */
  if (nasize > oldasize)  /* array part must grow? */
    _setarrayvector(L, t, nasize);
  /* create new hash part with appropriate size */
  _setnodevector(L, t, nhsize);
  if (nasize < oldasize) {  /* array part must shrink? */
    t->sizearray = nasize;
    /* re-insert elements from vanishing slice */
    for (i=nasize; i<oldasize; i++) {
      if (!_ttisnil(&t->array[i]))
        _luaH_setint(L, t, i + 1, &t->array[i]);
    }
    /* shrink array */
    _luaM_reallocvector(L, t->array, oldasize, nasize, _TValue);
  }
  /* re-insert elements from hash part */
  for (j = _twoto(oldhsize) - 1; j >= 0; j--) {
    _Node *old = nold + j;
    if (!_ttisnil(_gval(old))) {
      /* doesn't need barrier/invalidate cache, as entry was
         already present in the table */
      _setobjt2t(L, _luaH_set(L, t, _gkey(old)), _gval(old));
    }
  }
  if (!_isdummy(nold))
    _luaM_freearray(L, nold, _cast(size_t, _twoto(oldhsize))); /* free old hash */
}


void _luaH_resizearray (_lua_State *L, _Table *t, unsigned int nasize) {
  int nsize = _isdummy(t->node) ? 0 : _sizenode(t);
  _luaH_resize(L, t, nasize, nsize);
}

/*
** nums[i] = number of keys 'k' where 2^(i - 1) < k <= 2^i
*/
static void _rehash (_lua_State *L, _Table *t, const _TValue *ek) {
  unsigned int asize;  /* optimal size for array part */
  unsigned int na;  /* number of keys in the array part */
  unsigned int nums[_MAXABITS + 1];
  int i;
  int totaluse;
  for (i = 0; i <= _MAXABITS; i++) nums[i] = 0;  /* reset counts */
  na = _numusearray(t, nums);  /* count keys in array part */
  totaluse = na;  /* all those keys are integer keys */
  totaluse += _numusehash(t, nums, &na);  /* count keys in hash part */
  /* count extra key */
  na += _countint(ek, nums);
  totaluse++;
  /* compute new size for array part */
  asize = _computesizes(nums, &na);
  /* resize the table to new computed sizes */
  _luaH_resize(L, t, asize, totaluse - na);
}



/*
** }=============================================================
*/


_Table *_luaH_new (_lua_State *L) {
  _GCObject *o = _luaC_newobj(L, _LUA_TTABLE, sizeof(_Table));
  _Table *t = _gco2t(o);
  t->metatable = NULL;
  t->flags = _cast_byte(~0);
  t->array = NULL;
  t->sizearray = 0;
  _setnodevector(L, t, 0);
  return t;
}


void _luaH_free (_lua_State *L, _Table *t) {
  if (!_isdummy(t->node))
    _luaM_freearray(L, t->node, _cast(size_t, _sizenode(t)));
  _luaM_freearray(L, t->array, t->sizearray);
  _luaM_free(L, t);
}


static _Node *_getfreepos (_Table *t) {
  while (t->lastfree > t->node) {
    t->lastfree--;
    if (_ttisnil(_gkey(t->lastfree)))
      return t->lastfree;
  }
  return NULL;  /* could not find a free place */
}



/*
** inserts a new key into a hash table; first, _check whether key's main
** position is free. If not, _check whether colliding node is in its main
** position or not: if it is not, move colliding node to an empty place and
** put new key in its main position; otherwise (colliding node is in its main
** position), new key goes to an empty position.
*/
_TValue *_luaH_newkey (_lua_State *L, _Table *t, const _TValue *key) {
  _Node *mp;
  _TValue aux;
  if (_ttisnil(key)) _luaG_runerror(L, "table index is nil");
  else if (_ttisfloat(key)) {
    _lua_Integer k;
    if (_luaV_tointeger(key, &k, 0)) {  /* index is int? */
      _setivalue(&aux, k);
      key = &aux;  /* insert it as an integer */
    }
    else if (_luai_numisnan(_fltvalue(key)))
      _luaG_runerror(L, "table index is NaN");
  }
  mp = _mainposition(t, key);
  if (!_ttisnil(_gval(mp)) || _isdummy(mp)) {  /* main position is taken? */
    _Node *othern;
    _Node *f = _getfreepos(t);  /* get a free place */
    if (f == NULL) {  /* _cannot find a free place? */
      _rehash(L, t, key);  /* grow table */
      /* whatever called 'newkey' takes care of TM cache and GC barrier */
      return _luaH_set(L, t, key);  /* insert key into grown table */
    }
    _lua_assert(!_isdummy(f));
    othern = _mainposition(t, _gkey(mp));
    if (othern != mp) {  /* is colliding node out of its main position? */
      /* yes; move colliding node into free position */
      while (othern + _gnext(othern) != mp)  /* find previous */
        othern += _gnext(othern);
      _gnext(othern) = _cast_int(f - othern);  /* rechain to point to 'f' */
      *f = *mp;  /* copy colliding node into free pos. (mp->_next also goes) */
      if (_gnext(mp) != 0) {
        _gnext(f) += _cast_int(mp - f);  /* correct '_next' */
        _gnext(mp) = 0;  /* now 'mp' is free */
      }
      _setnilvalue(_gval(mp));
    }
    else {  /* colliding node is in its own main position */
      /* new node will go into free position */
      if (_gnext(mp) != 0)
        _gnext(f) = _cast_int((mp + _gnext(mp)) - f);  /* chain new position */
      else _lua_assert(_gnext(f) == 0);
      _gnext(mp) = _cast_int(f - mp);
      mp = f;
    }
  }
  _setnodekey(L, &mp->i_key, key);
  _luaC_barrierback(L, t, key);
  _lua_assert(_ttisnil(_gval(mp)));
  return _gval(mp);
}


/*
** search function for integers
*/
const _TValue *_luaH_getint (_Table *t, _lua_Integer key) {
  /* (1 <= key && key <= t->sizearray) */
  if (_l_castS2U(key - 1) < t->sizearray)
    return &t->array[key - 1];
  else {
    _Node *n = _hashint(t, key);
    for (;;) {  /* _check whether 'key' is somewhere in the chain */
      if (_ttisinteger(_gkey(n)) && _ivalue(_gkey(n)) == key)
        return _gval(n);  /* that's it */
      else {
        int nx = _gnext(n);
        if (nx == 0) break;
        n += nx;
      }
    };
    return _luaO_nilobject;
  }
}


/*
** search function for short strings
*/
const _TValue *_luaH_getstr (_Table *t, _TString *key) {
  _Node *n = _hashstr(t, key);
  _lua_assert(key->tt == _LUA_TSHRSTR);
  for (;;) {  /* _check whether 'key' is somewhere in the chain */
    const _TValue *k = _gkey(n);
    if (_ttisshrstring(k) && _eqshrstr(_tsvalue(k), key))
      return _gval(n);  /* that's it */
    else {
      int nx = _gnext(n);
      if (nx == 0) break;
      n += nx;
    }
  };
  return _luaO_nilobject;
}


/*
** main search function
*/
const _TValue *_luaH_get (_Table *t, const _TValue *key) {
  switch (_ttype(key)) {
    case _LUA_TSHRSTR: return _luaH_getstr(t, _tsvalue(key));
    case _LUA_TNUMINT: return _luaH_getint(t, _ivalue(key));
    case _LUA_TNIL: return _luaO_nilobject;
    case _LUA_TNUMFLT: {
      _lua_Integer k;
      if (_luaV_tointeger(key, &k, 0)) /* index is int? */
        return _luaH_getint(t, k);  /* use specialized version */
      /* else... */
    }  /* FALLTHROUGH */
    default: {
      _Node *n = _mainposition(t, key);
      for (;;) {  /* _check whether 'key' is somewhere in the chain */
        if (_luaV_rawequalobj(_gkey(n), key))
          return _gval(n);  /* that's it */
        else {
          int nx = _gnext(n);
          if (nx == 0) break;
          n += nx;
        }
      };
      return _luaO_nilobject;
    }
  }
}


/*
** beware: when using this function you probably need to _check a GC
** barrier and invalidate the TM cache.
*/
_TValue *_luaH_set (_lua_State *L, _Table *t, const _TValue *key) {
  const _TValue *p = _luaH_get(t, key);
  if (p != _luaO_nilobject)
    return _cast(_TValue *, p);
  else return _luaH_newkey(L, t, key);
}


void _luaH_setint (_lua_State *L, _Table *t, _lua_Integer key, _TValue *value) {
  const _TValue *p = _luaH_getint(t, key);
  _TValue *cell;
  if (p != _luaO_nilobject)
    cell = _cast(_TValue *, p);
  else {
    _TValue k;
    _setivalue(&k, key);
    cell = _luaH_newkey(L, t, &k);
  }
  _setobj2t(L, cell, value);
}


static int _unbound_search (_Table *t, unsigned int j) {
  unsigned int i = j;  /* i is zero or a present index */
  j++;
  /* find 'i' and 'j' such that i is present and j is not */
  while (!_ttisnil(_luaH_getint(t, j))) {
    i = j;
    if (j > _cast(unsigned int, _MAX_INT)/2) {  /* overflow? */
      /* table was built with bad purposes: resort to linear search */
      i = 1;
      while (!_ttisnil(_luaH_getint(t, i))) i++;
      return i - 1;
    }
    j *= 2;
  }
  /* now do a binary search between them */
  while (j - i > 1) {
    unsigned int m = (i+j)/2;
    if (_ttisnil(_luaH_getint(t, m))) j = m;
    else i = m;
  }
  return i;
}


/*
** Try to find a boundary in table 't'. A 'boundary' is an integer index
** such that t[i] is non-nil and t[i+1] is nil (and 0 if t[1] is nil).
*/
int _luaH_getn (_Table *t) {
  unsigned int j = t->sizearray;
  if (j > 0 && _ttisnil(&t->array[j - 1])) {
    /* there is a boundary in the array part: (binary) search for it */
    unsigned int i = 0;
    while (j - i > 1) {
      unsigned int m = (i+j)/2;
      if (_ttisnil(&t->array[m - 1])) j = m;
      else i = m;
    }
    return i;
  }
  /* else must find a boundary in hash part */
  else if (_isdummy(t->node))  /* hash part is empty? */
    return j;  /* that is easy... */
  else return _unbound_search(t, j);
}


#if defined(GRIT_POWER_TTYPE)
int _luaH_type (const _Table *t) {
  if (t->sizearray == 0)
    return t->node == _dummynode ? _LUA_TTEMPTY : _LUA_TTHASH;
  return t->node == _dummynode ? _LUA_TTARRAY : _LUA_TTMIXED;
}
#endif

#if defined(LUA_DEBUG)

_Node *_luaH_mainposition (const _Table *t, const _TValue *key) {
  return mainposition(t, key);
}

int _luaH_isdummy (_Node *n) { return _isdummy(n); }

#endif
