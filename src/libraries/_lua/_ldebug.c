/*
** $Id: ldebug.c,v 2.115 2015/05/22 17:45:56 roberto Exp $
** Debug Interface
** See Copyright Notice in lua.h
*/

#define _ldebug_c
#define _LUA_CORE

#include "_lprefix.h"


#include <stdarg.h>
#include <stddef.h>
#include <string.h>

#include "_lua.h"

#include "_lapi.h"
#include "_lcode.h"
#include "_ldebug.h"
#include "_ldo.h"
#include "_lfunc.h"
#include "_lobject.h"
#include "_lopcodes.h"
#include "_lstate.h"
#include "_lstring.h"
#include "_ltable.h"
#include "_ltm.h"
#include "_lvm.h"



#define _noLuaClosure(f)		((f) == NULL || (f)->c.tt == _LUA_TCCL)


/* Active Lua function (given call info) */
#define _ci_func(ci)		(_clLvalue((ci)->func))


static const char *_getfuncname (_lua_State *L, _CallInfo *ci, const char **name);


static int _currentpc (_CallInfo *ci) {
  _lua_assert(_isLua(ci));
  return _pcRel(ci->_u.l.savedpc, _ci_func(ci)->p);
}


static int _currentline (_CallInfo *ci) {
  return _getfuncline(_ci_func(ci)->p, _currentpc(ci));
}


/*
** If function yielded, its 'func' can be in the 'extra' _field. The
** _next function restores 'func' to its correct value for debugging
** purposes. (It exchanges 'func' and 'extra'; so, when called again,
** after debugging, it also "re-restores" ** 'func' to its altered value.
*/
static void _swapextra (_lua_State *L) {
  if (L->status == _LUA_YIELD) {
    _CallInfo *ci = L->ci;  /* get function that yielded */
    _StkId temp = ci->func;  /* exchange its 'func' and 'extra' values */
    ci->func = _restorestack(L, ci->extra);
    ci->extra = _savestack(L, temp);
  }
}


/*
** this function can be called asynchronous (e.g. during a signal)
*/
_LUA_API void _lua_sethook (_lua_State *L, _lua_Hook func, int _mask, int count) {
  if (func == NULL || _mask == 0) {  /* turn off hooks? */
    _mask = 0;
    func = NULL;
  }
  if (_isLua(L->ci))
    L->oldpc = L->ci->_u.l.savedpc;
  L->hook = func;
  L->basehookcount = count;
  _resethookcount(L);
  L->hookmask = _cast_byte(_mask);
}


_LUA_API _lua_Hook _lua_gethook (_lua_State *L) {
  return L->hook;
}


_LUA_API int _lua_gethookmask (_lua_State *L) {
  return L->hookmask;
}


_LUA_API int _lua_gethookcount (_lua_State *L) {
  return L->basehookcount;
}


_LUA_API int _lua_getstack (_lua_State *L, int level, _lua_Debug *ar) {
  int status;
  _CallInfo *ci;
  if (level < 0) return 0;  /* invalid (negative) level */
  _lua_lock(L);
  for (ci = L->ci; level > 0 && ci != &L->base_ci; ci = ci->previous)
    level--;
  if (level == 0 && ci != &L->base_ci) {  /* level found? */
    status = 1;
    ar->i_ci = ci;
  }
  else status = 0;  /* no such level */
  _lua_unlock(L);
  return status;
}


static const char *_upvalname (_Proto *p, int uv) {
  _TString *s = _check_exp(uv < p->sizeupvalues, p->upvalues[uv].name);
  if (s == NULL) return "?";
  else return _getstr(s);
}


static const char *_findvararg (_CallInfo *ci, int n, _StkId *pos) {
  int nparams = _clLvalue(ci->func)->p->numparams;
  if (n >= _cast_int(ci->_u.l.base - ci->func) - nparams)
    return NULL;  /* no such vararg */
  else {
    *pos = ci->func + nparams + n;
    return "(*vararg)";  /* generic name for any vararg */
  }
}


