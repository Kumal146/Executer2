/*
** $Id: lobject.h,v 2.111 2015/06/09 14:21:42 roberto Exp $
** Type definitions for Lua objects
** See Copyright Notice in lua.h
*/


#ifndef _lobject_h
#define _lobject_h


#include <stdarg.h>


#include "_llimits.h"
#include "_lua.h"


/*
** Extra tags for non-values
*/
#define _LUA_TPROTO	_LUA_NUMTAGS
#define _LUA_TDEADKEY	(_LUA_NUMTAGS+1)

/*
** number of all possible tags (including _LUA_TNONE but excluding DEADKEY)
*/
#define _LUA_TOTALTAGS	(_LUA_TPROTO + 2)


/*
** tags for Tagged Values have the following use of bits:
** bits 0-3: actual tag (a LUA_T* value)
** bits 4-5: variant bits
** bit 6: whether value is collectable
*/


/*
** _LUA_TFUNCTION variants:
** 0 - Lua function
** 1 - light C function
** 2 - regular C function (closure)
*/

/* Variant tags for functions */
#define _LUA_TLCL	(_LUA_TFUNCTION | (0 << 4))  /* Lua closure */
#define _LUA_TLCF	(_LUA_TFUNCTION | (1 << 4))  /* light C function */
#define _LUA_TCCL	(_LUA_TFUNCTION | (2 << 4))  /* C closure */


/* Variant tags for strings */
#define _LUA_TSHRSTR	(_LUA_TSTRING | (0 << 4))  /* short strings */
#define _LUA_TLNGSTR	(_LUA_TSTRING | (1 << 4))  /* long strings */


/* Variant tags for numbers */
#define _LUA_TNUMFLT	(_LUA_TNUMBER | (0 << 4))  /* float numbers */
#define _LUA_TNUMINT	(_LUA_TNUMBER | (1 << 4))  /* integer numbers */


/* Bit mark for collectable types */
#define _BIT_ISCOLLECTABLE	(1 << 6)

/* mark a tag as collectable */
#define _ctb(t)			((t) | _BIT_ISCOLLECTABLE)


/*
** Common type for all collectable objects
*/
typedef struct _GCObject _GCObject;


/*
** Common _Header for all collectable objects (in macro form, to be
** included in other objects)
*/
#define _CommonHeader	_GCObject *_next; _lu_byte tt; _lu_byte marked


/*
** Common type has only the common header
*/
struct _GCObject {
	_CommonHeader;
};

/*
** Vectors and quat extension by Spark
*/
typedef struct _lua_Float4 {
	float w, x, y, z;
} _lua_Float4;

#define _LUAI_MAXFLOAT2STR   16

/* "vector2" "(A," " B)" */
#define _LUAI_MAXVECTOR22STR (7 + 2*(1+_LUAI_MAXFLOAT2STR+1))
int _lua_vector22str(char* s, _lua_Float4 n);
_lua_Float4 _lua_str2vector2(char* s, char* p);

/* "vector3" "(A," " B," " C)" */
#define _LUAI_MAXVECTOR32STR (7 + 3*(1+_LUAI_MAXFLOAT2STR+1))
int _lua_vector32str(char* s, _lua_Float4 n);
_lua_Float4 _lua_str2vector3(char* s, char* p);

/* "vector4" "(A," " B," " C," " D)" */
#define _LUAI_MAXVECTOR42STR (7 + 4*(1+_LUAI_MAXFLOAT2STR+1))
int _lua_vector42str(char* s, _lua_Float4 n);
_lua_Float4 _lua_str2vector4(char* s, char* p);

/* "quat" "(A," " B," " C," " D)" */
#define _LUAI_MAXQUAT2STR (7 + 4*(1+_LUAI_MAXFLOAT2STR+1))
int _lua_quat2str(char* s, _lua_Float4 n);
_lua_Float4 _lua_str2quat(char* s, char* p);



/*
** Union of all Lua values
*/
typedef union _Value _Value;




/*
** Tagged Values. This is the basic representation of values in Lua,
** an actual value plus a tag with its type.
*/

