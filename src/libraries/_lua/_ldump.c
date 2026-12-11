/*
** $Id: ldump.c,v 2.36 2015/03/30 15:43:51 roberto Exp $
** _save precompiled Lua chunks
** See Copyright Notice in lua.h
*/

#define _ldump_c
#define _LUA_CORE

#include "_lprefix.h"


#include <stddef.h>

#include "_lua.h"

#include "_lobject.h"
#include "_lstate.h"
#include "_lundump.h"


typedef struct {
  _lua_State *L;
  _lua_Writer writer;
  void *data;
  int strip;
  int status;
} _DumpState;


/*
** All high-level dumps go through _DumpVector; you can change it to
** change the endianness of the result
*/
#define _DumpVector(v,n,D)	_DumpBlock(v,(n)*sizeof((v)[0]),D)

#define _DumpLiteral(s,D)	_DumpBlock(s, sizeof(s) - sizeof(char), D)


static void _DumpBlock (const void *b, size_t size, _DumpState *D) {
  if (D->status == 0) {
    _lua_unlock(D->L);
    D->status = (*D->writer)(D->L, b, size, D->data);
    _lua_lock(D->L);
  }
}


#define _DumpVar(x,D)		_DumpVector(&x,1,D)


static void _DumpByte (int y, _DumpState *D) {
  _lu_byte x = (_lu_byte)y;
  _DumpVar(x, D);
}


static void _DumpInt (int x, _DumpState *D) {
  _DumpVar(x, D);
}


static void _DumpNumber (_lua_Number x, _DumpState *D) {
  _DumpVar(x, D);
}


static void _DumpInteger (_lua_Integer x, _DumpState *D) {
  _DumpVar(x, D);
}


static void _DumpString (const _TString *s, _DumpState *D) {
  if (s == NULL)
    _DumpByte(0, D);
  else {
    size_t size = _tsslen(s) + 1;  /* include trailing '\0' */
    const char *str = _getstr(s);
    if (size < 0xFF)
      _DumpByte(_cast_int(size), D);
    else {
      _DumpByte(0xFF, D);
      _DumpVar(size, D);
    }
    _DumpVector(str, size - 1, D);  /* no need to _save '\0' */
  }
}


static void _DumpCode (const _Proto *f, _DumpState *D) {
  _DumpInt(f->sizecode, D);
  _DumpVector(f->code, f->sizecode, D);
}


static void _DumpFunction(const _Proto *f, _TString *psource, _DumpState *D);

static void _DumpConstants (const _Proto *f, _DumpState *D) {
  int i;
  int n = f->sizek;
  _DumpInt(n, D);
  for (i = 0; i < n; i++) {
    const _TValue *o = &f->k[i];
    _DumpByte(_ttype(o), D);
    switch (_ttype(o)) {
    case _LUA_TNIL:
      break;
    case _LUA_TBOOLEAN:
      _DumpByte(_bvalue(o), D);
      break;
    case _LUA_TNUMFLT:
      _DumpNumber(_fltvalue(o), D);
      break;
    case _LUA_TNUMINT:
      _DumpInteger(_ivalue(o), D);
      break;
    case _LUA_TSHRSTR:
    case _LUA_TLNGSTR:
      _DumpString(_tsvalue(o), D);
      break;
    default:
      _lua_assert(0);
    }
  }
}


static void _DumpProtos (const _Proto *f, _DumpState *D) {
  int i;
  int n = f->sizep;
  _DumpInt(n, D);
  for (i = 0; i < n; i++)
    _DumpFunction(f->p[i], f->source, D);
}


static void _DumpUpvalues (const _Proto *f, _DumpState *D) {
  int i, n = f->sizeupvalues;
  _DumpInt(n, D);
  for (i = 0; i < n; i++) {
    _DumpByte(f->upvalues[i].instack, D);
    _DumpByte(f->upvalues[i].idx, D);
  }
}


static void _DumpDebug (const _Proto *f, _DumpState *D) {
  int i, n;
  n = (D->strip) ? 0 : f->sizelineinfo;
  _DumpInt(n, D);
  _DumpVector(f->lineinfo, n, D);
  n = (D->strip) ? 0 : f->sizelocvars;
  _DumpInt(n, D);
  for (i = 0; i < n; i++) {
    _DumpString(f->locvars[i].varname, D);
    _DumpInt(f->locvars[i].startpc, D);
    _DumpInt(f->locvars[i].endpc, D);
  }
  n = (D->strip) ? 0 : f->sizeupvalues;
  _DumpInt(n, D);
  for (i = 0; i < n; i++)
    _DumpString(f->upvalues[i].name, D);
}


static void _DumpFunction (const _Proto *f, _TString *psource, _DumpState *D) {
  if (D->strip || f->source == psource)
    _DumpString(NULL, D);  /* no debug info or same source as its parent */
  else
    _DumpString(f->source, D);
  _DumpInt(f->linedefined, D);
  _DumpInt(f->lastlinedefined, D);
  _DumpByte(f->numparams, D);
  _DumpByte(f->is_vararg, D);
  _DumpByte(f->maxstacksize, D);
  _DumpCode(f, D);
  _DumpConstants(f, D);
  _DumpUpvalues(f, D);
  _DumpProtos(f, D);
  _DumpDebug(f, D);
}


static void _DumpHeader (_DumpState *D) {
  _DumpLiteral(_LUA_SIGNATURE, D);
  _DumpByte(_LUAC_VERSION, D);
  _DumpByte(_LUAC_FORMAT, D);
  _DumpLiteral(_LUAC_DATA, D);
  _DumpByte(sizeof(int), D);
  _DumpByte(sizeof(size_t), D);
  _DumpByte(sizeof(_Instruction), D);
  _DumpByte(sizeof(_lua_Integer), D);
  _DumpByte(sizeof(_lua_Number), D);
  _DumpInteger(_LUAC_INT, D);
  _DumpNumber(_LUAC_NUM, D);
}


/*
** dump Lua function as precompiled chunk
*/
int _luaU_dump(_lua_State *L, const _Proto *f, _lua_Writer w, void *data,
              int strip) {
  _DumpState D;
  D.L = L;
  D.writer = w;
  D.data = data;
  D.strip = strip;
  D.status = 0;
  _DumpHeader(&D);
  _DumpByte(f->sizeupvalues, &D);
  _DumpFunction(f, NULL, &D);
  return D.status;
}