static const char *_findlocal (_lua_State *L, _CallInfo *ci, int n,
                              _StkId *pos) {
  const char *name = NULL;
  _StkId base;
  if (_isLua(ci)) {
    if (n < 0)  /* access to vararg values? */
      return _findvararg(ci, -n, pos);
    else {
      base = ci->_u.l.base;
      name = _luaF_getlocalname(_ci_func(ci)->p, n, _currentpc(ci));
    }
  }
  else
    base = ci->func + 1;
  if (name == NULL) {  /* no 'standard' name? */
    _StkId limit = (ci == L->ci) ? L->top : ci->_next->func;
    if (limit - base >= n && n > 0)  /* is 'n' inside 'ci' stack? */
      name = "(*temporary)";  /* generic name for any valid slot */
    else
      return NULL;  /* no name */
  }
  *pos = base + (n - 1);
  return name;
}


_LUA_API const char *_lua_getlocal (_lua_State *L, const _lua_Debug *ar, int n) {
  const char *name;
  _lua_lock(L);
  _swapextra(L);
  if (ar == NULL) {  /* information about non-active function? */
    if (!_isLfunction(L->top - 1))  /* not a Lua function? */
      name = NULL;
    else  /* consider live variables at function start (parameters) */
      name = _luaF_getlocalname(_clLvalue(L->top - 1)->p, n, 0);
  }
  else {  /* active function; get information through 'ar' */
    _StkId pos = NULL;  /* to avoid warnings */
    name = _findlocal(L, ar->i_ci, n, &pos);
    if (name) {
      _setobj2s(L, L->top, pos);
      _api_incr_top(L);
    }
  }
  _swapextra(L);
  _lua_unlock(L);
  return name;
}


_LUA_API const char *_lua_setlocal (_lua_State *L, const _lua_Debug *ar, int n) {
  _StkId pos = NULL;  /* to avoid warnings */
  const char *name;
  _lua_lock(L);
  _swapextra(L);
  name = _findlocal(L, ar->i_ci, n, &pos);
  if (name) {
    _setobjs2s(L, pos, L->top - 1);
    L->top--;  /* pop value */
  }
  _swapextra(L);
  _lua_unlock(L);
  return name;
}


static void _funcinfo (_lua_Debug *ar, _Closure *cl) {
  if (_noLuaClosure(cl)) {
    ar->source = "=[C]";
    ar->linedefined = -1;
    ar->lastlinedefined = -1;
    ar->what = "C";
  }
  else {
    _Proto *p = cl->l.p;
    ar->source = p->source ? _getstr(p->source) : "=?";
    ar->linedefined = p->linedefined;
    ar->lastlinedefined = p->lastlinedefined;
    ar->what = (ar->linedefined == 0) ? "main" : "Lua";
  }
  _luaO_chunkid(ar->short_src, ar->source, _LUA_IDSIZE);
}


static void _collectvalidlines (_lua_State *L, _Closure *f) {
  if (_noLuaClosure(f)) {
    _setnilvalue(L->top);
    _api_incr_top(L);
  }
  else {
    int i;
    _TValue v;
    int *lineinfo = f->l.p->lineinfo;
    _Table *t = _luaH_new(L);  /* new table to store active lines */
    _sethvalue(L, L->top, t);  /* push it on stack */
    _api_incr_top(L);
    _setbvalue(&v, 1);  /* boolean 'true' to be the value of all indices */
    for (i = 0; i < f->l.p->sizelineinfo; i++)  /* for all lines with code */
      _luaH_setint(L, t, lineinfo[i], &v);  /* table[line] = true */
  }
}


