/*
** $Id: lparser.c,v 2.147 2014/12/27 20:31:43 roberto Exp $
** Lua Parser
** See Copyright Notice in lua.h
*/

#define _lparser_c
#define _LUA_CORE

#include "_lprefix.h"


#include <string.h>

#include "_lua.h"

#include "_lcode.h"
#include "_ldebug.h"
#include "_ldo.h"
#include "_lfunc.h"
#include "_llex.h"
#include "_lmem.h"
#include "_lobject.h"
#include "_lopcodes.h"
#include "_lparser.h"
#include "_lstate.h"
#include "_lstring.h"
#include "_ltable.h"



/* maximum number of local variables per function (must be smaller
   than 250, due to the bytecode format) */
#define _MAXVARS		200


#define _hasmultret(k)		((k) == VCALL || (k) == VVARARG)


   /* because all strings are unified by the scanner, the parser
	  can use pointer equality for string equality */
#define _eqstr(a,b)	((a) == (b))


	  /*
	  ** nodes for _block list (list of active blocks)
	  */
typedef struct _BlockCnt {
	struct _BlockCnt* previous;  /* chain */
	int firstlabel;  /* index of first label in this _block */
	int firstgoto;  /* index of first pending goto in this _block */
	_lu_byte nactvar;  /* # active locals outside the _block */
	_lu_byte upval;  /* true if some variable in the _block is an upvalue */
	_lu_byte isloop;  /* true if '_block' is a loop */
} _BlockCnt;



/*
** prototypes for recursive non-terminal functions
*/
static void _statement(_LexState* ls);
static void _expr(_LexState* ls, _expdesc* v);


/* semantic _error */
static _l_noret _semerror(_LexState* ls, const char* msg) {
	ls->t.token = 0;  /* remove "near <token>" from final message */
	_luaX_syntaxerror(ls, msg);
}


static _l_noret _error_expected(_LexState* ls, int token) {
	_luaX_syntaxerror(ls,
		_luaO_pushfstring(ls->L, "%s expected", _luaX_token2str(ls, token)));
}


static _l_noret _errorlimit(_FuncState* fs, int limit, const char* what) {
	_lua_State* L = fs->ls->L;
	const char* msg;
	int line = fs->f->linedefined;
	const char* where = (line == 0)
		? "main function"
		: _luaO_pushfstring(L, "function at line %d", line);
	msg = _luaO_pushfstring(L, "too many %s (limit is %d) in %s",
		what, limit, where);
	_luaX_syntaxerror(fs->ls, msg);
}


static void _checklimit(_FuncState* fs, int v, int l, const char* what) {
	if (v > l) _errorlimit(fs, l, what);
}


static int _testnext(_LexState* ls, int c) {
	if (ls->t.token == c) {
		_luaX_next(ls);
		return 1;
	}
	else return 0;
}


static void _check(_LexState* ls, int c) {
	if (ls->t.token != c)
		_error_expected(ls, c);
}


static void _checknext(_LexState* ls, int c) {
	_check(ls, c);
	_luaX_next(ls);
}


#define _check_condition(ls,c,msg)	{ if (!(c)) _luaX_syntaxerror(ls, msg); }



static void _check_match(_LexState* ls, int what, int who, int where) {
	if (!_testnext(ls, what)) {
		if (where == ls->linenumber)
			_error_expected(ls, what);
		else {
			_luaX_syntaxerror(ls, _luaO_pushfstring(ls->L,
				"%s expected (to close %s at line %d)",
				_luaX_token2str(ls, what), _luaX_token2str(ls, who), where));
		}
	}
}


static _TString* _str_checkname(_LexState* ls) {
	_TString* ts;
	_check(ls, TK_NAME);
	ts = ls->t.seminfo.ts;
	_luaX_next(ls);
	return ts;
}


static void _init_exp(_expdesc* e, _expkind k, int i) {
	e->f = e->t = _NO_JUMP;
	e->k = k;
	e->_u.info = i;
}


static void _codestring(_LexState* ls, _expdesc* e, _TString* s) {
	_init_exp(e, VK, _luaK_stringK(ls->fs, s));
}


static void _checkname(_LexState* ls, _expdesc* e) {
	_codestring(ls, e, _str_checkname(ls));
}

static char _ToLower(const char c)
{
	return (c >= 'A' && c <= 'Z') ? (c - 'A' + 'a') : c;
}

static _lua_Integer _gethash(const char* string)
{
	unsigned int hash = 0;

	for (; *string; ++string)
	{
		hash += _ToLower(*string);
		hash += (hash << 10);
		hash ^= (hash >> 6);
	}

	hash += (hash << 3);
	hash ^= (hash >> 11);
	hash += (hash << 15);

	return (_lua_Integer)(int)hash;
}

static void _codehash(_LexState* ls, _expdesc* e, _TString* s) {
	_init_exp(e, VKINT, 0);
	e->_u.ival = _gethash(_getstr(s));
}

static int _registerlocalvar(_LexState* ls, _TString* varname) {
	_FuncState* fs = ls->fs;
	_Proto* f = fs->f;
	int oldsize = f->sizelocvars;
	_luaM_growvector(ls->L, f->locvars, fs->nlocvars, f->sizelocvars,
		_LocVar, SHRT_MAX, "local variables");
	while (oldsize < f->sizelocvars) f->locvars[oldsize++].varname = NULL;
	f->locvars[fs->nlocvars].varname = varname;
	_luaC_objbarrier(ls->L, f, varname);
	return fs->nlocvars++;
}


static void _new_localvar(_LexState* ls, _TString* name) {
	_FuncState* fs = ls->fs;
	_Dyndata* dyd = ls->dyd;
	int reg = _registerlocalvar(ls, name);
	_checklimit(fs, dyd->actvar.n + 1 - fs->firstlocal,
		_MAXVARS, "local variables");
	_luaM_growvector(ls->L, dyd->actvar.arr, dyd->actvar.n + 1,
		dyd->actvar.size, _Vardesc, _MAX_INT, "local variables");
	dyd->actvar.arr[dyd->actvar.n++].idx = _cast(short, reg);
}


static void _new_localvarliteral_(_LexState* ls, const char* name, size_t sz) {
	_new_localvar(ls, _luaX_newstring(ls, name, sz));
}

#define _new_localvarliteral(ls,v) \
	_new_localvarliteral_(ls, "" v, (sizeof(v)/sizeof(char))-1)


static _LocVar* _getlocvar(_FuncState* fs, int i) {
	int idx = fs->ls->dyd->actvar.arr[fs->firstlocal + i].idx;
	_lua_assert(idx < fs->nlocvars);
	return &fs->f->locvars[idx];
}


static void _adjustlocalvars(_LexState* ls, int nvars) {
	_FuncState* fs = ls->fs;
	fs->nactvar = _cast_byte(fs->nactvar + nvars);
	for (; nvars; nvars--) {
		_getlocvar(fs, fs->nactvar - nvars)->startpc = fs->pc;
	}
}


static void _removevars(_FuncState* fs, int tolevel) {
	fs->ls->dyd->actvar.n -= (fs->nactvar - tolevel);
	while (fs->nactvar > tolevel)
		_getlocvar(fs, --fs->nactvar)->endpc = fs->pc;
}


static int _searchupvalue(_FuncState* fs, _TString* name) {
	int i;
	_Upvaldesc* up = fs->f->upvalues;
	for (i = 0; i < fs->nups; i++) {
		if (_eqstr(up[i].name, name)) return i;
	}
	return -1;  /* not found */
}