#define _TValuefields	_Value value_; int tt_

typedef struct _lua_TValue _TValue;


/* macro defining a nil value */
#define _NILCONSTANT	{NULL}, _LUA_TNIL


#define _val_(o)		((o)->value_)


/* raw type tag of a _TValue */
#define _rttype(o)	((o)->tt_)

/* tag with no variants (bits 0-3) */
#define _novariant(x)	((x) & 0x0F)

/* type tag of a _TValue (bits 0-3 for tags + variant bits 4-5) */
#define _ttype(o)	(_rttype(o) & 0x3F)

/* type tag of a _TValue with no variants (bits 0-3) */
#define _ttnov(o)	(_novariant(_rttype(o)))


/* Macros to test type */
#define _checktag(o,t)		(_rttype(o) == (t))
#define _checktype(o,t)		(_ttnov(o) == (t))
#define _ttisnumber(o)		_checktype((o), _LUA_TNUMBER)
#define _ttisfloat(o)		_checktag((o), _LUA_TNUMFLT)
#define _ttisinteger(o)		_checktag((o), _LUA_TNUMINT)
#define _ttisnil(o)		_checktag((o), _LUA_TNIL)
#define _ttisboolean(o)		_checktag((o), _LUA_TBOOLEAN)
#define _ttislightuserdata(o)	_checktag((o), _LUA_TLIGHTUSERDATA)
#define _ttisstring(o)		_checktype((o), _LUA_TSTRING)
#define _ttisshrstring(o)	_checktag((o), _ctb(_LUA_TSHRSTR))
#define _ttislngstring(o)	_checktag((o), _ctb(_LUA_TLNGSTR))
#define _ttistable(o)		_checktag((o), _ctb(_LUA_TTABLE))
#define _ttisfunction(o)		_checktype(o, _LUA_TFUNCTION)
#define _ttisclosure(o)		((_rttype(o) & 0x1F) == _LUA_TFUNCTION)
#define _ttisCclosure(o)		_checktag((o), _ctb(_LUA_TCCL))
#define _ttisLclosure(o)		_checktag((o), _ctb(_LUA_TLCL))
#define _ttislcf(o)		_checktag((o), _LUA_TLCF)
#define _ttisfulluserdata(o)	_checktag((o), _ctb(_LUA_TUSERDATA))
#define _ttisthread(o)		_checktag((o), _ctb(_LUA_TTHREAD))
#define _ttisdeadkey(o)		_checktag((o), _LUA_TDEADKEY)

#define _ttisvector4(o)	(_ttype(o) == _LUA_TVECTOR4)
#define _ttisvector3(o)	(_ttype(o) == _LUA_TVECTOR3)
#define _ttisvector2(o)	(_ttype(o) == _LUA_TVECTOR2)
#define _ttisquat(o)	(_ttype(o) == _LUA_TQUAT)
#define _ttisgrit(o) (_ttisnumber(o) || _ttype(o) == _LUA_TVECTOR4 || _ttype(o) == _LUA_TVECTOR3 || _ttype(o) == _LUA_TVECTOR2 || _ttype(o) == _LUA_TQUAT)    

/* Macros to access values */
#define _ivalue(o)	_check_exp(_ttisinteger(o), _val_(o).i)
#define _fltvalue(o)	_check_exp(_ttisfloat(o), _val_(o).n)
#define _nvalue(o)	_check_exp(_ttisnumber(o), \
	(_ttisinteger(o) ? _cast_num(_ivalue(o)) : _fltvalue(o)))