static int _auxgetinfo (_lua_State *L, const char *what, _lua_Debug *ar,
                       _Closure *f, _CallInfo *ci) {
  int status = 1;
  for (; *what; what++) {
    switch (*what) {
      case 'S': {
        _funcinfo(ar, f);
        break;
      }
      case 'l': {
        ar->currentline = (ci && _isLua(ci)) ? _currentline(ci) : -1;
        break;
      }
      case 'u': {
        ar->nups = (f == NULL) ? 0 : f->c.nupvalues;
        if (_noLuaClosure(f)) {
          ar->isvararg = 1;
          ar->nparams = 0;
        }
        else {
          ar->isvararg = f->l.p->is_vararg;
          ar->nparams = f->l.p->numparams;
        }
        break;
      }
      case 't': {
        ar->istailcall = (ci) ? ci->callstatus & _CIST_TAIL : 0;
        break;
      }
      case 'n': {
        /* calling function is a known Lua function? */
        if (ci && !(ci->callstatus & _CIST_TAIL) && _isLua(ci->previous))
          ar->namewhat = _getfuncname(L, ci->previous, &ar->name);
        else
          ar->namewhat = NULL;
        if (ar->namewhat == NULL) {
          ar->namewhat = "";  /* not found */
          ar->name = NULL;
        }
        break;
      }
      case 'L':
      case 'f':  /* handled by _lua_getinfo */
        break;
      default: status = 0;  /* invalid option */
    }
  }
  return status;
}


_LUA_API int _lua_getinfo (_lua_State *L, const char *what, _lua_Debug *ar) {
  int status;
  _Closure *cl;
  _CallInfo *ci;
  _StkId func;
  _lua_lock(L);
  _swapextra(L);
  if (*what == '>') {
    ci = NULL;
    func = L->top - 1;
    _api_check(L, _ttisfunction(func), "function expected");
    what++;  /* skip the '>' */
    L->top--;  /* pop function */
  }
  else {
    ci = ar->i_ci;
    func = ci->func;
    _lua_assert(_ttisfunction(ci->func));
  }
  cl = _ttisclosure(func) ? _clvalue(func) : NULL;
  status = _auxgetinfo(L, what, ar, cl, ci);
  if (strchr(what, 'f')) {
    _setobjs2s(L, L->top, func);
    _api_incr_top(L);
  }
  _swapextra(L);  /* correct before option 'L', which can raise a mem. _error */
  if (strchr(what, 'L'))
    _collectvalidlines(L, cl);
  _lua_unlock(L);
  return status;
}


/*
** {======================================================
** Symbolic Execution
** =======================================================
*/

static const char *_getobjname (_Proto *p, int lastpc, int reg,
                               const char **name);


/*
** find a "name" for the RK value 'c'
*/
static void _kname (_Proto *p, int pc, int c, const char **name) {
  if (_ISK(c)) {  /* is 'c' a constant? */
    _TValue *kvalue = &p->k[_INDEXK(c)];
    if (_ttisstring(kvalue)) {  /* literal constant? */
      *name = _svalue(kvalue);  /* it is its own name */
      return;
    }
    /* else no reasonable name found */
  }
  else {  /* 'c' is a register */
    const char *what = _getobjname(p, pc, c, name); /* search for 'c' */
    if (what && *what == 'c') {  /* found a constant name? */
      return;  /* 'name' already filled */
    }
    /* else no reasonable name found */
  }
  *name = "?";  /* no reasonable name found */
}


static int _filterpc (int pc, int jmptarget) {
  if (pc < jmptarget)  /* is code conditional (inside a jump)? */
    return -1;  /* _cannot know who sets that register */
  else return pc;  /* current position sets that register */
}