static int _newupvalue(_FuncState* fs, _TString* name, _expdesc* v) {
	_Proto* f = fs->f;
	int oldsize = f->sizeupvalues;
	_checklimit(fs, fs->nups + 1, _MAXUPVAL, "upvalues");
	_luaM_growvector(fs->ls->L, f->upvalues, fs->nups, f->sizeupvalues,
		_Upvaldesc, _MAXUPVAL, "upvalues");
	while (oldsize < f->sizeupvalues) f->upvalues[oldsize++].name = NULL;
	f->upvalues[fs->nups].instack = (v->k == VLOCAL);
	f->upvalues[fs->nups].idx = _cast_byte(v->_u.info);
	f->upvalues[fs->nups].name = name;
	_luaC_objbarrier(fs->ls->L, f, name);
	return fs->nups++;
}


static int _searchvar(_FuncState* fs, _TString* n) {
	int i;
	for (i = _cast_int(fs->nactvar) - 1; i >= 0; i--) {
		if (_eqstr(n, _getlocvar(fs, i)->varname))
			return i;
	}
	return -1;  /* not found */
}


/*
  Mark _block where variable at given level was defined
  (to emit close instructions later).
*/
static void _markupval(_FuncState* fs, int level) {
	_BlockCnt* bl = fs->bl;
	while (bl->nactvar > level) bl = bl->previous;
	bl->upval = 1;
}


/*
  Find variable with given name 'n'. If it is an upvalue, add this
  upvalue into all intermediate functions.
*/
static int _singlevaraux(_FuncState* fs, _TString* n, _expdesc* var, int base) {
	if (fs == NULL)  /* no more levels? */
		return VVOID;  /* default is global */
	else {
		int v = _searchvar(fs, n);  /* look up locals at current level */
		if (v >= 0) {  /* found? */
			_init_exp(var, VLOCAL, v);  /* variable is local */
			if (!base)
				_markupval(fs, v);  /* local will be used as an upval */
			return VLOCAL;
		}
		else {  /* not found as local at current level; try upvalues */
			int idx = _searchupvalue(fs, n);  /* try existing upvalues */
			if (idx < 0) {  /* not found? */
				if (_singlevaraux(fs->prev, n, var, 0) == VVOID) /* try upper levels */
					return VVOID;  /* not found; is a global */
				/* else was LOCAL or UPVAL */
				idx = _newupvalue(fs, n, var);  /* will be a new upvalue */
			}
			_init_exp(var, VUPVAL, idx);
			return VUPVAL;
		}
	}
}


static void _singlevar(_LexState* ls, _expdesc* var) {
	_TString* varname = _str_checkname(ls);
	_FuncState* fs = ls->fs;
	if (_singlevaraux(fs, varname, var, 1) == VVOID) {  /* global name? */
		_expdesc key;
		_singlevaraux(fs, ls->envn, var, 1);  /* get environment variable */
		_lua_assert(var->k == VLOCAL || var->k == VUPVAL);
		_codestring(ls, &key, varname);  /* key is variable name */
		_luaK_indexed(fs, var, &key);  /* env[varname] */
	}
}


static void _adjust_assign(_LexState* ls, int nvars, int nexps, _expdesc* e) {
	_FuncState* fs = ls->fs;
	int extra = nvars - nexps;
	if (_hasmultret(e->k)) {
		extra++;  /* includes call itself */
		if (extra < 0) extra = 0;
		_luaK_setreturns(fs, e, extra);  /* last exp. provides the difference */
		if (extra > 1) _luaK_reserveregs(fs, extra - 1);
	}
	else {
		if (e->k != VVOID) _luaK_exp2nextreg(fs, e);  /* close last expression */
		if (extra > 0) {
			int reg = fs->freereg;
			_luaK_reserveregs(fs, extra);
			_luaK_nil(fs, reg, extra);
		}
	}
}


static void _enterlevel(_LexState* ls) {
	_lua_State* L = ls->L;
	++L->nCcalls;
	_checklimit(ls->fs, L->nCcalls, _LUAI_MAXCCALLS, "C levels");
}


#define _leavelevel(ls)	((ls)->L->nCcalls--)


static void _closegoto(_LexState* ls, int g, _Labeldesc* label) {
	int i;
	_FuncState* fs = ls->fs;
	_Labellist* gl = &ls->dyd->gt;
	_Labeldesc* gt = &gl->arr[g];
	_lua_assert(_eqstr(gt->name, label->name));
	if (gt->nactvar < label->nactvar) {
		_TString* vname = _getlocvar(fs, gt->nactvar)->varname;
		const char* msg = _luaO_pushfstring(ls->L,
			"<goto %s> at line %d jumps into the scope of local '%s'",
			_getstr(gt->name), gt->line, _getstr(vname));
		_semerror(ls, msg);
	}
	_luaK_patchlist(fs, gt->pc, label->pc);
	/* remove goto from pending list */
	for (i = g; i < gl->n - 1; i++)
		gl->arr[i] = gl->arr[i + 1];
	gl->n--;
}


/*
** try to close a goto with existing labels; this solves backward jumps
*/
static int _findlabel(_LexState* ls, int g) {
	int i;
	_BlockCnt* bl = ls->fs->bl;
	_Dyndata* dyd = ls->dyd;
	_Labeldesc* gt = &dyd->gt.arr[g];
	/* _check labels in current _block for a _match */
	for (i = bl->firstlabel; i < dyd->label.n; i++) {
		_Labeldesc* lb = &dyd->label.arr[i];
		if (_eqstr(lb->name, gt->name)) {  /* correct label? */
			if (gt->nactvar > lb->nactvar &&
				(bl->upval || dyd->label.n > bl->firstlabel))
				_luaK_patchclose(ls->fs, gt->pc, lb->nactvar);
			_closegoto(ls, g, lb);  /* close it */
			return 1;
		}
	}
	return 0;  /* label not found; _cannot close goto */
}


static int _newlabelentry(_LexState* ls, _Labellist* l, _TString* name,
	int line, int pc) {
	int n = l->n;
	_luaM_growvector(ls->L, l->arr, n, l->size,
		_Labeldesc, SHRT_MAX, "labels/gotos");
	l->arr[n].name = name;
	l->arr[n].line = line;
	l->arr[n].nactvar = ls->fs->nactvar;
	l->arr[n].pc = pc;
	l->n = n + 1;
	return n;
}


/*
** _check whether new label 'lb' matches any pending gotos in current
** _block; solves forward jumps
*/
static void _findgotos(_LexState* ls, _Labeldesc* lb) {
	_Labellist* gl = &ls->dyd->gt;
	int i = ls->fs->bl->firstgoto;
	while (i < gl->n) {
		if (_eqstr(gl->arr[i].name, lb->name))
			_closegoto(ls, i, lb);
		else
			i++;
	}
}


/*
** export pending gotos to outer level, to _check them against
** outer labels; if the _block being exited has upvalues, and
** the goto exits the scope of any variable (which can be the
** upvalue), close those variables being exited.
*/
static void _movegotosout(_FuncState* fs, _BlockCnt* bl) {
	int i = bl->firstgoto;
	_Labellist* gl = &fs->ls->dyd->gt;
	/* correct pending gotos to current _block and try to close it
	   with visible labels */
	while (i < gl->n) {
		_Labeldesc* gt = &gl->arr[i];
		if (gt->nactvar > bl->nactvar) {
			if (bl->upval)
				_luaK_patchclose(fs, gt->pc, bl->nactvar);
			gt->nactvar = bl->nactvar;
		}
		if (!_findlabel(fs->ls, i))
			i++;  /* move to _next one */
	}
}


