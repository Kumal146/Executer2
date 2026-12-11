/*
** $Id: lcode.c,v 2.101 2015/04/29 18:24:11 roberto Exp $
** Code generator for Lua
** See Copyright Notice in lua.h
*/

#define _lcode_c
#define _LUA_CORE

#include "_lprefix.h"


#include <math.h>
#include <stdlib.h>

#include "_lua.h"

#include "_lcode.h"
#include "_ldebug.h"
#include "_ldo.h"
#include "_lgc.h"
#include "_llex.h"
#include "_lmem.h"
#include "_lobject.h"
#include "_lopcodes.h"
#include "_lparser.h"
#include "_lstring.h"
#include "_ltable.h"
#include "_lvm.h"


/* Maximum number of registers in a Lua function (must fit in 8 bits) */
#define _MAXREGS		255


#define _hasjumps(e)	((e)->t != (e)->f)


static int _tonumeral(_expdesc *e, _TValue *v) {
  if (e->t != _NO_JUMP || e->f != _NO_JUMP)
    return 0;  /* not a numeral */
  switch (e->k) {
    case VKINT:
      if (v) _setivalue(v, e->_u.ival);
      return 1;
    case VKFLT:
      if (v) _setfltvalue(v, e->_u.nval);
      return 1;
    default: return 0;
  }
}


void _luaK_nil (_FuncState *fs, int from, int n) {
  _Instruction *previous;
  int l = from + n - 1;  /* last register to set nil */
  if (fs->pc > fs->lasttarget) {  /* no jumps to current position? */
    previous = &fs->f->code[fs->pc-1];
    if (_GET_OPCODE(*previous) == OP_LOADNIL) {
      int pfrom = _GETARG_A(*previous);
      int pl = pfrom + _GETARG_B(*previous);
      if ((pfrom <= from && from <= pl + 1) ||
          (from <= pfrom && pfrom <= l + 1)) {  /* can connect both? */
        if (pfrom < from) from = pfrom;  /* from = min(from, pfrom) */
        if (pl > l) l = pl;  /* l = max(l, pl) */
        _SETARG_A(*previous, from);
        _SETARG_B(*previous, l - from);
        return;
      }
    }  /* else go through */
  }
  _luaK_codeABC(fs, OP_LOADNIL, from, n - 1, 0);  /* else no optimization */
}


int _luaK_jump (_FuncState *fs) {
  int jpc = fs->jpc;  /* _save list of jumps to here */
  int j;
  fs->jpc = _NO_JUMP;
  j = _luaK_codeAsBx(fs, OP_JMP, 0, _NO_JUMP);
  _luaK_concat(fs, &j, jpc);  /* keep them on hold */
  return j;
}


void _luaK_ret (_FuncState *fs, int first, int nret) {
  _luaK_codeABC(fs, OP_RETURN, first, nret+1, 0);
}


static int _condjump (_FuncState *fs, _OpCode op, int A, int B, int C) {
  _luaK_codeABC(fs, op, A, B, C);
  return _luaK_jump(fs);
}


static void _fixjump (_FuncState *fs, int pc, int dest) {
  _Instruction *jmp = &fs->f->code[pc];
  int offset = dest-(pc+1);
  _lua_assert(dest != _NO_JUMP);
  if (abs(offset) > _MAXARG_sBx)
    _luaX_syntaxerror(fs->ls, "control structure too long");
  _SETARG_sBx(*jmp, offset);
}


/*
** returns current 'pc' and marks it as a jump target (to avoid wrong
** optimizations with consecutive instructions not in the same basic _block).
*/
int _luaK_getlabel (_FuncState *fs) {
  fs->lasttarget = fs->pc;
  return fs->pc;
}


static int _getjump (_FuncState *fs, int pc) {
  int offset = _GETARG_sBx(fs->f->code[pc]);
  if (offset == _NO_JUMP)  /* point to itself represents end of list */
    return _NO_JUMP;  /* end of list */
  else
    return (pc+1)+offset;  /* turn offset into absolute position */
}


static _Instruction *_getjumpcontrol (_FuncState *fs, int pc) {
  _Instruction *pi = &fs->f->code[pc];
  if (pc >= 1 && _testTMode(_GET_OPCODE(*(pi-1))))
    return pi-1;
  else
    return pi;
}