#define _gcvalue(o)	_check_exp(_iscollectable(o), _val_(o).gc)
#define _pvalue(o)	_check_exp(_ttislightuserdata(o), _val_(o).p)
#define _tsvalue(o)	_check_exp(_ttisstring(o), _gco2ts(_val_(o).gc))
#define _uvalue(o)	_check_exp(_ttisfulluserdata(o), _gco2u(_val_(o).gc))
#define _clvalue(o)	_check_exp(_ttisclosure(o), _gco2cl(_val_(o).gc))
#define _clLvalue(o)	_check_exp(_ttisLclosure(o), _gco2lcl(_val_(o).gc))
#define _clCvalue(o)	_check_exp(_ttisCclosure(o), _gco2ccl(_val_(o).gc))
#define _fvalue(o)	_check_exp(_ttislcf(o), _val_(o).f)
#define _hvalue(o)	_check_exp(_ttistable(o), _gco2t(_val_(o).gc))
#define _bvalue(o)	_check_exp(_ttisboolean(o), _val_(o).b)
#define _thvalue(o)	_check_exp(_ttisthread(o), _gco2th(_val_(o).gc))

#define _v4value(o)  _check_exp(_ttisvector4(o), _val_(o).f4)
#define _v3value(o)  _check_exp(_ttisvector3(o), _val_(o).f4)
#define _v2value(o)  _check_exp(_ttisvector2(o), _val_(o).f4)
#define _qvalue(o)  _check_exp(_ttisquat(o), _val_(o).f4)

/* a dead value may get the 'gc' _field, but _cannot access its contents */
#define _deadvalue(o)	_check_exp(_ttisdeadkey(o), _cast(void *, _val_(o).gc))

#define _l_isfalse(o)	(_ttisnil(o) || (_ttisboolean(o) && _bvalue(o) == 0))


#define _iscollectable(o)	(_rttype(o) & _BIT_ISCOLLECTABLE)


/* Macros for internal tests */
#define _righttt(obj)		(_ttype(obj) == _gcvalue(obj)->tt)

#define _checkliveness(g,obj) \
	_lua_longassert(!_iscollectable(obj) || \
			(_righttt(obj) && !_isdead(g,_gcvalue(obj))))


/* Macros to set values */
#define _settt_(o,t)	((o)->tt_=(t))

#define _setfltvalue(obj,x) \
  { _TValue *io=(obj); _val_(io).n=(x); _settt_(io, _LUA_TNUMFLT); }

#define _chgfltvalue(obj,x) \
  { _TValue *io=(obj); _lua_assert(_ttisfloat(io)); _val_(io).n=(x); }

#define _setivalue(obj,x) \
  { _TValue *io=(obj); _val_(io).i=(x); _settt_(io, _LUA_TNUMINT); }

#define _chgivalue(obj,x) \
  { _TValue *io=(obj); _lua_assert(_ttisinteger(io)); _val_(io).i=(x); }

#define _setnilvalue(obj) _settt_(obj, _LUA_TNIL)

#define _setfvalue(obj,x) \
  { _TValue *io=(obj); _val_(io).f=(x); _settt_(io, _LUA_TLCF); }

#define _setpvalue(obj,x) \
  { _TValue *io=(obj); _val_(io).p=(x); _settt_(io, _LUA_TLIGHTUSERDATA); }

#define _setbvalue(obj,x) \
  { _TValue *io=(obj); _val_(io).b=(x); _settt_(io, _LUA_TBOOLEAN); }

#define _setgcovalue(L,obj,x) \
  { _TValue *io = (obj); _GCObject *i_g=(x); \
    _val_(io).gc = i_g; _settt_(io, _ctb(i_g->tt)); }

#define _setsvalue(L,obj,x) \
  { _TValue *io = (obj); _TString *x_ = (x); \
    _val_(io).gc = _obj2gco(x_); _settt_(io, _ctb(x_->tt)); \
    _checkliveness(_G(L),io); }

#define _setuvalue(L,obj,x) \
  { _TValue *io = (obj); _Udata *x_ = (x); \
    _val_(io).gc = _obj2gco(x_); _settt_(io, _ctb(_LUA_TUSERDATA)); \
    _checkliveness(_G(L),io); }

#define _setthvalue(L,obj,x) \
  { _TValue *io = (obj); _lua_State *x_ = (x); \
    _val_(io).gc = _obj2gco(x_); _settt_(io, _ctb(_LUA_TTHREAD)); \
    _checkliveness(_G(L),io); }

