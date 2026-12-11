/*
** $Id: lundump.c,v 2.41 2014/11/02 19:19:04 roberto Exp $
** load precompiled Lua chunks
** See Copyright Notice in lua.h
*/

#define _lundump_c
#define _LUA_CORE

#include "_lprefix.h"


#include <string.h>

#include "_lua.h"

#include "_ldebug.h"
#include "_ldo.h"
#include "_lfunc.h"
#include "_lmem.h"
#include "_lobject.h"
#include "_lstring.h"
#include "_lundump.h"
#include "_lzio.h"


#if !defined(_luai_verifycode)
#define _luai_verifycode(L,b,f)  /* empty */
#endif


typedef struct {
  _lua_State *L;
  _ZIO *Z;
  _Mbuffer *b;
  const char *name;
} _LoadState;


static _l_noret _error(_LoadState *_S, const char *why) {
  _luaO_pushfstring(_S->L, "%s: %s precompiled chunk", _S->name, why);
  _luaD_throw(_S->L, _LUA_ERRSYNTAX);
}


/*
** All high-level loads go through _LoadVector; you can change it to
** adapt to the endianness of the input
*/
#define _LoadVector(_S,b,n)	_LoadBlock(_S,b,(n)*sizeof((b)[0]))

static void _LoadBlock (_LoadState *_S, void *b, size_t size) {
  if (_luaZ_read(_S->Z, b, size) != 0)
    _error(_S, "truncated");
}


#define _LoadVar(_S,x)		_LoadVector(_S,&x,1)


static _lu_byte _LoadByte (_LoadState *_S) {
  _lu_byte x;
  _LoadVar(_S, x);
  return x;
}


static int _LoadInt (_LoadState *_S) {
  int x;
  _LoadVar(_S, x);
  return x;
}


static _lua_Number _LoadNumber (_LoadState *_S) {
  _lua_Number x;
  _LoadVar(_S, x);
  return x;
}


static _lua_Integer _LoadInteger (_LoadState *_S) {
  _lua_Integer x;
  _LoadVar(_S, x);
  return x;
}


static _TString *_LoadString (_LoadState *_S) {
  size_t size = _LoadByte(_S);
  if (size == 0xFF)
    _LoadVar(_S, size);
  if (size == 0)
    return NULL;
  else {
    char *s = _luaZ_openspace(_S->L, _S->b, --size);
    _LoadVector(_S, s, size);
    return _luaS_newlstr(_S->L, s, size);
  }
}


static void _LoadCode (_LoadState *_S, _Proto *f) {
  int n = _LoadInt(_S);
  f->code = _luaM_newvector(_S->L, n, _Instruction);
  f->sizecode = n;
  _LoadVector(_S, f->code, n);
}


static void _LoadFunction(_LoadState *_S, _Proto *f, _TString *psource);


static void _LoadConstants (_LoadState *_S, _Proto *f) {
  int i;
  int n = _LoadInt(_S);
  f->k = _luaM_newvector(_S->L, n, _TValue);
  f->sizek = n;
  for (i = 0; i < n; i++)
    _setnilvalue(&f->k[i]);
  for (i = 0; i < n; i++) {
    _TValue *o = &f->k[i];
    int t = _LoadByte(_S);
    switch (t) {
    case _LUA_TNIL:
      _setnilvalue(o);
      break;
    case _LUA_TBOOLEAN:
      _setbvalue(o, _LoadByte(_S));
      break;
    case _LUA_TNUMFLT:
      _setfltvalue(o, _LoadNumber(_S));
      break;
    case _LUA_TNUMINT:
      _setivalue(o, _LoadInteger(_S));
      break;
    case _LUA_TSHRSTR:
    case _LUA_TLNGSTR:
      _setsvalue2n(_S->L, o, _LoadString(_S));
      break;
    default:
      _lua_assert(0);
    }
  }
}


static void _LoadProtos (_LoadState *_S, _Proto *f) {
  int i;
  int n = _LoadInt(_S);
  f->p = _luaM_newvector(_S->L, n, _Proto *);
  f->sizep = n;
  for (i = 0; i < n; i++)
    f->p[i] = NULL;
  for (i = 0; i < n; i++) {
    f->p[i] = _luaF_newproto(_S->L);
    _LoadFunction(_S, f->p[i], f->source);
  }
}