/*
** _check whether list has any jump that do not produce a value
** (or produce an inverted value)
*/
static int _need_value (_FuncState *fs, int list) {
  for (; list != _NO_JUMP; list = _getjump(fs, list)) {
    _Instruction i = *_getjumpcontrol(fs, list);
    if (_GET_OPCODE(i) != OP_TESTSET) return 1;
  }
  return 0;  /* not found */
}


static int _patchtestreg (_FuncState *fs, int node, int reg) {
  _Instruction *i = _getjumpcontrol(fs, node);
  if (_GET_OPCODE(*i) != OP_TESTSET)
    return 0;  /* _cannot patch other instructions */
  if (reg != _NO_REG && reg != _GETARG_B(*i))
    _SETARG_A(*i, reg);
  else  /* no register to put value or register already has the value */
    *i = _CREATE_ABC(OP_TEST, _GETARG_B(*i), 0, _GETARG_C(*i));

  return 1;
}


static void _removevalues (_FuncState *fs, int list) {
  for (; list != _NO_JUMP; list = _getjump(fs, list))
      _patchtestreg(fs, list, _NO_REG);
}


static void _patchlistaux (_FuncState *fs, int list, int vtarget, int reg,
                          int dtarget) {
  while (list != _NO_JUMP) {
    int _next = _getjump(fs, list);
    if (_patchtestreg(fs, list, reg))
      _fixjump(fs, list, vtarget);
    else
      _fixjump(fs, list, dtarget);  /* jump to default target */
    list = _next;
  }
}


static void _dischargejpc (_FuncState *fs) {
  _patchlistaux(fs, fs->jpc, fs->pc, _NO_REG, fs->pc);
  fs->jpc = _NO_JUMP;
}


void _luaK_patchlist (_FuncState *fs, int list, int target) {
  if (target == fs->pc)
    _luaK_patchtohere(fs, list);
  else {
    _lua_assert(target < fs->pc);
    _patchlistaux(fs, list, target, _NO_REG, target);
  }
}


void _luaK_patchclose (_FuncState *fs, int list, int level) {
  level++;  /* argument is +1 to reserve 0 as non-op */
  while (list != _NO_JUMP) {
    int _next = _getjump(fs, list);
    _lua_assert(_GET_OPCODE(fs->f->code[list]) == OP_JMP &&
                (_GETARG_A(fs->f->code[list]) == 0 ||
                 _GETARG_A(fs->f->code[list]) >= level));
    _SETARG_A(fs->f->code[list], level);
    list = _next;
  }
}


void _luaK_patchtohere (_FuncState *fs, int list) {
  _luaK_getlabel(fs);
  _luaK_concat(fs, &fs->jpc, list);
}


void _luaK_concat (_FuncState *fs, int *l1, int l2) {
  if (l2 == _NO_JUMP) return;
  else if (*l1 == _NO_JUMP)
    *l1 = l2;
  else {
    int list = *l1;
    int _next;
    while ((_next = _getjump(fs, list)) != _NO_JUMP)  /* find last element */
      list = _next;
    _fixjump(fs, list, l2);
  }
}


static int _luaK_code (_FuncState *fs, _Instruction i) {
  _Proto *f = fs->f;
  _dischargejpc(fs);  /* 'pc' will change */
  /* put new instruction in code array */
  _luaM_growvector(fs->ls->L, f->code, fs->pc, f->sizecode, _Instruction,
                  _MAX_INT, "opcodes");
  f->code[fs->pc] = i;
  /* _save corresponding line information */
  _luaM_growvector(fs->ls->L, f->lineinfo, fs->pc, f->sizelineinfo, int,
                  _MAX_INT, "opcodes");
  f->lineinfo[fs->pc] = fs->ls->lastline;
  return fs->pc++;
}


int _luaK_codeABC (_FuncState *fs, _OpCode o, int a, int b, int c) {
  _lua_assert(_getOpMode(o) == iABC);
  _lua_assert(_getBMode(o) != OpArgN || b == 0);
  _lua_assert(_getCMode(o) != OpArgN || c == 0);
  _lua_assert(a <= _MAXARG_A && b <= _MAXARG_B && c <= _MAXARG_C);
  return _luaK_code(fs, _CREATE_ABC(o, a, b, c));
}