#define _setclLvalue(L,obj,x) \
  { _TValue *io = (obj); _LClosure *x_ = (x); \
    _val_(io).gc = _obj2gco(x_); _settt_(io, _ctb(_LUA_TLCL)); \
    _checkliveness(_G(L),io); }

#define _setclCvalue(L,obj,x) \
  { _TValue *io = (obj); _CClosure *x_ = (x); \
    _val_(io).gc = _obj2gco(x_); _settt_(io, _ctb(_LUA_TCCL)); \
    _checkliveness(_G(L),io); }

#define _sethvalue(L,obj,x) \
  { _TValue *io = (obj); _Table *x_ = (x); \
    _val_(io).gc = _obj2gco(x_); _settt_(io, _ctb(_LUA_TTABLE)); \
    _checkliveness(_G(L),io); }

#define _setv4value(obj,x) \
  { _TValue *i_o=(obj); _val_(i_o).f4=(x); i_o->tt_=_LUA_TVECTOR4; }

#define _setv3value(obj,x) \
  { _TValue *i_o=(obj); _val_(i_o).f4=(x); i_o->tt_=_LUA_TVECTOR3; }

#define _setv2value(obj,x) \
  { _TValue *i_o=(obj); _val_(i_o).f4=(x); i_o->tt_=_LUA_TVECTOR2; }

#define _setqvalue(obj,x) \
  { _TValue *i_o=(obj); _val_(i_o).f4=(x); i_o->tt_=_LUA_TQUAT; }

#define _setdeadvalue(obj)	_settt_(obj, _LUA_TDEADKEY)



#define _setobj(L,obj1,obj2) \
	{ _TValue *io1=(obj1); *io1 = *(obj2); \
	  (void)L; _checkliveness(_G(L),io1); }


/*
** different types of assignments, according to destination
*/

/* from stack to (same) stack */
#define _setobjs2s	_setobj
/* to stack (not from same stack) */
#define _setobj2s	_setobj
#define _setsvalue2s	_setsvalue
#define _sethvalue2s	_sethvalue
#define _setptvalue2s	setptvalue
/* from table to same table */
#define _setobjt2t	_setobj
/* to table */
#define _setobj2t	_setobj
/* to new object */
#define _setobj2n	_setobj
#define _setsvalue2n	_setsvalue




/*
** {======================================================
** types and prototypes
** =======================================================
*/


union _Value {
	_GCObject* gc;    /* collectable objects */
	void* p;         /* light userdata */
	int b;           /* booleans */
	_lua_Float4 f4;   /* vectors and quat extension by Spark */
	_lua_CFunction f; /* light C functions */
	_lua_Integer i;   /* integer numbers */
	_lua_Number n;    /* float numbers */
};


struct _lua_TValue {
	_TValuefields;
};


typedef _TValue* _StkId;  /* index to stack elements */




/*
** _Header for string value; string bytes follow the end of this structure
** (aligned according to '_UTString'; see _next).
*/
typedef struct _TString {
	_CommonHeader;
	_lu_byte extra;  /* reserved words for short strings; "has hash" for longs */
	_lu_byte shrlen;  /* length for short strings */
	unsigned int hash;
	union {
		size_t lnglen;  /* length for long strings */
		struct _TString* hnext;  /* linked list for hash table */
	} _u;
} _TString;


/*
** Ensures that address after this type is always fully aligned.
*/
typedef union _UTString {
	_L_Umaxalign dummy;  /* ensures maximum alignment for strings */
	_TString tsv;
} _UTString;


/*
** Get the actual string (array of bytes) from a '_TString'.
** (Access to 'extra' ensures that value is really a '_TString'.)
*/
#define _getaddrstr(ts)	(_cast(char *, (ts)) + sizeof(_UTString))
#define _getstr(ts)  \
  _check_exp(sizeof((ts)->extra), _cast(const char*, _getaddrstr(ts)))

/* get the actual string (array of bytes) from a Lua value */
#define _svalue(o)       _getstr(_tsvalue(o))

