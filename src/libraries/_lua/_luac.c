/*
** $Id: luac.c,v 1.75 2015/03/12 01:58:27 lhf Exp $
** Lua compiler (saves bytecodes to files; also lists bytecodes)
** See Copyright Notice in lua.h
*/

#define _luac_c
#define _LUA_CORE

#include "_lprefix.h"

#include <ctype.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "_lua.h"
#include "_lauxlib.h"

#include "_lobject.h"
#include "_lstate.h"
#include "_lundump.h"

static void _PrintFunction(const _Proto* f, int full);
#define _luaU_print	_PrintFunction

#define _PROGNAME	"luac"		/* default program name */
#define _OUTPUT		_PROGNAME ".out"	/* default _output file */

static int _listing=0;			/* list bytecodes? */
static int _dumping=1;			/* dump bytecodes? */
static int _stripping=0;			/* strip debug information? */
static char _Output[]={ _OUTPUT };	/* default _output file name */
static const char* _output=_Output;	/* actual _output file name */
static const char* _progname=_PROGNAME;	/* actual program name */

static void _fatal(const char* message)
{
 fprintf(stderr,"%s: %s\n",_progname,message);
 exit(EXIT_FAILURE);
}

static void _cannot(const char* what)
{
 fprintf(stderr,"%s: cannot %s %s: %s\n",_progname,what,_output,strerror(errno));
 exit(EXIT_FAILURE);
}

static void _usage(const char* message)
{
 if (*message=='-')
  fprintf(stderr,"%s: unrecognized option '%s'\n",_progname,message);
 else
  fprintf(stderr,"%s: %s\n",_progname,message);
 fprintf(stderr,
  "usage: %s [options] [filenames]\n"
  "Available options are:\n"
  "  -l       list (use -l -l for full _listing)\n"
  "  -o name  _output to file 'name' (default is \"%s\")\n"
  "  -p       parse only\n"
  "  -s       strip debug information\n"
  "  -v       show version information\n"
  "  --       stop handling options\n"
  "  -        stop handling options and process stdin\n"
  ,_progname,_Output);
 exit(EXIT_FAILURE);
}

#define _IS(s)	(strcmp(argv[i],s)==0)

static int _doargs(int argc, char* argv[])
{
 int i;
 int version=0;
 if (argv[0]!=NULL && *argv[0]!=0) _progname=argv[0];
 for (i=1; i<argc; i++)
 {
  if (*argv[i]!='-')			/* end of options; keep it */
   break;
  else if (_IS("--"))			/* end of options; skip it */
  {
   ++i;
   if (version) ++version;
   break;
  }
  else if (_IS("-"))			/* end of options; use stdin */
   break;
  else if (_IS("-l"))			/* list */
   ++_listing;
  else if (_IS("-o"))			/* _output file */
  {
   _output=argv[++i];
   if (_output==NULL || *_output==0 || (*_output=='-' && _output[1]!=0))
    _usage("'-o' needs argument");
   if (_IS("-")) _output=NULL;
  }
  else if (_IS("-p"))			/* parse only */
   _dumping=0;
  else if (_IS("-s"))			/* strip debug information */
   _stripping=1;
  else if (_IS("-v"))			/* show version */
   ++version;
  else					/* unknown option */
   _usage(argv[i]);
 }
 if (i==argc && (_listing || !_dumping))
 {
  _dumping=0;
  argv[--i]=_Output;
 }
 if (version)
 {
  printf("%s\n",_LUA_COPYRIGHT);
  if (version==argc-1) exit(EXIT_SUCCESS);
 }
 return i;
}

#define _FUNCTION "(function()end)();"

static const char* _reader(_lua_State *L, void *ud, size_t *size)
{
 _UNUSED(L);
 if ((*(int*)ud)--)
 {
  *size=sizeof(_FUNCTION)-1;
  return _FUNCTION;
 }
 else
 {
  *size=0;
  return NULL;
 }
}

#define _toproto(L,i) _getproto(L->top+(i))

static const _Proto* _combine(_lua_State* L, int n)
{
 if (n==1)
  return _toproto(L,-1);
 else
 {
  _Proto* f;
  int i=n;
  if (_lua_load(L,_reader,&i,"=(" _PROGNAME ")",NULL)!=_LUA_OK) _fatal(_lua_tostring(L,-1));
  f=_toproto(L,-1);
  for (i=0; i<n; i++)
  {
   f->p[i]=_toproto(L,i-n-1);
   if (f->p[i]->sizeupvalues>0) f->p[i]->upvalues[0].instack=0;
  }
  f->sizelineinfo=0;
  return f;
 }
}

static int _writer(_lua_State* L, const void* p, size_t size, void* _u)
{
 _UNUSED(L);
 return (fwrite(p,size,1,(FILE*)_u)!=1) && (size!=0);
}