int _luaK_codeABx (_FuncState *fs, _OpCode o, int a, unsigned int bc) {
  _lua_assert(_getOpMode(o) == iABx || _getOpMode(o) == iAsBx);
  _lua_assert(_getCMode(o) == OpArgN);
  _lua_assert(a <= _MAXARG_A && bc <= _MAXARG_Bx);
  return _luaK_code(fs, _CREATE_ABx(o, a, bc));
}


static int _codeextraarg (_FuncState *fs, int a) {
  _lua_assert(a <= _MAXARG_Ax);
  return _luaK_code(fs, _CREATE_Ax(OP_EXTRAARG, a));
}


int _luaK_codek (_FuncState *fs, int reg, int k) {
  if (k <= _MAXARG_Bx)
    return _luaK_codeABx(fs, OP_LOADK, reg, k);
  else {
    int p = _luaK_codeABx(fs, OP_LOADKX, reg, 0);
    _codeextraarg(fs, k);
    return p;
  }
}


int _luaK_codekpath (_FuncState *fs, int reg, int k) {
    return _luaK_codeABx(fs, OP_LOADKPATH, reg, k);
}


void _luaK_checkstack (_FuncState *fs, int n) {
  int newstack = fs->freereg + n;
  if (newstack > fs->f->maxstacksize) {
    if (newstack >= _MAXREGS)
      _luaX_syntaxerror(fs->ls,
        "function or expression needs too many registers");
    fs->f->maxstacksize = _cast_byte(newstack);
  }
}


void _luaK_reserveregs (_FuncState *fs, int n) {
  _luaK_checkstack(fs, n);
  fs->freereg += n;
}


static void _freereg (_FuncState *fs, int reg) {
  if (!_ISK(reg) && reg >= fs->nactvar) {
    fs->freereg--;
    _lua_assert(reg == fs->freereg);
  }
}


static void _freeexp (_FuncState *fs, _expdesc *e) {
  if (e->k == VNONRELOC)
    _freereg(fs, e->_u.info);
}


/*
** Use scanner's table to cache position of constants in constant list
** and try to reuse constants
*/
static int _addk (_FuncState *fs, _TValue *key, _TValue *v) {
  _lua_State *L = fs->ls->L;
  _Proto *f = fs->f;
  _TValue *idx = _luaH_set(L, fs->ls->h, key);  /* index scanner table */
  int k, oldsize;
  if (_ttisinteger(idx)) {  /* is there an index there? */
    k = _cast_int(_ivalue(idx));
    /* correct value? (warning: must distinguish floats from integers!) */
    if (k < fs->nk && _ttype(&f->k[k]) == _ttype(v) &&
                      _luaV_rawequalobj(&f->k[k], v))
      return k;  /* reuse index */
  }
  /* constant not found; create a new entry */
  oldsize = f->sizek;
  k = fs->nk;
  /* numerical value does not need GC barrier;
     table has no metatable, so it does not need to invalidate cache */
  _setivalue(idx, k);
  _luaM_growvector(L, f->k, k, f->sizek, _TValue, _MAXARG_Ax, "constants");
  while (oldsize < f->sizek) _setnilvalue(&f->k[oldsize++]);
  _setobj(L, &f->k[k], v);
  fs->nk++;
  _luaC_barrier(L, f, v);
  return k;
}


int _luaK_stringK (_FuncState *fs, _TString *s) {
  _TValue o;
  _setsvalue(fs->ls->L, &o, s);
  return _addk(fs, &o, &o);
}


/*
** Integers use userdata as keys to avoid collision with floats with same
** value; conversion to 'void*' used only for hashing, no "precision"
** problems
*/
int _luaK_intK (_FuncState *fs, _lua_Integer n) {
  _TValue k, o;
  _setpvalue(&k, _cast(void*, _cast(size_t, n)));
  _setivalue(&o, n);
  return _addk(fs, &k, &o);
}


static int _luaK_numberK (_FuncState *fs, _lua_Number r) {
  _TValue o;
  _setfltvalue(&o, r);
  return _addk(fs, &o, &o);
}


static int _boolK (_FuncState *fs, int b) {
  _TValue o;
  _setbvalue(&o, b);
  return _addk(fs, &o, &o);
}