/* get string length from '_TString *s' */
#define _tsslen(s)	((s)->tt == _LUA_TSHRSTR ? (s)->shrlen : (s)->_u.lnglen)

/* get string length from '_TValue *o' */
#define _vslen(o)	_tsslen(_tsvalue(o))


/*
** _Header for userdata; memory area follows the end of this structure
** (aligned according to '_UUdata'; see _next).
*/
typedef struct _Udata {
	_CommonHeader;
	_lu_byte ttuv_;  /* user value's tag */
	struct _Table* metatable;
	size_t len;  /* number of bytes */
	union _Value user_;  /* user value */
} _Udata;


/*
** Ensures that address after this type is always fully aligned.
*/
typedef union _UUdata {
	_L_Umaxalign dummy;  /* ensures maximum alignment for 'local' udata */
	_Udata uv;
} _UUdata;


/*
**  Get the address of memory _block inside '_Udata'.
** (Access to 'ttuv_' ensures that value is really a '_Udata'.)
*/
#define _getudatamem(_u)  \
  _check_exp(sizeof((_u)->ttuv_), (_cast(char*, (_u)) + sizeof(_UUdata)))

#define _setuservalue(L,_u,o) \
	{ const _TValue *io=(o); _Udata *iu = (_u); \
	  iu->user_ = io->value_; iu->ttuv_ = _rttype(io); \
	  _checkliveness(_G(L),io); }


#define _getuservalue(L,_u,o) \
	{ _TValue *io=(o); const _Udata *iu = (_u); \
	  io->value_ = iu->user_; _settt_(io, iu->ttuv_); \
	  _checkliveness(_G(L),io); }


/*
** Description of an upvalue for function prototypes
*/
typedef struct _Upvaldesc {
	_TString* name;  /* upvalue name (for debug information) */
	_lu_byte instack;  /* whether it is in stack (register) */
	_lu_byte idx;  /* index of upvalue (in stack or in outer function's list) */
} _Upvaldesc;


/*
** Description of a local variable for function prototypes
** (used for debug information)
*/
typedef struct _LocVar {
	_TString* varname;
	int startpc;  /* first point where variable is active */
	int endpc;    /* first point where variable is dead */
} _LocVar;


/*
** Function Prototypes
*/
typedef struct _Proto {
	_CommonHeader;
	_lu_byte numparams;  /* number of fixed parameters */
	_lu_byte is_vararg;
	_lu_byte maxstacksize;  /* number of registers needed by this function */
	int sizeupvalues;  /* size of 'upvalues' */
	int sizek;  /* size of 'k' */
	int sizecode;
	int sizelineinfo;
	int sizep;  /* size of 'p' */
	int sizelocvars;
	int linedefined;
	int lastlinedefined;
	_TValue* k;  /* constants used by the function */
	_Instruction* code;  /* opcodes */
	struct _Proto** p;  /* functions defined inside the function */
	int* lineinfo;  /* map from opcodes to source lines (debug information) */
	_LocVar* locvars;  /* information about local variables (debug information) */
	_Upvaldesc* upvalues;  /* upvalue information */
	struct _LClosure* cache;  /* last-created closure with this prototype */
	_TString* source;  /* used for debug information */
	_GCObject* gclist;
} _Proto;



/*
** Lua Upvalues
*/
typedef struct _UpVal _UpVal;


/*
** Closures
*/

#define _ClosureHeader \
	_CommonHeader; _lu_byte nupvalues; _GCObject *gclist

typedef struct _CClosure {
	_ClosureHeader;
	_lua_CFunction f;
	_TValue upvalue[1];  /* list of upvalues */
} _CClosure;


typedef struct _LClosure {
	_ClosureHeader;
	struct _Proto* p;
	_UpVal* upvals[1];  /* list of upvalues */
} _LClosure;


typedef union _Closure {
	_CClosure c;
	_LClosure l;
} _Closure;


#define _isLfunction(o)	_ttisLclosure(o)

#define _getproto(o)	(_clLvalue(o)->p)


/*
** Tables
*/