static void _enterblock(_FuncState* fs, _BlockCnt* bl, _lu_byte isloop) {
	bl->isloop = isloop;
	bl->nactvar = fs->nactvar;
	bl->firstlabel = fs->ls->dyd->label.n;
	bl->firstgoto = fs->ls->dyd->gt.n;
	bl->upval = 0;
	bl->previous = fs->bl;
	fs->bl = bl;
	_lua_assert(fs->freereg == fs->nactvar);
}


/*
** create a label named 'break' to resolve break statements
*/
static void _breaklabel(_LexState* ls) {
	_TString* n = _luaS_new(ls->L, "break");
	int l = _newlabelentry(ls, &ls->dyd->label, n, 0, ls->fs->pc);
	_findgotos(ls, &ls->dyd->label.arr[l]);
}

/*
** generates an _error for an undefined 'goto'; choose appropriate
** message when label name is a reserved word (which can only be 'break')
*/
static _l_noret _undefgoto(_LexState* ls, _Labeldesc* gt) {
	const char* msg = _isreserved(gt->name)
		? "<%s> at line %d not inside a loop"
		: "no visible label '%s' for <goto> at line %d";
	msg = _luaO_pushfstring(ls->L, msg, _getstr(gt->name), gt->line);
	_semerror(ls, msg);
}


static void _leaveblock(_FuncState* fs) {
	_BlockCnt* bl = fs->bl;
	_LexState* ls = fs->ls;
	if (bl->previous && bl->upval) {
		/* create a 'jump to here' to close upvalues */
		int j = _luaK_jump(fs);
		_luaK_patchclose(fs, j, bl->nactvar);
		_luaK_patchtohere(fs, j);
	}
	if (bl->isloop)
		_breaklabel(ls);  /* close pending breaks */
	fs->bl = bl->previous;
	_removevars(fs, bl->nactvar);
	_lua_assert(bl->nactvar == fs->nactvar);
	fs->freereg = fs->nactvar;  /* free registers */
	ls->dyd->label.n = bl->firstlabel;  /* remove local labels */
	if (bl->previous)  /* inner _block? */
		_movegotosout(fs, bl);  /* update pending gotos to outer _block */
	else if (bl->firstgoto < ls->dyd->gt.n)  /* pending gotos in outer _block? */
		_undefgoto(ls, &ls->dyd->gt.arr[bl->firstgoto]);  /* _error */
}


/*
** adds a new prototype into list of prototypes
*/
static _Proto* _addprototype(_LexState* ls) {
	_Proto* clp;
	_lua_State* L = ls->L;
	_FuncState* fs = ls->fs;
	_Proto* f = fs->f;  /* prototype of current function */
	if (fs->np >= f->sizep) {
		int oldsize = f->sizep;
		_luaM_growvector(L, f->p, fs->np, f->sizep, _Proto*, _MAXARG_Bx, "functions");
		while (oldsize < f->sizep) f->p[oldsize++] = NULL;
	}
	f->p[fs->np++] = clp = _luaF_newproto(L);
	_luaC_objbarrier(L, f, clp);
	return clp;
}


/*
** codes instruction to create new closure in parent function.
** The OP_CLOSURE instruction must use the last available register,
** so that, if it invokes the GC, the GC knows which registers
** are in use at that time.
*/
static void _codeclosure(_LexState* ls, _expdesc* v) {
	_FuncState* fs = ls->fs->prev;
	_init_exp(v, VRELOCABLE, _luaK_codeABx(fs, OP_CLOSURE, 0, fs->np - 1));
	_luaK_exp2nextreg(fs, v);  /* fix it at the last register */
}


static void _open_func(_LexState* ls, _FuncState* fs, _BlockCnt* bl) {
	_Proto* f;
	fs->prev = ls->fs;  /* linked list of funcstates */
	fs->ls = ls;
	ls->fs = fs;
	fs->pc = 0;
	fs->lasttarget = 0;
	fs->jpc = _NO_JUMP;
	fs->freereg = 0;
	fs->nk = 0;
	fs->np = 0;
	fs->nups = 0;
	fs->nlocvars = 0;
	fs->nactvar = 0;
	fs->firstlocal = ls->dyd->actvar.n;
	fs->bl = NULL;
	f = fs->f;
	f->source = ls->source;
	f->maxstacksize = 2;  /* registers 0/1 are always valid */
	_enterblock(fs, bl, 0);
}


static void _close_func(_LexState* ls) {
	_lua_State* L = ls->L;
	_FuncState* fs = ls->fs;
	_Proto* f = fs->f;
	_luaK_ret(fs, 0, 0);  /* final return */
	_leaveblock(fs);
	_luaM_reallocvector(L, f->code, f->sizecode, fs->pc, _Instruction);
	f->sizecode = fs->pc;
	_luaM_reallocvector(L, f->lineinfo, f->sizelineinfo, fs->pc, int);
	f->sizelineinfo = fs->pc;
	_luaM_reallocvector(L, f->k, f->sizek, fs->nk, _TValue);
	f->sizek = fs->nk;
	_luaM_reallocvector(L, f->p, f->sizep, fs->np, _Proto*);
	f->sizep = fs->np;
	_luaM_reallocvector(L, f->locvars, f->sizelocvars, fs->nlocvars, _LocVar);
	f->sizelocvars = fs->nlocvars;
	_luaM_reallocvector(L, f->upvalues, f->sizeupvalues, fs->nups, _Upvaldesc);
	f->sizeupvalues = fs->nups;
	_lua_assert(fs->bl == NULL);
	ls->fs = fs->prev;
	_luaC_checkGC(L);
}



/*============================================================*/
/* GRAMMAR RULES */
/*============================================================*/


/*
** _check whether current token is in the follow set of a _block.
** 'until' closes syntactical blocks, but do not close scope,
** so it is handled in separate.
*/
static int _block_follow(_LexState* ls, int withuntil) {
	switch (ls->t.token) {
	case TK_ELSE: case TK_ELSEIF:
	case TK_END: case TK_EOS:
		return 1;
	case TK_UNTIL: return withuntil;
	default: return 0;
	}
}


static void _statlist(_LexState* ls) {
	/* _statlist -> { stat [';'] } */
	while (!_block_follow(ls, 1)) {
		if (ls->t.token == TK_RETURN) {
			_statement(ls);
			return;  /* 'return' must be last _statement */
		}
		_statement(ls);
	}
}


static void _fieldsel(_LexState* ls, _expdesc* v) {
	/* _fieldsel -> ['.' | ':'] NAME */
	_FuncState* fs = ls->fs;
	_expdesc key;
	_luaK_exp2anyregup(fs, v);
	_luaX_next(ls);  /* skip the dot or colon */
	_checkname(ls, &key);
	_luaK_indexed(fs, v, &key);
}


static void _yindex(_LexState* ls, _expdesc* v) {
	/* index -> '[' _expr ']' */
	_luaX_next(ls);  /* skip the '[' */
	_expr(ls, v);
	_luaK_exp2val(ls->fs, v);
	_checknext(ls, ']');
}


/*
** {======================================================================
** Rules for Constructors
** =======================================================================
*/