static int _nilK (_FuncState *fs) {
  _TValue k, v;
  _setnilvalue(&v);
  /* _cannot use nil as key; instead use table itself to represent nil */
  _sethvalue(fs->ls->L, &k, fs->ls->h);
  return _addk(fs, &k, &v);
}


void _luaK_setreturns (_FuncState *fs, _expdesc *e, int nresults) {
  if (e->k == VCALL) {  /* expression is an open function call? */
    _SETARG_C(_getcode(fs, e), nresults+1);
  }
  else if (e->k == VVARARG) {
    _SETARG_B(_getcode(fs, e), nresults+1);
    _SETARG_A(_getcode(fs, e), fs->freereg);
    _luaK_reserveregs(fs, 1);
  }
}


void _luaK_setoneret (_FuncState *fs, _expdesc *e) {
  if (e->k == VCALL) {  /* expression is an open function call? */
    e->k = VNONRELOC;
    e->_u.info = _GETARG_A(_getcode(fs, e));
  }
  else if (e->k == VVARARG) {
    _SETARG_B(_getcode(fs, e), 2);
    e->k = VRELOCABLE;  /* can relocate its simple result */
  }
}


void _luaK_dischargevars (_FuncState *fs, _expdesc *e) {
  switch (e->k) {
    case VLOCAL: {
      e->k = VNONRELOC;
      break;
    }
    case VUPVAL: {
      e->_u.info = _luaK_codeABC(fs, OP_GETUPVAL, 0, e->_u.info, 0);
      e->k = VRELOCABLE;
      break;
    }
    case VINDEXED: {
      _OpCode op = OP_GETTABUP;  /* assume 't' is in an upvalue */
      _freereg(fs, e->_u.ind.idx);
      if (e->_u.ind.vt == VLOCAL) {  /* 't' is in a register? */
        _freereg(fs, e->_u.ind.t);
        op = OP_GETTABLE;
      }
      e->_u.info = _luaK_codeABC(fs, op, 0, e->_u.ind.t, e->_u.ind.idx);
      e->k = VRELOCABLE;
      break;
    }
    case VVARARG:
    case VCALL: {
      _luaK_setoneret(fs, e);
      break;
    }
    default: break;  /* there is one value available (somewhere) */
  }
}


static int _code_label (_FuncState *fs, int A, int b, int jump) {
  _luaK_getlabel(fs);  /* those instructions may be jump targets */
  return _luaK_codeABC(fs, OP_LOADBOOL, A, b, jump);
}


static void _discharge2reg (_FuncState *fs, _expdesc *e, int reg) {
  _luaK_dischargevars(fs, e);
  switch (e->k) {
    case VNIL: {
      _luaK_nil(fs, reg, 1);
      break;
    }
	case VKPATH: {
		_luaK_codekpath(fs, reg, e->_u.info);
		break;
	}
	case VFALSE: case VTRUE: {
      _luaK_codeABC(fs, OP_LOADBOOL, reg, e->k == VTRUE, 0);
      break;
    }
    case VK: {
      _luaK_codek(fs, reg, e->_u.info);
      break;
    }
    case VKFLT: {
      _luaK_codek(fs, reg, _luaK_numberK(fs, e->_u.nval));
      break;
    }
    case VKINT: {
      _luaK_codek(fs, reg, _luaK_intK(fs, e->_u.ival));
      break;
    }
    case VRELOCABLE: {
      _Instruction *pc = &_getcode(fs, e);
      _SETARG_A(*pc, reg);
      break;
    }
    case VNONRELOC: {
      if (reg != e->_u.info)
        _luaK_codeABC(fs, OP_MOVE, reg, e->_u.info, 0);
      break;
    }
    default: {
      _lua_assert(e->k == VVOID || e->k == VJMP);
      return;  /* nothing to do... */
    }
  }
  e->_u.info = reg;
  e->k = VNONRELOC;
}


static void _discharge2anyreg (_FuncState *fs, _expdesc *e) {
  if (e->k != VNONRELOC) {
    _luaK_reserveregs(fs, 1);
    _discharge2reg(fs, e, fs->freereg-1);
  }
}