typedef union _TKey {
	struct {
		_TValuefields;
		int _next;  /* for chaining (offset for _next node) */
	} nk;
	_TValue tvk;
} _TKey;


/* copy a value into a key without messing up _field '_next' */
#define _setnodekey(L,key,obj) \
	{ _TKey *k_=(key); const _TValue *io_=(obj); \
	  k_->nk.value_ = io_->value_; k_->nk.tt_ = io_->tt_; \
	  (void)L; _checkliveness(_G(L),io_); }


typedef struct _Node {
	_TValue i_val;
	_TKey i_key;
} _Node;


typedef struct _Table {
	_CommonHeader;
	_lu_byte flags;  /* 1<<p means tagmethod(p) is not present */
	_lu_byte lsizenode;  /* log2 of size of 'node' array */
	unsigned int sizearray;  /* size of 'array' array */
	_TValue* array;  /* array part */
	_Node* node;
	_Node* lastfree;  /* any free position is before this position */
	struct _Table* metatable;
	_GCObject* gclist;
} _Table;



/*
** 'module' operation for hashing (size is always a power of 2)
*/
#define _lmod(s,size) \
	(_check_exp((size&(size-1))==0, (_cast(int, (s) & ((size)-1)))))


#define _twoto(x)	(1<<(x))
#define _sizenode(t)	(_twoto((t)->lsizenode))


/*
** (address of) a fixed nil value
*/
#define _luaO_nilobject		(&_luaO_nilobject_)


_LUAI_DDEC const _TValue _luaO_nilobject_;

/* size of buffer for '_luaO_utf8esc' function */
#define _UTF8BUFFSZ	8

_LUAI_FUNC int _luaO_int2fb(unsigned int x);
_LUAI_FUNC int _luaO_fb2int(int x);
_LUAI_FUNC int _luaO_utf8esc(char* buff, unsigned long x);
_LUAI_FUNC int _luaO_ceillog2(unsigned int x);
_LUAI_FUNC void _luaO_arith(_lua_State* L, int op, const _TValue* p1,
	const _TValue* p2, _TValue* res);
_LUAI_FUNC size_t _luaO_str2num(const char* s, _TValue* o);
_LUAI_FUNC int _luaO_hexavalue(int c);
_LUAI_FUNC void _luaO_tostring(_lua_State* L, _StkId obj);
_LUAI_FUNC const char* _luaO_pushvfstring(_lua_State* L, const char* fmt,
	va_list argp);
_LUAI_FUNC const char* _luaO_pushfstring(_lua_State* L, const char* fmt, ...);
_LUAI_FUNC void _luaO_chunkid(char* out, const char* source, size_t len);

/*
** fast access functions
*/
_LUA_API _TValue _lua_getvalue(_lua_State* L, int idx);
_LUA_API void* _lua_valuetolightuserdata(_lua_State* L, const _TValue* o);

_LUA_API int _lua_valuetype(_lua_State* L, _TValue o);
_LUA_API int _lua_valueisinteger(_lua_State* L, _TValue o);
_LUA_API int _lua_valueisfloat(_lua_State* L, _TValue o);
_LUA_API _lua_Integer _lua_valuetointeger(_lua_State* L, _TValue o);
_LUA_API _lua_Number _lua_valuetonumber(_lua_State* L, _TValue o);
_LUA_API int _lua_valuetoboolean(_lua_State* L, _TValue o);
_LUA_API const char* _lua_valuetostring(_lua_State* L, _TValue o);
_LUA_API _lua_Float4 _lua_valuetofloat4(_lua_State* L, _TValue o);
_LUA_API void* _lua_valuetouserdata(_lua_State* L, _TValue o);

_LUA_API int _lua_asserttop(const _lua_State* L, int count);
_LUA_API _lua_Integer _lua_utointeger(_lua_State* L, int idx);
_LUA_API _lua_Number _lua_utonumber(_lua_State* L, int idx);
_LUA_API int _lua_uisnil(_lua_State* L, int idx);

/*
** internal dbg
*/

_LUA_API int _lua_toprotos(_lua_State* L, int idx);


#endif