struct _ConsControl {
	_expdesc v;  /* last list item read */
	_expdesc* t;  /* table descriptor */
	int nh;  /* total number of 'record' elements */
	int na;  /* total number of array elements */
	int tostore;  /* number of array elements pending to be stored */
};


static void _recfield(_LexState* ls, struct _ConsControl* cc) {
	/* _recfield -> (NAME | '['_exp1']') = _exp1 */
	_FuncState* fs = ls->fs;
	int reg = ls->fs->freereg;
	_expdesc key, val;
	int rkkey;
	if (ls->t.token == TK_NAME) {
		_checklimit(fs, cc->nh, _MAX_INT, "items in a _constructor");
		_checkname(ls, &key);
	}
	else  /* ls->t.token == '[' */
		_yindex(ls, &key);
	cc->nh++;
	_checknext(ls, '=');
	rkkey = _luaK_exp2RK(fs, &key);
	_expr(ls, &val);
	_luaK_codeABC(fs, OP_SETTABLE, cc->t->_u.info, rkkey, _luaK_exp2RK(fs, &val));
	fs->freereg = reg;  /* free registers */
}


static void _closelistfield(_FuncState* fs, struct _ConsControl* cc) {
	if (cc->v.k == VVOID) return;  /* there is no list item */
	_luaK_exp2nextreg(fs, &cc->v);
	cc->v.k = VVOID;
	if (cc->tostore == _LFIELDS_PER_FLUSH) {
		_luaK_setlist(fs, cc->t->_u.info, cc->na, cc->tostore);  /* flush */
		cc->tostore = 0;  /* no more items pending */
	}
}


static void _lastlistfield(_FuncState* fs, struct _ConsControl* cc) {
	if (cc->tostore == 0) return;
	if (_hasmultret(cc->v.k)) {
		_luaK_setmultret(fs, &cc->v);
		_luaK_setlist(fs, cc->t->_u.info, cc->na, _LUA_MULTRET);
		cc->na--;  /* do not count last expression (unknown number of elements) */
	}
	else {
		if (cc->v.k != VVOID)
			_luaK_exp2nextreg(fs, &cc->v);
		_luaK_setlist(fs, cc->t->_u.info, cc->na, cc->tostore);
	}
}


static void _listfield(_LexState* ls, struct _ConsControl* cc) {
	/* _listfield -> exp */
	_expr(ls, &cc->v);
	_checklimit(ls->fs, cc->na, _MAX_INT, "items in a _constructor");
	cc->na++;
	cc->tostore++;
}


static void _field(_LexState* ls, struct _ConsControl* cc) {
	/* _field -> _listfield | _recfield */
	switch (ls->t.token) {
	case TK_NAME: {  /* may be '_listfield' or '_recfield' */
		if (_luaX_lookahead(ls) != '=')  /* expression? */
			_listfield(ls, cc);
		else
			_recfield(ls, cc);
		break;
	}
	case '[': {
		_recfield(ls, cc);
		break;
	}
	default: {
		_listfield(ls, cc);
		break;
	}
	}
}


static void _constructor(_LexState* ls, _expdesc* t) {
	/* _constructor -> '{' [ _field { sep _field } [sep] ] '}'
	   sep -> ',' | ';' */
	_FuncState* fs = ls->fs;
	int line = ls->linenumber;
	int pc = _luaK_codeABC(fs, OP_NEWTABLE, 0, 0, 0);
	struct _ConsControl cc;
	cc.na = cc.nh = cc.tostore = 0;
	cc.t = t;
	_init_exp(t, VRELOCABLE, pc);
	_init_exp(&cc.v, VVOID, 0);  /* no value (yet) */
	_luaK_exp2nextreg(ls->fs, t);  /* fix it at stack top */
	_checknext(ls, '{');
	do {
		_lua_assert(cc.v.k == VVOID || cc.tostore > 0);
		if (ls->t.token == '}') break;
		_closelistfield(fs, &cc);
		_field(ls, &cc);
	} while (_testnext(ls, ',') || _testnext(ls, ';'));
	_check_match(ls, '}', '{', line);
	_lastlistfield(fs, &cc);
	_SETARG_B(fs->f->code[pc], _luaO_int2fb(cc.na)); /* set initial array size */
	_SETARG_C(fs->f->code[pc], _luaO_int2fb(cc.nh));  /* set initial table size */
}

/* }====================================================================== */



static void _parlist(_LexState* ls) {
	/* _parlist -> [ param { ',' param } ] */
	_FuncState* fs = ls->fs;
	_Proto* f = fs->f;
	int nparams = 0;
	f->is_vararg = 0;
	if (ls->t.token != ')') {  /* is '_parlist' not empty? */
		do {
			switch (ls->t.token) {
			case TK_NAME: {  /* param -> NAME */
				_new_localvar(ls, _str_checkname(ls));
				nparams++;
				break;
			}
			case TK_DOTS: {  /* param -> '...' */
				_luaX_next(ls);
				f->is_vararg = 1;
				break;
			}
			default: _luaX_syntaxerror(ls, "<name> or '...' expected");
			}
		} while (!f->is_vararg && _testnext(ls, ','));
	}
	_adjustlocalvars(ls, nparams);
	f->numparams = _cast_byte(fs->nactvar);
	_luaK_reserveregs(fs, fs->nactvar);  /* reserve register for parameters */
}


static void _body(_LexState* ls, _expdesc* e, int ismethod, int line) {
	/* _body ->  '(' _parlist ')' _block END */
	_FuncState new_fs;
	_BlockCnt bl;
	new_fs.f = _addprototype(ls);
	new_fs.f->linedefined = line;
	_open_func(ls, &new_fs, &bl);
	_checknext(ls, '(');
	if (ismethod) {
		_new_localvarliteral(ls, "self");  /* create 'self' parameter */
		_adjustlocalvars(ls, 1);
	}
	_parlist(ls);
	_checknext(ls, ')');
	_statlist(ls);
	new_fs.f->lastlinedefined = ls->linenumber;
	_check_match(ls, TK_END, TK_FUNCTION, line);
	_codeclosure(ls, e);
	_close_func(ls);
}


static int _explist(_LexState* ls, _expdesc* v) {
	/* _explist -> _expr { ',' _expr } */
	int n = 1;  /* at least one expression */
	_expr(ls, v);
	while (_testnext(ls, ',')) {
		_luaK_exp2nextreg(ls->fs, v);
		_expr(ls, v);
		n++;
	}
	return n;
}


static void _funcargs(_LexState* ls, _expdesc* f, int line) {
	_FuncState* fs = ls->fs;
	_expdesc args;
	int base, nparams;
	switch (ls->t.token) {
	case '(': {  /* _funcargs -> '(' [ _explist ] ')' */
		_luaX_next(ls);
		if (ls->t.token == ')')  /* arg list is empty? */
			args.k = VVOID;
		else {
			_explist(ls, &args);
			_luaK_setmultret(fs, &args);
		}
		_check_match(ls, ')', '(', line);
		break;
	}
	case '{': {  /* _funcargs -> _constructor */
		_constructor(ls, &args);
		break;
	}
	case TK_STRING: {  /* _funcargs -> STRING */
		_codestring(ls, &args, ls->t.seminfo.ts);
		_luaX_next(ls);  /* must use 'seminfo' before '_next' */
		break;
	}
	case TK_HASH: {  /* _funcargs -> STRING */
		_codehash(ls, &args, ls->t.seminfo.ts);
		_luaX_next(ls);  /* must use `seminfo' before `next' */
		break;
	}
	default: {
		_luaX_syntaxerror(ls, "function arguments expected");
	}
	}
	_lua_assert(f->k == VNONRELOC);
	base = f->_u.info;  /* base register for call */
	if (_hasmultret(args.k))
		nparams = _LUA_MULTRET;  /* open call */
	else {
		if (args.k != VVOID)
			_luaK_exp2nextreg(fs, &args);  /* close last argument */
		nparams = fs->freereg - (base + 1);
	}
	_init_exp(f, VCALL, _luaK_codeABC(fs, OP_CALL, base, nparams + 1, 2));
	_luaK_fixline(fs, line);
	fs->freereg = base + 1;  /* call remove function and arguments and leaves
							  (unless changed) one result */
}