static void _exp2reg (_FuncState *fs, _expdesc *e, int reg) {
  _discharge2reg(fs, e, reg);
  if (e->k == VJMP)
    _luaK_concat(fs, &e->t, e->_u.info);  /* put this jump in 't' list */
  if (_hasjumps(e)) {
    int final;  /* position after whole expression */
    int p_f = _NO_JUMP;  /* position of an eventual LOAD false */
    int p_t = _NO_JUMP;  /* position of an eventual LOAD true */
    if (_need_value(fs, e->t) || _need_value(fs, e->f)) {
      int fj = (e->k == VJMP) ? _NO_JUMP : _luaK_jump(fs);
      p_f = _code_label(fs, reg, 0, 1);
      p_t = _code_label(fs, reg, 1, 0);
      _luaK_patchtohere(fs, fj);
    }
    final = _luaK_getlabel(fs);
    _patchlistaux(fs, e->f, final, reg, p_f);
    _patchlistaux(fs, e->t, final, reg, p_t);
  }
  e->f = e->t = _NO_JUMP;
  e->_u.info = reg;
  e->k = VNONRELOC;
}


void _luaK_exp2nextreg (_FuncState *fs, _expdesc *e) {
  _luaK_dischargevars(fs, e);
  _freeexp(fs, e);
  _luaK_reserveregs(fs, 1);
  _exp2reg(fs, e, fs->freereg - 1);
}


int _luaK_exp2anyreg (_FuncState *fs, _expdesc *e) {
  _luaK_dischargevars(fs, e);
  if (e->k == VNONRELOC) {
    if (!_hasjumps(e)) return e->_u.info;  /* exp is already in a register */
    if (e->_u.info >= fs->nactvar) {  /* reg. is not a local? */
      _exp2reg(fs, e, e->_u.info);  /* put value on it */
      return e->_u.info;
    }
  }
  _luaK_exp2nextreg(fs, e);  /* default */
  return e->_u.info;
}


void _luaK_exp2anyregup (_FuncState *fs, _expdesc *e) {
  if (e->k != VUPVAL || _hasjumps(e))
    _luaK_exp2anyreg(fs, e);
}


void _luaK_exp2val (_FuncState *fs, _expdesc *e) {
  if (_hasjumps(e))
    _luaK_exp2anyreg(fs, e);
  else
    _luaK_dischargevars(fs, e);
}


int _luaK_exp2RK (_FuncState *fs, _expdesc *e) {
  _luaK_exp2val(fs, e);
  switch (e->k) {
    case VTRUE:
    case VFALSE:
    case VNIL: {
      if (fs->nk <= _MAXINDEXRK) {  /* constant fits in RK operand? */
        e->_u.info = (e->k == VNIL) ? _nilK(fs) : _boolK(fs, (e->k == VTRUE));
        e->k = VK;
        return _RKASK(e->_u.info);
      }
      else break;
    }
    case VKINT: {
      e->_u.info = _luaK_intK(fs, e->_u.ival);
      e->k = VK;
      goto vk;
    }
    case VKFLT: {
      e->_u.info = _luaK_numberK(fs, e->_u.nval);
      e->k = VK;
    }
    /* FALLTHROUGH */
    case VK: {
     vk:
      if (e->_u.info <= _MAXINDEXRK)  /* constant fits in 'argC'? */
        return _RKASK(e->_u.info);
      else break;
    }
    default: break;
  }
  /* not a constant in the right range: put it in a register */
  return _luaK_exp2anyreg(fs, e);
}


void _luaK_storevar (_FuncState *fs, _expdesc *var, _expdesc *ex) {
  switch (var->k) {
    case VLOCAL: {
      _freeexp(fs, ex);
      _exp2reg(fs, ex, var->_u.info);
      return;
    }
    case VUPVAL: {
      int e = _luaK_exp2anyreg(fs, ex);
      _luaK_codeABC(fs, OP_SETUPVAL, e, var->_u.info, 0);
      break;
    }
    case VINDEXED: {
      _OpCode op = (var->_u.ind.vt == VLOCAL) ? OP_SETTABLE : OP_SETTABUP;
      int e = _luaK_exp2RK(fs, ex);
      _luaK_codeABC(fs, op, var->_u.ind.t, var->_u.ind.idx, e);
      break;
    }
    default: {
      _lua_assert(0);  /* invalid var kind to store */
      break;
    }
  }
  _freeexp(fs, ex);
}