static int _pmain(_lua_State* L)
{
 int argc=(int)_lua_tointeger(L,1);
 char** argv=(char**)_lua_touserdata(L,2);
 const _Proto* f;
 int i;
 if (!_lua_checkstack(L,argc)) _fatal("too many input files");
 for (i=0; i<argc; i++)
 {
  const char* filename=_IS("-") ? NULL : argv[i];
  if (_luaL_loadfile(L,filename)!=_LUA_OK) _fatal(_lua_tostring(L,-1));
 }
 f=_combine(L,argc);
 if (_listing) _luaU_print(f,_listing>1);
 if (_dumping)
 {
  FILE* D= (_output==NULL) ? stdout : fopen(_output,"wb");
  if (D==NULL) _cannot("open");
  _lua_lock(L);
  _luaU_dump(L,f,_writer,D,_stripping);
  _lua_unlock(L);
  if (ferror(D)) _cannot("write");
  if (fclose(D)) _cannot("close");
 }
 return 0;
}
/*
int main(int argc, char* argv[])
{
 _lua_State* L;
 int i=_doargs(argc,argv);
 argc-=i; argv+=i;
 if (argc<=0) _usage("no input files given");
 L=_luaL_newstate();
 if (L==NULL) _fatal("_cannot create state: not enough memory");
 _lua_pushcfunction(L,&_pmain);
 lua_pushinteger(L,argc);
 lua_pushlightuserdata(L,argv);
 if (_lua_pcall(L,2,0,0)!=_LUA_OK) _fatal(_lua_tostring(L,-1));
 _lua_close(L);
 return EXIT_SUCCESS;
}*/

/*
** $Id: luac.c,v 1.75 2015/03/12 01:58:27 lhf Exp $
** print bytecodes
** See Copyright Notice in lua.h
*/

#include <ctype.h>
#include <stdio.h>

#define _luac_c
#define _LUA_CORE

#include "_ldebug.h"
#include "_lobject.h"
#include "_lopcodes.h"

#define _VOID(p)		((const void*)(p))

static void _PrintString(const _TString* ts)
{
 const char* s=_getstr(ts);
 size_t i,n=_tsslen(ts);
 printf("%c",'"');
 for (i=0; i<n; i++)
 {
  int c=(int)(unsigned char)s[i];
  switch (c)
  {
   case '"':  printf("\\\""); break;
   case '\\': printf("\\\\"); break;
   case '\a': printf("\\a"); break;
   case '\b': printf("\\b"); break;
   case '\f': printf("\\f"); break;
   case '\n': printf("\\n"); break;
   case '\r': printf("\\r"); break;
   case '\t': printf("\\t"); break;
   case '\v': printf("\\v"); break;
   default:	if (isprint(c))
   			printf("%c",c);
		else
			printf("\\%03d",c);
  }
 }
 printf("%c",'"');
}

static void _PrintConstant(const _Proto* f, int i)
{
 const _TValue* o=&f->k[i];
 switch (_ttype(o))
 {
  case _LUA_TNIL:
	printf("nil");
	break;
  case _LUA_TBOOLEAN:
	printf(_bvalue(o) ? "true" : "false");
	break;
  case _LUA_TNUMFLT:
	{
	char buff[100];
	sprintf(buff,_LUA_NUMBER_FMT,_fltvalue(o));
	printf("%s",buff);
	if (buff[strspn(buff,"-0123456789")]=='\0') printf(".0");
	break;
	}
  case _LUA_TNUMINT:
	printf(_LUA_INTEGER_FMT,_ivalue(o));
	break;
  case _LUA_TSHRSTR: case _LUA_TLNGSTR:
	_PrintString(_tsvalue(o));
	break;
  default:				/* _cannot happen */
	printf("? type=%d",_ttype(o));
	break;
 }
}

#define _UPVALNAME(x) ((f->upvalues[x].name) ? _getstr(f->upvalues[x].name) : "-")
#define _MYK(x)		(-1-(x))