/*
** try to find last instruction before 'lastpc' that modified register 'reg'
*/
static int _findsetreg (_Proto *p, int lastpc, int reg) {
  int pc;
  int setreg = -1;  /* keep last instruction that changed 'reg' */
  int jmptarget = 0;  /* any code before this address is conditional */
  for (pc = 0; pc < lastpc; pc++) {
    _Instruction i = p->code[pc];
    _OpCode op = _GET_OPCODE(i);
    int a = _GETARG_A(i);
    switch (op) {
      case OP_LOADNIL: {
        int b = _GETARG_B(i);
        if (a <= reg && reg <= a + b)  /* set registers from 'a' to 'a+b' */
          setreg = _filterpc(pc, jmptarget);
        break;
      }
      case OP_TFORCALL: {
        if (reg >= a + 2)  /* affect all regs above its base */
          setreg = _filterpc(pc, jmptarget);
        break;
      }
      case OP_CALL:
      case OP_TAILCALL: {
        if (reg >= a)  /* affect all registers above base */
          setreg = _filterpc(pc, jmptarget);
        break;
      }
      case OP_JMP: {
        int b = _GETARG_sBx(i);
        int dest = pc + 1 + b;
        /* jump is forward and do not skip 'lastpc'? */
        if (pc < dest && dest <= lastpc) {
          if (dest > jmptarget)
            jmptarget = dest;  /* update 'jmptarget' */
        }
        break;
      }
      default:
        if (_testAMode(op) && reg == a)  /* any instruction that set A */
          setreg = _filterpc(pc, jmptarget);
        break;
    }
  }
  return setreg;
}


static const char *_getobjname (_Proto *p, int lastpc, int reg,
                               const char **name) {
  int pc;
  *name = _luaF_getlocalname(p, reg + 1, lastpc);
  if (*name)  /* is a local? */
    return "local";
  /* else try symbolic execution */
  pc = _findsetreg(p, lastpc, reg);
  if (pc != -1) {  /* could find instruction? */
    _Instruction i = p->code[pc];
    _OpCode op = _GET_OPCODE(i);
    switch (op) {
      case OP_MOVE: {
        int b = _GETARG_B(i);  /* move from 'b' to 'a' */
        if (b < _GETARG_A(i))
          return _getobjname(p, pc, b, name);  /* get name for 'b' */
        break;
      }
      case OP_GETTABUP:
      case OP_GETTABLE: {
        int k = _GETARG_C(i);  /* key index */
        int t = _GETARG_B(i);  /* table index */
        const char *vn = (op == OP_GETTABLE)  /* name of indexed variable */
                         ? _luaF_getlocalname(p, t + 1, pc)
                         : _upvalname(p, t);
        _kname(p, pc, k, name);
        return (vn && strcmp(vn, _LUA_ENV) == 0) ? "global" : "_field";
      }
      case OP_GETUPVAL: {
        *name = _upvalname(p, _GETARG_B(i));
        return "upvalue";
      }
      case OP_LOADK:
      case OP_LOADKPATH:
      case OP_LOADKX: {
        int b = (op == OP_LOADK) ? _GETARG_Bx(i)
                                 : _GETARG_Ax(p->code[pc + 1]);
        if (_ttisstring(&p->k[b])) {
          *name = _svalue(&p->k[b]);
          return "constant";
        }
        break;
      }
      case OP_SELF: {
        int k = _GETARG_C(i);  /* key index */
        _kname(p, pc, k, name);
        return "method";
      }
      default: break;  /* go through to return NULL */
    }
  }
  return NULL;  /* could not find reasonable name */
}