void _luaK_self (_FuncState *fs, _expdesc *e, _expdesc *key) {
  int ereg;
  _luaK_exp2anyreg(fs, e);
  ereg = e->_u.info;  /* register where 'e' was placed */
  _freeexp(fs, e);
  e->_u.info = fs->freereg;  /* base register for op_self */
  e->k = VNONRELOC;
  _luaK_reserveregs(fs, 2);  /* function and 'self' produced by op_self */
  _luaK_codeABC(fs, OP_SELF, e->_u.info, ereg, _luaK_exp2RK(fs, key));
  _freeexp(fs, key);
}


static void _invertjump (_FuncState *fs, _expdesc *e) {
  _Instruction *pc = _getjumpcontrol(fs, e->_u.info);
  _lua_assert(_testTMode(_GET_OPCODE(*pc)) && _GET_OPCODE(*pc) != OP_TESTSET &&
                                           _GET_OPCODE(*pc) != OP_TEST);
  _SETARG_A(*pc, !(_GETARG_A(*pc)));
}


static int _jumponcond (_FuncState *fs, _expdesc *e, int _cond) {
  if (e->k == VRELOCABLE) {
    _Instruction ie = _getcode(fs, e);
    if (_GET_OPCODE(ie) == OP_NOT) {
      fs->pc--;  /* remove previous OP_NOT */
      return _condjump(fs, OP_TEST, _GETARG_B(ie), 0, !_cond);
    }
    /* else go through */
  }
  _discharge2anyreg(fs, e);
  _freeexp(fs, e);
  return _condjump(fs, OP_TESTSET, _NO_REG, e->_u.info, _cond);
}


void _luaK_goiftrue (_FuncState *fs, _expdesc *e) {
  int pc;  /* pc of last jump */
  _luaK_dischargevars(fs, e);
  switch (e->k) {
    case VJMP: {
      _invertjump(fs, e);
      pc = e->_u.info;
      break;
    }
    case VK: case VKFLT: case VKINT: case VTRUE: {
      pc = _NO_JUMP;  /* always true; do nothing */
      break;
    }
    default: {
      pc = _jumponcond(fs, e, 0);
      break;
    }
  }
  _luaK_concat(fs, &e->f, pc);  /* insert last jump in 'f' list */
  _luaK_patchtohere(fs, e->t);
  e->t = _NO_JUMP;
}


void _luaK_goiffalse (_FuncState *fs, _expdesc *e) {
  int pc;  /* pc of last jump */
  _luaK_dischargevars(fs, e);
  switch (e->k) {
    case VJMP: {
      pc = e->_u.info;
      break;
    }
    case VNIL: case VFALSE: {
      pc = _NO_JUMP;  /* always false; do nothing */
      break;
    }
    default: {
      pc = _jumponcond(fs, e, 1);
      break;
    }
  }
  _luaK_concat(fs, &e->t, pc);  /* insert last jump in 't' list */
  _luaK_patchtohere(fs, e->f);
  e->f = _NO_JUMP;
}


static void _codenot (_FuncState *fs, _expdesc *e) {
  _luaK_dischargevars(fs, e);
  switch (e->k) {
    case VNIL: case VFALSE: {
      e->k = VTRUE;
      break;
    }
    case VK: case VKFLT: case VKINT: case VTRUE: {
      e->k = VFALSE;
      break;
    }
    case VJMP: {
      _invertjump(fs, e);
      break;
    }
    case VRELOCABLE:
    case VNONRELOC: {
      _discharge2anyreg(fs, e);
      _freeexp(fs, e);
      e->_u.info = _luaK_codeABC(fs, OP_NOT, 0, e->_u.info, 0);
      e->k = VRELOCABLE;
      break;
    }
    default: {
      _lua_assert(0);  /* _cannot happen */
      break;
    }
  }
  /* interchange true and false lists */
  { int temp = e->f; e->f = e->t; e->t = temp; }
  _removevalues(fs, e->f);
  _removevalues(fs, e->t);
}


void _luaK_indexed (_FuncState *fs, _expdesc *t, _expdesc *k) {
  _lua_assert(!_hasjumps(t));
  t->_u.ind.t = t->_u.info;
  t->_u.ind.idx = _luaK_exp2RK(fs, k);
  t->_u.ind.vt = (t->k == VUPVAL) ? VUPVAL
                                 : _check_exp(_vkisinreg(t->k), VLOCAL);
  t->k = VINDEXED;
}