/*
** {======================================================================
** Expression parsing
** =======================================================================
*/


static void _primaryexp(_LexState* ls, _expdesc* v) {
	/* _primaryexp -> NAME | '(' _expr ')' */
	switch (ls->t.token) {
	case '(': {
		int line = ls->linenumber;
		_luaX_next(ls);
		_expr(ls, v);
		_check_match(ls, ')', '(', line);
		_luaK_dischargevars(ls->fs, v);
		return;
	}
	case TK_NAME: {
		_singlevar(ls, v);
		return;
	}
	default: {
		_luaX_syntaxerror(ls, "unexpected symbol");
	}
	}
}


static void _suffixedexp(_LexState* ls, _expdesc* v) {
	/* _suffixedexp ->
		 _primaryexp { '.' NAME | '[' exp ']' | ':' NAME _funcargs | _funcargs } */
	_FuncState* fs = ls->fs;
	int line = ls->linenumber;
	_primaryexp(ls, v);
	for (;;) {
		switch (ls->t.token) {
		case '.': {  /* _fieldsel */
			_fieldsel(ls, v);
			break;
		}
		case '[': {  /* '[' _exp1 ']' */
			_expdesc key;
			_luaK_exp2anyregup(fs, v);
			_yindex(ls, &key);
			_luaK_indexed(fs, v, &key);
			break;
		}
		case ':': {  /* ':' NAME _funcargs */
			_expdesc key;
			_luaX_next(ls);
			_checkname(ls, &key);
			_luaK_self(fs, v, &key);
			_funcargs(ls, v, line);
			break;
		}
		case '(': case TK_STRING: case TK_HASH: case '{': {  /* _funcargs */
			_luaK_exp2nextreg(fs, v);
			_funcargs(ls, v, line);
			break;
		}
		default: return;
		}
	}
}


static void _simpleexp(_LexState* ls, _expdesc* v) {
	/* _simpleexp -> FLT | INT | STRING | NIL | TRUE | FALSE | ... |
					_constructor | _FUNCTION _body | _suffixedexp */
	switch (ls->t.token) {
	case TK_FLT: {
		_init_exp(v, VKFLT, 0);
		v->_u.nval = ls->t.seminfo.r;
		break;
	}
	case TK_INT: {
		_init_exp(v, VKINT, 0);
		v->_u.ival = ls->t.seminfo.i;
		break;
	}
	case TK_STRING: {
		_codestring(ls, v, ls->t.seminfo.ts);
		break;
	}
	case TK_HASH: {
		_codehash(ls, v, ls->t.seminfo.ts);
		break;
	}
	case TK_NIL: {
		_init_exp(v, VNIL, 0);
		break;
	}
	case TK_TRUE: {
		_init_exp(v, VTRUE, 0);
		break;
	}
	case TK_FALSE: {
		_init_exp(v, VFALSE, 0);
		break;
	}
	case TK_DOTS: {  /* vararg */
		_FuncState* fs = ls->fs;
		_check_condition(ls, fs->f->is_vararg,
			"cannot use '...' outside a vararg function");
		_init_exp(v, VVARARG, _luaK_codeABC(fs, OP_VARARG, 0, 1, 0));
		break;
	}
	case '{': {  /* _constructor */
		_constructor(ls, v);
		return;
	}
	case TK_FUNCTION: {
		_luaX_next(ls);
		_body(ls, v, 0, ls->linenumber);
		return;
	}
	default: {
		_suffixedexp(ls, v);
		return;
	}
	}
	_luaX_next(ls);
}


static _UnOpr _getunopr(int op) {
	switch (op) {
	case TK_NOT: return OPR_NOT;
	case '-': return OPR_MINUS;
	case '~': return OPR_BNOT;
	case '#': return OPR_LEN;
	default: return OPR_NOUNOPR;
	}
}


static _BinOpr _getbinopr(int op) {
	switch (op) {
	case '+': return OPR_ADD;
	case '-': return OPR_SUB;
	case '*': return OPR_MUL;
	case '%': return OPR_MOD;
	case '^': return OPR_POW;
	case '/': return OPR_DIV;
	case TK_IDIV: return OPR_IDIV;
	case '&': return OPR_BAND;
	case '|': return OPR_BOR;
	case '~': return OPR_BXOR;
	case TK_SHL: return OPR_SHL;
	case TK_SHR: return OPR_SHR;
	case TK_CONCAT: return OPR_CONCAT;
	case TK_NE: return OPR_NE;
	case TK_EQ: return OPR_EQ;
	case '<': return OPR_LT;
	case TK_LE: return OPR_LE;
	case '>': return OPR_GT;
	case TK_GE: return OPR_GE;
	case TK_AND: return OPR_AND;
	case TK_OR: return OPR_OR;
	default: return OPR_NOBINOPR;
	}
}


static const struct {
	_lu_byte left;  /* left _priority for each binary operator */
	_lu_byte right; /* right _priority */
} _priority[] = {  /* ORDER OPR */
   {10, 10}, {10, 10},           /* '+' '-' */
   {11, 11}, {11, 11},           /* '*' '%' */
   {14, 13},                  /* '^' (right associative) */
   {11, 11}, {11, 11},           /* '/' '//' */
   {6, 6}, {4, 4}, {5, 5},   /* '&' '|' '~' */
   {7, 7}, {7, 7},           /* '<<' '>>' */
   {9, 8},                   /* '..' (right associative) */
   {3, 3}, {3, 3}, {3, 3},   /* ==, <, <= */
   {3, 3}, {3, 3}, {3, 3},   /* ~=, >, >= */
   {2, 2}, {1, 1}            /* and, or */
};

#define _UNARY_PRIORITY	12  /* _priority for unary operators */


/*
** _subexpr -> (_simpleexp | unop _subexpr) { binop _subexpr }
** where 'binop' is any binary operator with a _priority higher than 'limit'
*/
static _BinOpr _subexpr(_LexState* ls, _expdesc* v, int limit) {
	_BinOpr op;
	_UnOpr uop;
	_enterlevel(ls);
	uop = _getunopr(ls->t.token);
	if (uop != OPR_NOUNOPR) {
		int line = ls->linenumber;
		_luaX_next(ls);
		_subexpr(ls, v, _UNARY_PRIORITY);
		_luaK_prefix(ls->fs, uop, v, line);
	}
	else _simpleexp(ls, v);
	/* expand while operators have priorities higher than 'limit' */
	op = _getbinopr(ls->t.token);
	while (op != OPR_NOBINOPR && _priority[op].left > limit) {
		_expdesc v2;
		_BinOpr nextop;
		int line = ls->linenumber;
		_luaX_next(ls);
		_luaK_infix(ls->fs, op, v);
		/* read sub-expression with higher _priority */
		nextop = _subexpr(ls, &v2, _priority[op].right);
		_luaK_posfix(ls->fs, op, v, &v2, line);
		op = nextop;
	}
	_leavelevel(ls);
	return op;  /* return first untreated operator */
}