static void _LoadUpvalues (_LoadState *_S, _Proto *f) {
  int i, n;
  n = _LoadInt(_S);
  f->upvalues = _luaM_newvector(_S->L, n, _Upvaldesc);
  f->sizeupvalues = n;
  for (i = 0; i < n; i++)
    f->upvalues[i].name = NULL;
  for (i = 0; i < n; i++) {
    f->upvalues[i].instack = _LoadByte(_S);
    f->upvalues[i].idx = _LoadByte(_S);
  }
}


static void _LoadDebug (_LoadState *_S, _Proto *f) {
  int i, n;
  n = _LoadInt(_S);
  f->lineinfo = _luaM_newvector(_S->L, n, int);
  f->sizelineinfo = n;
  _LoadVector(_S, f->lineinfo, n);
  n = _LoadInt(_S);
  f->locvars = _luaM_newvector(_S->L, n, _LocVar);
  f->sizelocvars = n;
  for (i = 0; i < n; i++)
    f->locvars[i].varname = NULL;
  for (i = 0; i < n; i++) {
    f->locvars[i].varname = _LoadString(_S);
    f->locvars[i].startpc = _LoadInt(_S);
    f->locvars[i].endpc = _LoadInt(_S);
  }
  n = _LoadInt(_S);
  for (i = 0; i < n; i++)
    f->upvalues[i].name = _LoadString(_S);
}


static void _LoadFunction (_LoadState *_S, _Proto *f, _TString *psource) {
  f->source = _LoadString(_S);
  if (f->source == NULL)  /* no source in dump? */
    f->source = psource;  /* reuse parent's source */
  f->linedefined = _LoadInt(_S);
  f->lastlinedefined = _LoadInt(_S);
  f->numparams = _LoadByte(_S);
  f->is_vararg = _LoadByte(_S);
  f->maxstacksize = _LoadByte(_S);
  _LoadCode(_S, f);
  _LoadConstants(_S, f);
  _LoadUpvalues(_S, f);
  _LoadProtos(_S, f);
  _LoadDebug(_S, f);
}


static void _checkliteral (_LoadState *_S, const char *s, const char *msg) {
  char buff[sizeof(_LUA_SIGNATURE) + sizeof(_LUAC_DATA)]; /* larger than both */
  size_t len = strlen(s);
  _LoadVector(_S, buff, len);
  if (memcmp(s, buff, len) != 0)
    _error(_S, msg);
}


static void _fchecksize (_LoadState *_S, size_t size, const char *tname) {
  if (_LoadByte(_S) != size)
    _error(_S, _luaO_pushfstring(_S->L, "%s size mismatch in", tname));
}


#define _checksize(_S,t)	_fchecksize(_S,sizeof(t),#t)

static void _checkHeader (_LoadState *_S) {
  _checkliteral(_S, _LUA_SIGNATURE + 1, "not a");  /* 1st char already checked */
  if (_LoadByte(_S) != _LUAC_VERSION)
    _error(_S, "version mismatch in");
  if (_LoadByte(_S) != _LUAC_FORMAT)
    _error(_S, "format mismatch in");
  _checkliteral(_S, _LUAC_DATA, "corrupted");
  _checksize(_S, int);
  _checksize(_S, size_t);
  _checksize(_S, _Instruction);
  _checksize(_S, _lua_Integer);
  _checksize(_S, _lua_Number);
  if (_LoadInteger(_S) != _LUAC_INT)
    _error(_S, "endianness mismatch in");
  if (_LoadNumber(_S) != _LUAC_NUM)
    _error(_S, "float format mismatch in");
}


/*
** load precompiled chunk
*/
_LClosure *_luaU_undump(_lua_State *L, _ZIO *Z, _Mbuffer *buff,
                      const char *name) {
  _LoadState _S;
  _LClosure *cl;
  if (*name == '@' || *name == '=')
    _S.name = name + 1;
  else if (*name == _LUA_SIGNATURE[0])
    _S.name = "binary string";
  else
    _S.name = name;
  _S.L = L;
  _S.Z = Z;
  _S.b = buff;
  _checkHeader(&_S);
  cl = _luaF_newLclosure(L, _LoadByte(&_S));
  _setclLvalue(L, L->top, cl);
  _incr_top(L);
  cl->p = _luaF_newproto(L);
  _LoadFunction(&_S, cl->p, NULL);
  _lua_assert(cl->nupvalues == cl->p->sizeupvalues);
  _luai_verifycode(L, buff, cl->p);
  return cl;
}