static void _PrintCode(const _Proto* f)
{
 const _Instruction* code=f->code;
 int pc,n=f->sizecode;
 for (pc=0; pc<n; pc++)
 {
  _Instruction i=code[pc];
  _OpCode o=_GET_OPCODE(i);
  int a=_GETARG_A(i);
  int b=_GETARG_B(i);
  int c=_GETARG_C(i);
  int ax=_GETARG_Ax(i);
  int bx=_GETARG_Bx(i);
  int sbx=_GETARG_sBx(i);
  int line=_getfuncline(f,pc);
  printf("\t%d\t",pc+1);
  if (line>0) printf("[%d]\t",line); else printf("[-]\t");
  printf("%-9s\t",_luaP_opnames[o]);
  switch (_getOpMode(o))
  {
   case iABC:
    printf("%d",a);
    if (_getBMode(o)!=OpArgN) printf(" %d",_ISK(b) ? (_MYK(_INDEXK(b))) : b);
    if (_getCMode(o)!=OpArgN) printf(" %d",_ISK(c) ? (_MYK(_INDEXK(c))) : c);
    break;
   case iABx:
    printf("%d",a);
    if (_getBMode(o)==OpArgK) printf(" %d",_MYK(bx));
    if (_getBMode(o)==OpArgU) printf(" %d",bx);
    break;
   case iAsBx:
    printf("%d %d",a,sbx);
    break;
   case iAx:
    printf("%d",_MYK(ax));
    break;
  }
  switch (o)
  {
   case OP_LOADK:
    printf("\t; "); _PrintConstant(f,bx);
    break;
   case OP_LOADKPATH:
    printf("\t; path: "); _PrintConstant(f,bx);
    break;
   case OP_GETUPVAL:
   case OP_SETUPVAL:
    printf("\t; %s",_UPVALNAME(b));
    break;
   case OP_GETTABUP:
    printf("\t; %s",_UPVALNAME(b));
    if (_ISK(c)) { printf(" "); _PrintConstant(f,_INDEXK(c)); }
    break;
   case OP_SETTABUP:
    printf("\t; %s",_UPVALNAME(a));
    if (_ISK(b)) { printf(" "); _PrintConstant(f,_INDEXK(b)); }
    if (_ISK(c)) { printf(" "); _PrintConstant(f,_INDEXK(c)); }
    break;
   case OP_GETTABLE:
   case OP_SELF:
    if (_ISK(c)) { printf("\t; "); _PrintConstant(f,_INDEXK(c)); }
    break;
   case OP_SETTABLE:
   case OP_ADD:
   case OP_SUB:
   case OP_MUL:
   case OP_POW:
   case OP_DIV:
   case OP_IDIV:
   case OP_BAND:
   case OP_BOR:
   case OP_BXOR:
   case OP_SHL:
   case OP_SHR:
   case OP_EQ:
   case OP_LT:
   case OP_LE:
    if (_ISK(b) || _ISK(c))
    {
     printf("\t; ");
     if (_ISK(b)) _PrintConstant(f,_INDEXK(b)); else printf("-");
     printf(" ");
     if (_ISK(c)) _PrintConstant(f,_INDEXK(c)); else printf("-");
    }
    break;
   case OP_JMP:
   case OP_FORLOOP:
   case OP_FORPREP:
   case OP_TFORLOOP:
    printf("\t; to %d",sbx+pc+2);
    break;
   case OP_CLOSURE:
    printf("\t; %p",_VOID(f->p[bx]));
    break;
   case OP_SETLIST:
    if (c==0) printf("\t; %d",(int)code[++pc]); else printf("\t; %d",c);
    break;
   case OP_EXTRAARG:
    printf("\t; "); _PrintConstant(f,ax);
    break;
   default:
    break;
  }
  printf("\n");
 }
}

#define _SS(x)	((x==1)?"":"s")
#define _S(x)	(int)(x),_SS(x)

static void _PrintHeader(const _Proto* f)
{
 const char* s=f->source ? _getstr(f->source) : "=?";
 if (*s=='@' || *s=='=')
  s++;
 else if (*s==_LUA_SIGNATURE[0])
  s="(bstring)";
 else
  s="(string)";
 printf("\n%s <%s:%d,%d> (%d instruction%s at %p)\n",
 	(f->linedefined==0)?"main":"function",s,
	f->linedefined,f->lastlinedefined,
	_S(f->sizecode),_VOID(f));
 printf("%d%s param%s, %d slot%s, %d upvalue%s, ",
	(int)(f->numparams),f->is_vararg?"+":"",_SS(f->numparams),
	_S(f->maxstacksize),_S(f->sizeupvalues));
 printf("%d local%s, %d constant%s, %d function%s\n",
	_S(f->sizelocvars),_S(f->sizek),_S(f->sizep));
}

static void _PrintDebug(const _Proto* f)
{
 int i,n;
 n=f->sizek;
 printf("constants (%d) for %p:\n",n,_VOID(f));
 for (i=0; i<n; i++)
 {
  printf("\t%d\t",i+1);
  _PrintConstant(f,i);
  printf("\n");
 }
 n=f->sizelocvars;
 printf("locals (%d) for %p:\n",n,_VOID(f));
 for (i=0; i<n; i++)
 {
  printf("\t%d\t%s\t%d\t%d\n",
  i,_getstr(f->locvars[i].varname),f->locvars[i].startpc+1,f->locvars[i].endpc+1);
 }
 n=f->sizeupvalues;
 printf("upvalues (%d) for %p:\n",n,_VOID(f));
 for (i=0; i<n; i++)
 {
  printf("\t%d\t%s\t%d\t%d\n",
  i,_UPVALNAME(i),f->upvalues[i].instack,f->upvalues[i].idx);
 }
}

static void _PrintFunction(const _Proto* f, int full)
{
 int i,n=f->sizep;
 _PrintHeader(f);
 _PrintCode(f);
 if (full) _PrintDebug(f);
 for (i=0; i<n; i++) _PrintFunction(f->p[i],full);
}