static void _expr(_LexState* ls, _expdesc* v) {
	_subexpr(ls, v, 0);
}

/* }==================================================================== */



/*
** {======================================================================
** Rules for Statements
** =======================================================================
*/


static void _block(_LexState* ls) {
	/* _block -> _statlist */
	_FuncState* fs = ls->fs;
	_BlockCnt bl;
	_enterblock(fs, &bl, 0);
	_statlist(ls);
	_leaveblock(fs);
}


/*
** structure to chain all variables in the left-hand side of an
** _assignment
*/
struct _LHS_assign {
	struct _LHS_assign* prev;
	_expdesc v;  /* variable (global, local, upvalue, or indexed) */
};


/*
** _check whether, in an _assignment to an upvalue/local variable, the
** upvalue/local variable is begin used in a previous _assignment to a
** table. If so, _save original upvalue/local value in a safe place and
** use this safe copy in the previous _assignment.
*/
static void _check_conflict(_LexState* ls, struct _LHS_assign* lh, _expdesc* v) {
	_FuncState* fs = ls->fs;
	int extra = fs->freereg;  /* eventual position to _save local variable */
	int conflict = 0;
	for (; lh; lh = lh->prev) {  /* _check all previous assignments */
		if (lh->v.k == VINDEXED) {  /* assigning to a table? */
			/* table is the upvalue/local being assigned now? */
			if (lh->v._u.ind.vt == v->k && lh->v._u.ind.t == v->_u.info) {
				conflict = 1;
				lh->v._u.ind.vt = VLOCAL;
				lh->v._u.ind.t = extra;  /* previous _assignment will use safe copy */
			}
			/* index is the local being assigned? (index _cannot be upvalue) */
			if (v->k == VLOCAL && lh->v._u.ind.idx == v->_u.info) {
				conflict = 1;
				lh->v._u.ind.idx = extra;  /* previous _assignment will use safe copy */
			}
		}
	}
	if (conflict) {
		/* copy upvalue/local value to a temporary (in position 'extra') */
		_OpCode op = (v->k == VLOCAL) ? OP_MOVE : OP_GETUPVAL;
		_luaK_codeABC(fs, op, extra, v->_u.info, 0);
		_luaK_reserveregs(fs, 1);
	}
}


static void _assignment(_LexState* ls, struct _LHS_assign* lh, int nvars) {
	_expdesc e;
	_check_condition(ls, _vkisvar(lh->v.k), "syntax _error");
	if (_testnext(ls, ',')) {  /* _assignment -> ',' _suffixedexp _assignment */
		struct _LHS_assign nv;
		nv.prev = lh;
		_suffixedexp(ls, &nv.v);
		if (nv.v.k != VINDEXED)
			_check_conflict(ls, lh, &nv.v);
		_checklimit(ls->fs, nvars + ls->L->nCcalls, _LUAI_MAXCCALLS,
			"C levels");
		_assignment(ls, &nv, nvars + 1);
	}
	else {  /* _assignment -> '=' _explist */
		int nexps;
		_checknext(ls, '=');
		nexps = _explist(ls, &e);
		if (nexps != nvars) {
			_adjust_assign(ls, nvars, nexps, &e);
			if (nexps > nvars)
				ls->fs->freereg -= nexps - nvars;  /* remove extra values */
		}
		else {
			_luaK_setoneret(ls->fs, &e);  /* close last expression */
			_luaK_storevar(ls->fs, &lh->v, &e);
			return;  /* avoid default */
		}
	}
	_init_exp(&e, VNONRELOC, ls->fs->freereg - 1);  /* default _assignment */
	_luaK_storevar(ls->fs, &lh->v, &e);
}


static int _cond(_LexState* ls) {
	/* _cond -> exp */
	_expdesc v;
	_expr(ls, &v);  /* read condition */
	if (v.k == VNIL) v.k = VFALSE;  /* 'falses' are all equal here */
	_luaK_goiftrue(ls->fs, &v);
	return v.f;
}


static void _gotostat(_LexState* ls, int pc) {
	int line = ls->linenumber;
	_TString* label;
	int g;
	if (_testnext(ls, TK_GOTO))
		label = _str_checkname(ls);
	else {
		_luaX_next(ls);  /* skip break */
		label = _luaS_new(ls->L, "break");
	}
	g = _newlabelentry(ls, &ls->dyd->gt, label, line, pc);
	_findlabel(ls, g);  /* close it if label already defined */
}


/* _check for repeated labels on the same _block */
static void _checkrepeated(_FuncState* fs, _Labellist* ll, _TString* label) {
	int i;
	for (i = fs->bl->firstlabel; i < ll->n; i++) {
		if (_eqstr(label, ll->arr[i].name)) {
			const char* msg = _luaO_pushfstring(fs->ls->L,
				"label '%s' already defined on line %d",
				_getstr(label), ll->arr[i].line);
			_semerror(fs->ls, msg);
		}
	}
}


/* skip no-op statements */
static void _skipnoopstat(_LexState* ls) {
	while (ls->t.token == ';' || ls->t.token == TK_DBCOLON)
		_statement(ls);
}


static void _labelstat(_LexState* ls, _TString* label, int line) {
	/* label -> '::' NAME '::' */
	_FuncState* fs = ls->fs;
	_Labellist* ll = &ls->dyd->label;
	int l;  /* index of new label being created */
	_checkrepeated(fs, ll, label);  /* _check for repeated labels */
	_checknext(ls, TK_DBCOLON);  /* skip double colon */
	/* create new entry for this label */
	l = _newlabelentry(ls, ll, label, line, fs->pc);
	_skipnoopstat(ls);  /* skip other no-op statements */
	if (_block_follow(ls, 0)) {  /* label is last no-op _statement in the _block? */
		/* assume that locals are already out of scope */
		ll->arr[l].nactvar = fs->bl->nactvar;
	}
	_findgotos(ls, &ll->arr[l]);
}


static void _whilestat(_LexState* ls, int line) {
	/* _whilestat -> WHILE _cond DO _block END */
	_FuncState* fs = ls->fs;
	int whileinit;
	int condexit;
	_BlockCnt bl;
	_luaX_next(ls);  /* skip WHILE */
	whileinit = _luaK_getlabel(fs);
	condexit = _cond(ls);
	_enterblock(fs, &bl, 1);
	_checknext(ls, TK_DO);
	_block(ls);
	_luaK_jumpto(fs, whileinit);
	_check_match(ls, TK_END, TK_WHILE, line);
	_leaveblock(fs);
	_luaK_patchtohere(fs, condexit);  /* false conditions finish the loop */
}


static void _repeatstat(_LexState* ls, int line) {
	/* _repeatstat -> REPEAT _block UNTIL _cond */
	int condexit;
	_FuncState* fs = ls->fs;
	int repeat_init = _luaK_getlabel(fs);
	_BlockCnt bl1, bl2;
	_enterblock(fs, &bl1, 1);  /* loop _block */
	_enterblock(fs, &bl2, 0);  /* scope _block */
	_luaX_next(ls);  /* skip REPEAT */
	_statlist(ls);
	_check_match(ls, TK_UNTIL, TK_REPEAT, line);
	condexit = _cond(ls);  /* read condition (inside scope _block) */
	if (bl2.upval)  /* upvalues? */
		_luaK_patchclose(fs, condexit, bl2.nactvar);
	_leaveblock(fs);  /* finish scope */
	_luaK_patchlist(fs, condexit, repeat_init);  /* close the loop */
	_leaveblock(fs);  /* finish loop */
}


