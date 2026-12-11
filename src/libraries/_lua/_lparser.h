/*
** $Id: lparser.h,v 1.74 2014/10/25 11:50:46 roberto Exp $
** Lua Parser
** See Copyright Notice in lua.h
*/

#ifndef _lparser_h
#define _lparser_h

#include "_llimits.h"
#include "_lobject.h"
#include "_lzio.h"


/*
** Expression descriptor
*/

typedef enum {
  VVOID,	/* no value */
  VNIL,
  VTRUE,
  VFALSE,
  VK,		/* info = index of constant in 'k' */
  VKPATH,	/* info = index of constant in `k' */
  VKFLT,	/* nval = numerical float value */
  VKINT,	/* nval = numerical integer value */
  VNONRELOC,	/* info = result register */
  VLOCAL,	/* info = local register */
  VUPVAL,       /* info = index of upvalue in 'upvalues' */
  VINDEXED,	/* t = table register/upvalue; idx = index R/K */
  VJMP,		/* info = instruction pc */
  VRELOCABLE,	/* info = instruction pc */
  VCALL,	/* info = instruction pc */
  VVARARG	/* info = instruction pc */
} _expkind;


#define _vkisvar(k)	(VLOCAL <= (k) && (k) <= VINDEXED)
#define _vkisinreg(k)	((k) == VNONRELOC || (k) == VLOCAL)

typedef struct _expdesc {
  _expkind k;
  union {
    struct {  /* for indexed variables (VINDEXED) */
      short idx;  /* index (R/K) */
      _lu_byte t;  /* table (register or upvalue) */
      _lu_byte vt;  /* whether 't' is register (VLOCAL) or upvalue (VUPVAL) */
    } ind;
    int info;  /* for generic use */
    _lua_Number nval;  /* for VKFLT */
    _lua_Integer ival;    /* for VKINT */
  } _u;
  int t;  /* patch list of 'exit when true' */
  int f;  /* patch list of 'exit when false' */
} _expdesc;


/* description of active local variable */
typedef struct _Vardesc {
  short idx;  /* variable index in stack */
} _Vardesc;


/* description of pending goto statements and label statements */
typedef struct _Labeldesc {
  _TString *name;  /* label identifier */
  int pc;  /* position in code */
  int line;  /* line where it appeared */
  _lu_byte nactvar;  /* local level where it appears in current _block */
} _Labeldesc;


/* list of labels or gotos */
typedef struct _Labellist {
  _Labeldesc *arr;  /* array */
  int n;  /* number of entries in use */
  int size;  /* array size */
} _Labellist;


/* dynamic structures used by the parser */
typedef struct _Dyndata {
  struct {  /* list of active local variables */
    _Vardesc *arr;
    int n;
    int size;
  } actvar;
  _Labellist gt;  /* list of pending gotos */
  _Labellist label;   /* list of active labels */
} _Dyndata;


/* control of blocks */
struct _BlockCnt;  /* defined in lparser.c */


/* state needed to generate code for a given function */
typedef struct _FuncState {
  _Proto *f;  /* current function header */
  struct _FuncState *prev;  /* enclosing function */
  struct _LexState *ls;  /* lexical state */
  struct _BlockCnt *bl;  /* chain of current blocks */
  int pc;  /* _next position to code (equivalent to 'ncode') */
  int lasttarget;   /* 'label' of last 'jump label' */
  int jpc;  /* list of pending jumps to 'pc' */
  int nk;  /* number of elements in 'k' */
  int np;  /* number of elements in 'p' */
  int firstlocal;  /* index of first local var (in _Dyndata array) */
  short nlocvars;  /* number of elements in 'f->locvars' */
  _lu_byte nactvar;  /* number of active local variables */
  _lu_byte nups;  /* number of upvalues */
  _lu_byte freereg;  /* first free register */
} _FuncState;


_LUAI_FUNC _LClosure *_luaY_parser (_lua_State *L, _ZIO *z, _Mbuffer *buff,
                                 _Dyndata *dyd, const char *name, int firstchar);


#endif