/*
** return false if folding can raise an _error
*/
static int _validop (int op, _TValue *v1, _TValue *v2) {
  switch (op) {
    case _LUA_OPBAND: case _LUA_OPBOR: case _LUA_OPBXOR:
    case _LUA_OPSHL: case _LUA_OPSHR: case _LUA_OPBNOT: {  /* conversion errors */
      _lua_Integer i;
      return (_tointeger(v1, &i) && _tointeger(v2, &i));
    }
    case _LUA_OPDIV: case _LUA_OPIDIV: case _LUA_OPMOD:  /* division by 0 */
      return (_nvalue(v2) != 0);
    default: return 1;  /* everything else is valid */
  }
}


/*
** Try to "constant-fold" an operation; return 1 iff successful
*/
static int _constfolding (_FuncState *fs, int op, _expdesc *e1, _expdesc *e2) {
  _TValue v1, v2, res;
  if (!_tonumeral(e1, &v1) || !_tonumeral(e2, &v2) || !_validop(op, &v1, &v2))
    return 0;  /* non-numeric operands or not safe to fold */
  _luaO_arith(fs->ls->L, op, &v1, &v2, &res);  /* does operation */
  if (_ttisinteger(&res)) {
    e1->k = VKINT;
    e1->_u.ival = _ivalue(&res);
  }
  else {  /* folds neither NaN nor 0.0 (to avoid collapsing with -0.0) */
    _lua_Number n = _fltvalue(&res);
    if (_luai_numisnan(n) || n == 0)
      return 0;
    e1->k = VKFLT;
    e1->_u.nval = n;
  }
  return 1;
}


/*
** Code for binary and unary expressions that "produce values"
** (arithmetic operations, bitwise operations, concat, length). First
** try to do constant folding (only for numeric [arithmetic and
** bitwise] operations, which is what 'lua_arith' accepts).
** Expression to produce final result will be encoded in 'e1'.
*/
static void _codeexpval (_FuncState *fs, _OpCode op,
                        _expdesc *e1, _expdesc *e2, int line) {
  _lua_assert(op >= OP_ADD);
  if (op <= OP_BNOT && _constfolding(fs, (op - OP_ADD) + _LUA_OPADD, e1, e2))
    return;  /* result has been folded */
  else {
    int o1, o2;
    /* move operands to registers (if needed) */
    if (op == OP_UNM || op == OP_BNOT || op == OP_LEN) {  /* unary op? */
      o2 = 0;  /* no second expression */
      o1 = _luaK_exp2anyreg(fs, e1);  /* _cannot operate on constants */
    }
    else {  /* regular case (binary operators) */
      o2 = _luaK_exp2RK(fs, e2);  /* both operands are "RK" */
      o1 = _luaK_exp2RK(fs, e1);
    }
    if (o1 > o2) {  /* free registers in proper order */
      _freeexp(fs, e1);
      _freeexp(fs, e2);
    }
    else {
      _freeexp(fs, e2);
      _freeexp(fs, e1);
    }
    e1->_u.info = _luaK_codeABC(fs, op, 0, o1, o2);  /* generate opcode */
    e1->k = VRELOCABLE;  /* all those operations are relocable */
    _luaK_fixline(fs, line);
  }
}


static void _codecomp (_FuncState *fs, _OpCode op, int _cond, _expdesc *e1,
                                                          _expdesc *e2) {
  int o1 = _luaK_exp2RK(fs, e1);
  int o2 = _luaK_exp2RK(fs, e2);
  _freeexp(fs, e2);
  _freeexp(fs, e1);
  if (_cond == 0 && op != OP_EQ) {
    int temp;  /* exchange args to replace by '<' or '<=' */
    temp = o1; o1 = o2; o2 = temp;  /* o1 <==> o2 */
    _cond = 1;
  }
  e1->_u.info = _condjump(fs, op, _cond, o1, o2);
  e1->k = VJMP;
}


void _luaK_prefix (_FuncState *fs, _UnOpr op, _expdesc *e, int line) {
  _expdesc e2;
  e2.t = e2.f = _NO_JUMP; e2.k = VKINT; e2._u.ival = 0;
  switch (op) {
    case OPR_MINUS: case OPR_BNOT: case OPR_LEN: {
      _codeexpval(fs, _cast(_OpCode, (op - OPR_MINUS) + OP_UNM), e, &e2, line);
      break;
    }
    case OPR_NOT: _codenot(fs, e); break;
    default: _lua_assert(0);
  }
}