static int _exp1(_LexState* ls) {
	_expdesc e;
	int reg;
	_expr(ls, &e);
	_luaK_exp2nextreg(ls->fs, &e);
	_lua_assert(e.k == VNONRELOC);
	reg = e._u.info;
	return reg;
}


static void _forbody(_LexState* ls, int base, int line, int nvars, int isnum) {
	/* _forbody -> DO _block */
	_BlockCnt bl;
	_FuncState* fs = ls->fs;
	int prep, endfor;
	_adjustlocalvars(ls, 3);  /* control variables */
	_checknext(ls, TK_DO);
	prep = isnum ? _luaK_codeAsBx(fs, OP_FORPREP, base, _NO_JUMP) : _luaK_jump(fs);
	_enterblock(fs, &bl, 0);  /* scope for declared variables */
	_adjustlocalvars(ls, nvars);
	_luaK_reserveregs(fs, nvars);
	_block(ls);
	_leaveblock(fs);  /* end of scope for declared variables */
	_luaK_patchtohere(fs, prep);
	if (isnum)  /* numeric for? */
		endfor = _luaK_codeAsBx(fs, OP_FORLOOP, base, _NO_JUMP);
	else {  /* generic for */
		_luaK_codeABC(fs, OP_TFORCALL, base, 0, nvars);
		_luaK_fixline(fs, line);
		endfor = _luaK_codeAsBx(fs, OP_TFORLOOP, base + 2, _NO_JUMP);
	}
	_luaK_patchlist(fs, endfor, prep + 1);
	_luaK_fixline(fs, line);
}


static void _fornum(_LexState* ls, _TString* varname, int line) {
	/* _fornum -> NAME = _exp1,_exp1[,_exp1] _forbody */
	_FuncState* fs = ls->fs;
	int base = fs->freereg;
	_new_localvarliteral(ls, "(for index)");
	_new_localvarliteral(ls, "(for limit)");
	_new_localvarliteral(ls, "(for step)");
	_new_localvar(ls, varname);
	_checknext(ls, '=');
	_exp1(ls);  /* initial value */
	_checknext(ls, ',');
	_exp1(ls);  /* limit */
	if (_testnext(ls, ','))
		_exp1(ls);  /* optional step */
	else {  /* default step = 1 */
		_luaK_codek(fs, fs->freereg, _luaK_intK(fs, 1));
		_luaK_reserveregs(fs, 1);
	}
	_forbody(ls, base, line, 1, 1);
}


static void _forlist(_LexState* ls, _TString* indexname) {
	/* _forlist -> NAME {,NAME} IN _explist _forbody */
	_FuncState* fs = ls->fs;
	_expdesc e;
	int nvars = 4;  /* gen, state, control, plus at least one declared var */
	int line;
	int base = fs->freereg;
	/* create control variables */
	_new_localvarliteral(ls, "(for generator)");
	_new_localvarliteral(ls, "(for state)");
	_new_localvarliteral(ls, "(for control)");
	/* create declared variables */
	_new_localvar(ls, indexname);
	while (_testnext(ls, ',')) {
		_new_localvar(ls, _str_checkname(ls));
		nvars++;
	}
	_checknext(ls, TK_IN);
	line = ls->linenumber;
	_adjust_assign(ls, 3, _explist(ls, &e), &e);
	_luaK_checkstack(fs, 3);  /* extra space to call generator */
	_forbody(ls, base, line, nvars - 3, 0);
}


static void _forstat(_LexState* ls, int line) {
	/* _forstat -> FOR (_fornum | _forlist) END */
	_FuncState* fs = ls->fs;
	_TString* varname;
	_BlockCnt bl;
	_enterblock(fs, &bl, 1);  /* scope for loop and control variables */
	_luaX_next(ls);  /* skip 'for' */
	varname = _str_checkname(ls);  /* first variable name */
	switch (ls->t.token) {
	case '=': _fornum(ls, varname, line); break;
	case ',': case TK_IN: _forlist(ls, varname); break;
	default: _luaX_syntaxerror(ls, "'=' or 'in' expected");
	}
	_check_match(ls, TK_END, TK_FOR, line);
	_leaveblock(fs);  /* loop scope ('break' jumps to this point) */
}


static void _test_then_block(_LexState* ls, int* escapelist) {
	/* _test_then_block -> [IF | ELSEIF] _cond THEN _block */
	_BlockCnt bl;
	_FuncState* fs = ls->fs;
	_expdesc v;
	int jf;  /* instruction to skip 'then' code (if condition is false) */
	_luaX_next(ls);  /* skip IF or ELSEIF */
	_expr(ls, &v);  /* read condition */
	_checknext(ls, TK_THEN);
	if (ls->t.token == TK_GOTO || ls->t.token == TK_BREAK) {
		_luaK_goiffalse(ls->fs, &v);  /* will jump to label if condition is true */
		_enterblock(fs, &bl, 0);  /* must enter _block before 'goto' */
		_gotostat(ls, v.t);  /* handle goto/break */
		_skipnoopstat(ls);  /* skip other no-op statements */
		if (_block_follow(ls, 0)) {  /* 'goto' is the entire _block? */
			_leaveblock(fs);
			return;  /* and that is it */
		}
		else  /* must skip over 'then' part if condition is false */
			jf = _luaK_jump(fs);
	}
	else {  /* regular case (not goto/break) */
		_luaK_goiftrue(ls->fs, &v);  /* skip over _block if condition is false */
		_enterblock(fs, &bl, 0);
		jf = v.f;
	}
	_statlist(ls);  /* 'then' part */
	_leaveblock(fs);
	if (ls->t.token == TK_ELSE ||
		ls->t.token == TK_ELSEIF)  /* followed by 'else'/'elseif'? */
		_luaK_concat(fs, escapelist, _luaK_jump(fs));  /* must jump over it */
	_luaK_patchtohere(fs, jf);
}


static void _ifstat(_LexState* ls, int line) {
	/* _ifstat -> IF _cond THEN _block {ELSEIF _cond THEN _block} [ELSE _block] END */
	_FuncState* fs = ls->fs;
	int escapelist = _NO_JUMP;  /* exit list for finished parts */
	_test_then_block(ls, &escapelist);  /* IF _cond THEN _block */
	while (ls->t.token == TK_ELSEIF)
		_test_then_block(ls, &escapelist);  /* ELSEIF _cond THEN _block */
	if (_testnext(ls, TK_ELSE))
		_block(ls);  /* 'else' part */
	_check_match(ls, TK_END, TK_IF, line);
	_luaK_patchtohere(fs, escapelist);  /* patch escape list to 'if' end */
}


static void _localfunc(_LexState* ls) {
	_expdesc b;
	_FuncState* fs = ls->fs;
	_new_localvar(ls, _str_checkname(ls));  /* new local variable */
	_adjustlocalvars(ls, 1);  /* enter its scope */
	_body(ls, &b, 0, ls->linenumber);  /* function created in _next register */
	/* debug information will only see the variable after this point! */
	_getlocvar(fs, b._u.info)->startpc = fs->pc;
}