static const char *_getfuncname (_lua_State *L, _CallInfo *ci, const char **name) {
  _TMS tm = (_TMS)0;  /* to avoid warnings */
  _Proto *p = _ci_func(ci)->p;  /* calling function */
  int pc = _currentpc(ci);  /* calling instruction index */
  _Instruction i = p->code[pc];  /* calling instruction */
  if (ci->callstatus & _CIST_HOOKED) {  /* was it called inside a hook? */
    *name = "?";
    return "hook";
  }
  switch (_GET_OPCODE(i)) {
    case OP_CALL:
    case OP_TAILCALL:  /* get function name */
      return _getobjname(p, pc, _GETARG_A(i), name);
    case OP_TFORCALL: {  /* for iterator */
      *name = "for iterator";
       return "for iterator";
    }
    /* all other instructions can call only through metamethods */
    case OP_SELF: case OP_GETTABUP: case OP_GETTABLE:
      tm = _TM_INDEX;
      break;
    case OP_SETTABUP: case OP_SETTABLE:
      tm = _TM_NEWINDEX;
      break;
    case OP_ADD: case OP_SUB: case OP_MUL: case OP_MOD:
    case OP_POW: case OP_DIV: case OP_IDIV: case OP_BAND:
    case OP_BOR: case OP_BXOR: case OP_SHL: case OP_SHR: {
      int offset = _cast_int(_GET_OPCODE(i)) - _cast_int(OP_ADD);  /* ORDER OP */
      tm = _cast(_TMS, offset + _cast_int(_TM_ADD));  /* ORDER TM */
      break;
    }
    case OP_UNM: tm = _TM_UNM; break;
    case OP_BNOT: tm = _TM_BNOT; break;
    case OP_LEN: tm = _TM_LEN; break;
    case OP_CONCAT: tm = _TM_CONCAT; break;
    case OP_EQ: tm = _TM_EQ; break;
    case OP_LT: tm = _TM_LT; break;
    case OP_LE: tm = _TM_LE; break;
    default: _lua_assert(0);  /* other instructions _cannot call a function */
  }
  *name = _getstr(_G(L)->tmname[tm]);
  return "metamethod";
}

/* }====================================================== */



/*
** The subtraction of two potentially unrelated pointers is
** not ISO C, but it should not crash a program; the subsequent
** checks are ISO C and ensure a correct result.
*/
static int _isinstack (_CallInfo *ci, const _TValue *o) {
  ptrdiff_t i = o - ci->_u.l.base;
  return (0 <= i && i < (ci->top - ci->_u.l.base) && ci->_u.l.base + i == o);
}


/*
** Checks whether value 'o' came from an upvalue. (That can only happen
** with instructions OP_GETTABUP/OP_SETTABUP, which operate directly on
** upvalues.)
*/
static const char *_getupvalname (_CallInfo *ci, const _TValue *o,
                                 const char **name) {
  _LClosure *c = _ci_func(ci);
  int i;
  for (i = 0; i < c->nupvalues; i++) {
    if (c->upvals[i]->v == o) {
      *name = _upvalname(c->p, i);
      return "upvalue";
    }
  }
  return NULL;
}


static const char *_varinfo (_lua_State *L, const _TValue *o) {
  const char *name = NULL;  /* to avoid warnings */
  _CallInfo *ci = L->ci;
  const char *kind = NULL;
  if (_isLua(ci)) {
    kind = _getupvalname(ci, o, &name);  /* _check whether 'o' is an upvalue */
    if (!kind && _isinstack(ci, o))  /* no? try a register */
      kind = _getobjname(_ci_func(ci)->p, _currentpc(ci),
                        _cast_int(o - ci->_u.l.base), &name);
  }
  return (kind) ? _luaO_pushfstring(L, " (%s '%s')", kind, name) : "";
}


_l_noret _luaG_typeerror (_lua_State *L, const _TValue *o, const char *op) {
  const char *t = _objtypename(o);
  _luaG_runerror(L, "attempt to %s a %s value%s", op, t, _varinfo(L, o));
}


_l_noret _luaG_concaterror (_lua_State *L, const _TValue *p1, const _TValue *p2) {
  if (_ttisstring(p1) || _cvt2str(p1)) p1 = p2;
  _luaG_typeerror(L, p1, "concatenate");
}


_l_noret _luaG_opinterror (_lua_State *L, const _TValue *p1,
                         const _TValue *p2, const char *msg) {
  _lua_Number temp;
  if (!_tonumber(p1, &temp))  /* first operand is wrong? */
    p2 = p1;  /* now second is wrong */
  _luaG_typeerror(L, p2, msg);
}