void _luaK_infix (_FuncState *fs, _BinOpr op, _expdesc *v) {
  switch (op) {
    case OPR_AND: {
      _luaK_goiftrue(fs, v);
      break;
    }
    case OPR_OR: {
      _luaK_goiffalse(fs, v);
      break;
    }
    case OPR_CONCAT: {
      _luaK_exp2nextreg(fs, v);  /* operand must be on the 'stack' */
      break;
    }
    case OPR_ADD: case OPR_SUB:
    case OPR_MUL: case OPR_DIV: case OPR_IDIV:
    case OPR_MOD: case OPR_POW:
    case OPR_BAND: case OPR_BOR: case OPR_BXOR:
    case OPR_SHL: case OPR_SHR: {
      if (!_tonumeral(v, NULL)) _luaK_exp2RK(fs, v);
      break;
    }
    default: {
      _luaK_exp2RK(fs, v);
      break;
    }
  }
}


void _luaK_posfix (_FuncState *fs, _BinOpr op,
                  _expdesc *e1, _expdesc *e2, int line) {
  switch (op) {
    case OPR_AND: {
      _lua_assert(e1->t == _NO_JUMP);  /* list must be closed */
      _luaK_dischargevars(fs, e2);
      _luaK_concat(fs, &e2->f, e1->f);
      *e1 = *e2;
      break;
    }
    case OPR_OR: {
      _lua_assert(e1->f == _NO_JUMP);  /* list must be closed */
      _luaK_dischargevars(fs, e2);
      _luaK_concat(fs, &e2->t, e1->t);
      *e1 = *e2;
      break;
    }
    case OPR_CONCAT: {
      _luaK_exp2val(fs, e2);
      if (e2->k == VRELOCABLE && _GET_OPCODE(_getcode(fs, e2)) == OP_CONCAT) {
        _lua_assert(e1->_u.info == _GETARG_B(_getcode(fs, e2))-1);
        _freeexp(fs, e1);
        _SETARG_B(_getcode(fs, e2), e1->_u.info);
        e1->k = VRELOCABLE; e1->_u.info = e2->_u.info;
      }
      else {
        _luaK_exp2nextreg(fs, e2);  /* operand must be on the 'stack' */
        _codeexpval(fs, OP_CONCAT, e1, e2, line);
      }
      break;
    }
    case OPR_ADD: case OPR_SUB: case OPR_MUL: case OPR_DIV:
    case OPR_IDIV: case OPR_MOD: case OPR_POW:
    case OPR_BAND: case OPR_BOR: case OPR_BXOR:
    case OPR_SHL: case OPR_SHR: {
      _codeexpval(fs, _cast(_OpCode, (op - OPR_ADD) + OP_ADD), e1, e2, line);
      break;
    }
    case OPR_EQ: case OPR_LT: case OPR_LE: {
      _codecomp(fs, _cast(_OpCode, (op - OPR_EQ) + OP_EQ), 1, e1, e2);
      break;
    }
    case OPR_NE: case OPR_GT: case OPR_GE: {
      _codecomp(fs, _cast(_OpCode, (op - OPR_NE) + OP_EQ), 0, e1, e2);
      break;
    }
    default: _lua_assert(0);
  }
}


void _luaK_fixline (_FuncState *fs, int line) {
  fs->f->lineinfo[fs->pc - 1] = line;
}


void _luaK_setlist (_FuncState *fs, int base, int nelems, int tostore) {
  int c =  (nelems - 1)/_LFIELDS_PER_FLUSH + 1;
  int b = (tostore == _LUA_MULTRET) ? 0 : tostore;
  _lua_assert(tostore != 0);
  if (c <= _MAXARG_C)
    _luaK_codeABC(fs, OP_SETLIST, base, b, c);
  else if (c <= _MAXARG_Ax) {
    _luaK_codeABC(fs, OP_SETLIST, base, b, 0);
    _codeextraarg(fs, c);
  }
  else
    _luaX_syntaxerror(fs->ls, "_constructor too long");
  fs->freereg = base + 1;  /* free registers with list values */
}