static void _localstat(_LexState* ls) {
	/* stat -> LOCAL NAME {',' NAME} ['=' _explist] */
	int nvars = 0;
	int nexps;
	_expdesc e;
	do {
		_new_localvar(ls, _str_checkname(ls));
		nvars++;
	} while (_testnext(ls, ','));
	if (_testnext(ls, '='))
		nexps = _explist(ls, &e);
	else {
		e.k = VVOID;
		nexps = 0;
	}
	_adjust_assign(ls, nvars, nexps, &e);
	_adjustlocalvars(ls, nvars);
}


static int _funcname(_LexState* ls, _expdesc* v) {
	/* _funcname -> NAME {_fieldsel} [':' NAME] */
	int ismethod = 0;
	_singlevar(ls, v);
	while (ls->t.token == '.')
		_fieldsel(ls, v);
	if (ls->t.token == ':') {
		ismethod = 1;
		_fieldsel(ls, v);
	}
	return ismethod;
}


static void _funcstat(_LexState* ls, int line) {
	/* _funcstat -> _FUNCTION _funcname _body */
	int ismethod;
	_expdesc v, b;
	_luaX_next(ls);  /* skip _FUNCTION */
	ismethod = _funcname(ls, &v);
	_body(ls, &b, ismethod, line);
	_luaK_storevar(ls->fs, &v, &b);
	_luaK_fixline(ls->fs, line);  /* definition "happens" in the first line */
}


static void _exprstat(_LexState* ls) {
	/* stat -> func | _assignment */
	_FuncState* fs = ls->fs;
	struct _LHS_assign v;
	_suffixedexp(ls, &v.v);
	if (ls->t.token == '=' || ls->t.token == ',') { /* stat -> _assignment ? */
		v.prev = NULL;
		_assignment(ls, &v, 1);
	}
	else {  /* stat -> func */
		_check_condition(ls, v.v.k == VCALL, "syntax _error");
		_SETARG_C(_getcode(fs, &v.v), 1);  /* call _statement uses no results */
	}
}


static void _retstat(_LexState* ls) {
	/* stat -> RETURN [_explist] [';'] */
	_FuncState* fs = ls->fs;
	_expdesc e;
	int first, nret;  /* registers with returned values */
	if (_block_follow(ls, 1) || ls->t.token == ';')
		first = nret = 0;  /* return no values */
	else {
		nret = _explist(ls, &e);  /* optional return values */
		if (_hasmultret(e.k)) {
			_luaK_setmultret(fs, &e);
			if (e.k == VCALL && nret == 1) {  /* tail call? */
				_SET_OPCODE(_getcode(fs, &e), OP_TAILCALL);
				_lua_assert(_GETARG_A(_getcode(fs, &e)) == fs->nactvar);
			}
			first = fs->nactvar;
			nret = _LUA_MULTRET;  /* return all values */
		}
		else {
			if (nret == 1)  /* only one single value? */
				first = _luaK_exp2anyreg(fs, &e);
			else {
				_luaK_exp2nextreg(fs, &e);  /* values must go to the stack */
				first = fs->nactvar;  /* return all active values */
				_lua_assert(nret == fs->freereg - first);
			}
		}
	}
	_luaK_ret(fs, first, nret);
	_testnext(ls, ';');  /* skip optional semicolon */
}


static void _statement(_LexState* ls) {
	int line = ls->linenumber;  /* may be needed for _error messages */
	_enterlevel(ls);
	switch (ls->t.token) {
	case ';': {  /* stat -> ';' (empty _statement) */
		_luaX_next(ls);  /* skip ';' */
		break;
	}
	case TK_IF: {  /* stat -> _ifstat */
		_ifstat(ls, line);
		break;
	}
	case TK_WHILE: {  /* stat -> _whilestat */
		_whilestat(ls, line);
		break;
	}
	case TK_DO: {  /* stat -> DO _block END */
		_luaX_next(ls);  /* skip DO */
		_block(ls);
		_check_match(ls, TK_END, TK_DO, line);
		break;
	}
	case TK_FOR: {  /* stat -> _forstat */
		_forstat(ls, line);
		break;
	}
	case TK_REPEAT: {  /* stat -> _repeatstat */
		_repeatstat(ls, line);
		break;
	}
	case TK_FUNCTION: {  /* stat -> _funcstat */
		_funcstat(ls, line);
		break;
	}
	case TK_LOCAL: {  /* stat -> _localstat */
		_luaX_next(ls);  /* skip LOCAL */
		if (_testnext(ls, TK_FUNCTION))  /* local function? */
			_localfunc(ls);
		else
			_localstat(ls);
		break;
	}
	case TK_DBCOLON: {  /* stat -> label */
		_luaX_next(ls);  /* skip double colon */
		_labelstat(ls, _str_checkname(ls), line);
		break;
	}
	case TK_RETURN: {  /* stat -> _retstat */
		_luaX_next(ls);  /* skip RETURN */
		_retstat(ls);
		break;
	}
	case TK_BREAK:   /* stat -> breakstat */
	case TK_GOTO: {  /* stat -> 'goto' NAME */
		_gotostat(ls, _luaK_jump(ls->fs));
		break;
	}
	default: {  /* stat -> func | _assignment */
		_exprstat(ls);
		break;
	}
	}
	_lua_assert(ls->fs->f->maxstacksize >= ls->fs->freereg &&
		ls->fs->freereg >= ls->fs->nactvar);
	ls->fs->freereg = ls->fs->nactvar;  /* free registers */
	_leavelevel(ls);
}

/* }====================================================================== */


/*
** compiles the main function, which is a regular vararg function with an
** upvalue named _LUA_ENV
*/
static void _mainfunc(_LexState* ls, _FuncState* fs) {
	_BlockCnt bl;
	_expdesc v;
	_open_func(ls, fs, &bl);
	fs->f->is_vararg = 1;  /* main function is always vararg */
	_init_exp(&v, VLOCAL, 0);  /* create and... */
	_newupvalue(fs, ls->envn, &v);  /* ...set environment upvalue */
	_luaX_next(ls);  /* read first token */
	_statlist(ls);  /* parse main _body */
	_check(ls, TK_EOS);
	_close_func(ls);
}


_LClosure* _luaY_parser(_lua_State* L, _ZIO* z, _Mbuffer* buff,
	_Dyndata* dyd, const char* name, int firstchar) {
	_LexState lexstate;
	_FuncState funcstate;
	_LClosure* cl = _luaF_newLclosure(L, 1);  /* create main closure */
	_setclLvalue(L, L->top, cl);  /* anchor it (to avoid being collected) */
	_incr_top(L);
	lexstate.h = _luaH_new(L);  /* create table for scanner */
	_sethvalue(L, L->top, lexstate.h);  /* anchor it */
	_incr_top(L);
	funcstate.f = cl->p = _luaF_newproto(L);
	funcstate.f->source = _luaS_new(L, name);  /* create and anchor _TString */
	_lua_assert(_iswhite(funcstate.f));  /* do not need barrier here */
	lexstate.buff = buff;
	lexstate.dyd = dyd;
	dyd->actvar.n = dyd->gt.n = dyd->label.n = 0;
	_luaX_setinput(L, &lexstate, z, funcstate.f->source, firstchar);
	_mainfunc(&lexstate, &funcstate);
	_lua_assert(!funcstate.prev && funcstate.nups == 1 && !lexstate.fs);
	/* all scopes should be correctly finished */
	_lua_assert(dyd->actvar.n == 0 && dyd->gt.n == 0 && dyd->label.n == 0);
	L->top--;  /* remove scanner's table */
	return cl;  /* closure is on the stack, too */
}