/*
** Error when both values are convertible to numbers, but not to integers
*/
_l_noret _luaG_tointerror (_lua_State *L, const _TValue *p1, const _TValue *p2) {
  _lua_Integer temp;
  if (!_tointeger(p1, &temp))
    p2 = p1;
  _luaG_runerror(L, "number%s has no integer representation", _varinfo(L, p2));
}


_l_noret _luaG_ordererror (_lua_State *L, const _TValue *p1, const _TValue *p2) {
  const char *t1 = _objtypename(p1);
  const char *t2 = _objtypename(p2);
  if (t1 == t2)
    _luaG_runerror(L, "attempt to compare two %s values", t1);
  else
    _luaG_runerror(L, "attempt to compare %s with %s", t1, t2);
}


/* add src:line information to 'msg' */
const char *_luaG_addinfo (_lua_State *L, const char *msg, _TString *src,
                                        int line) {
  char buff[_LUA_IDSIZE];
  if (src)
    _luaO_chunkid(buff, _getstr(src), _LUA_IDSIZE);
  else {  /* no source available; use "?" instead */
    buff[0] = '?'; buff[1] = '\0';
  }
  return _luaO_pushfstring(L, "%s:%d: %s", buff, line, msg);
}


_l_noret _luaG_errormsg (_lua_State *L) {
  if (L->errfunc != 0) {  /* is there an _error handling function? */
    _StkId errfunc = _restorestack(L, L->errfunc);
    _setobjs2s(L, L->top, L->top - 1);  /* move argument */
    _setobjs2s(L, L->top - 1, errfunc);  /* push function */
    L->top++;  /* assume _EXTRA_STACK */
    _luaD_call(L, L->top - 2, 1, 0);  /* call it */
  }
  _luaD_throw(L, _LUA_ERRRUN);
}


_l_noret _luaG_runerror (_lua_State *L, const char *fmt, ...) {
  _CallInfo *ci = L->ci;
  const char *msg;
  va_list argp;
  va_start(argp, fmt);
  msg = _luaO_pushvfstring(L, fmt, argp);  /* format message */
  va_end(argp);
  if (_isLua(ci))  /* if Lua function, add source:line information */
    _luaG_addinfo(L, msg, _ci_func(ci)->p->source, _currentline(ci));
  _luaG_errormsg(L);
}


void _luaG_traceexec (_lua_State *L) {
  _CallInfo *ci = L->ci;
  _lu_byte _mask = L->hookmask;
  int counthook = ((_mask & _LUA_MASKCOUNT) && L->hookcount == 0);
  if (counthook)
    _resethookcount(L);  /* reset count */
  if (ci->callstatus & _CIST_HOOKYIELD) {  /* called hook last time? */
    ci->callstatus &= ~_CIST_HOOKYIELD;  /* erase mark */
    return;  /* do not call hook again (VM yielded, so it did not move) */
  }
  if (counthook)
    _luaD_hook(L, _LUA_HOOKCOUNT, -1);  /* call count hook */
  if (_mask & _LUA_MASKLINE) {
    _Proto *p = _ci_func(ci)->p;
    int npc = _pcRel(ci->_u.l.savedpc, p);
    int newline = _getfuncline(p, npc);
    if (npc == 0 ||  /* call linehook when enter a new function, */
        ci->_u.l.savedpc <= L->oldpc ||  /* when jump back (loop), or when */
        newline != _getfuncline(p, _pcRel(L->oldpc, p)))  /* enter a new line */
      _luaD_hook(L, _LUA_HOOKLINE, newline);  /* call line hook */
  }
  L->oldpc = ci->_u.l.savedpc;
  if (L->status == _LUA_YIELD) {  /* did hook yield? */
    if (counthook)
      L->hookcount = 1;  /* undo decrement to zero */
    ci->_u.l.savedpc--;  /* undo increment (_resume will increment it again) */
    ci->callstatus |= _CIST_HOOKYIELD;  /* mark that it yielded */
    ci->func = L->top - 1;  /* protect stack below results */
    _luaD_throw(L, _LUA_YIELD);
  }
}

