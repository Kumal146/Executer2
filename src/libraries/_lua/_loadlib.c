/*
** $Id: loadlib.c,v 1.126 2015/02/16 13:14:33 roberto Exp $
** Dynamic library loader for Lua
** See Copyright Notice in lua.h
**
** This module contains an implementation of loadlib for Unix systems
** that have dlfcn, an implementation for Windows, and a stub for other
** systems.
*/

#define _loadlib_c
#define _LUA_LIB

#include "_lprefix.h"


#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "_lua.h"

#include "_lauxlib.h"
#include "_lualib.h"


/*
** _LUA_PATH_VAR and _LUA_CPATH_VAR are the names of the environment
** variables that Lua _check to set its paths.
*/
#if !defined(_LUA_PATH_VAR)
#define _LUA_PATH_VAR	"LUA_PATH"
#endif

#if !defined(_LUA_CPATH_VAR)
#define _LUA_CPATH_VAR	"LUA_CPATH"
#endif

#define _LUA_PATHSUFFIX		"_" _LUA_VERSION_MAJOR "_" _LUA_VERSION_MINOR

#define _LUA_PATHVARVERSION		_LUA_PATH_VAR _LUA_PATHSUFFIX
#define _LUA_CPATHVARVERSION		_LUA_CPATH_VAR _LUA_PATHSUFFIX

/*
** _LUA_PATH_SEP is the character that separates templates in a path.
** _LUA_PATH_MARK is the string that marks the substitution points in a
** template.
** _LUA_EXEC_DIR in a Windows path is replaced by the executable's
** directory.
** _LUA_IGMARK is a mark to ignore all before it when building the
** luaopen_ function name.
*/
#if !defined (_LUA_PATH_SEP)
#define _LUA_PATH_SEP		";"
#endif
#if !defined (_LUA_PATH_MARK)
#define _LUA_PATH_MARK		"?"
#endif
#if !defined (_LUA_EXEC_DIR)
#define _LUA_EXEC_DIR		"!"
#endif
#if !defined (_LUA_IGMARK)
#define _LUA_IGMARK		"-"
#endif


/*
** _LUA_CSUBSEP is the character that replaces dots in submodule names
** when searching for a C loader.
** __LUA_LSUBSEP is the character that replaces dots in submodule names
** when searching for a Lua loader.
*/
#if !defined(_LUA_CSUBSEP)
#define _LUA_CSUBSEP		_LUA_DIRSEP
#endif

#if !defined(__LUA_LSUBSEP)
#define __LUA_LSUBSEP		_LUA_DIRSEP
#endif


/* prefix for open functions in C libraries */
#define _LUA_POF		"luaopen_"

/* separator for open functions in C libraries */
#define _LUA_OFSEP	"_"


/*
** unique key for table in the registry that keeps handles
** for all loaded C libraries
*/
static const int _CLIBS = 0;

#define _LIB_FAIL	"open"

#define _setprogdir(L)		((void)0)


/*
** system-dependent functions
*/

/*
** unload library 'lib'
*/
static void _lsys_unloadlib (void *lib);

/*
** load C library in file 'path'. If 'seeglb', load with all names in
** the library global.
** Returns the library; in case of _error, returns NULL plus an
** _error string in the stack.
*/
static void *_lsys_load (_lua_State *L, const char *path, int seeglb);

/*
** Try to find a function named 'sym' in library 'lib'.
** Returns the function; in case of _error, returns NULL plus an
** _error string in the stack.
*/
static _lua_CFunction _lsys_sym (_lua_State *L, void *lib, const char *sym);




#if defined(_LUA_USE_DLOPEN)	/* { */
/*
** {========================================================================
** This is an implementation of loadlib based on the dlfcn interface.
** The dlfcn interface is available in Linux, SunOS, Solaris, IRIX, FreeBSD,
** NetBSD, AIX 4.2, HPUX 11, and  probably most other Unix flavors, at least
** as an emulation layer on top of native functions.
** =========================================================================
*/

#include <dlfcn.h>

/*
** Macro to convert pointer-to-void* to pointer-to-function. This _cast
** is undefined according to ISO C, but POSIX assumes that it works.
** (The '__extension__' in gnu compilers is only to avoid warnings.)
*/
#if defined(__GNUC__)
#define _cast_func(p) (__extension__ (_lua_CFunction)(p))
#else
#define _cast_func(p) ((_lua_CFunction)(p))
#endif


static void _lsys_unloadlib (void *lib) {
  dlclose(lib);
}


static void *_lsys_load (_lua_State *L, const char *path, int seeglb) {
  void *lib = dlopen(path, RTLD_NOW | (seeglb ? RTLD_GLOBAL : RTLD_LOCAL));
  if (lib == NULL) lua_pushstring(L, dlerror());
  return lib;
}


static _lua_CFunction _lsys_sym (_lua_State *L, void *lib, const char *sym) {
  _lua_CFunction f = _cast_func(dlsym(lib, sym));
  if (f == NULL) lua_pushstring(L, dlerror());
  return f;
}

/* }====================================================== */



#elif defined(_LUA_DL_DLL)	/* }{ */
/*
** {======================================================================
** This is an implementation of loadlib for Windows using native functions.
** =======================================================================
*/

#include <windows.h>

#undef _setprogdir

/*
** optional flags for LoadLibraryEx
*/
#if !defined(_LUA_LLE_FLAGS)
#define _LUA_LLE_FLAGS	0
#endif


static void _setprogdir (_lua_State *L) {
  char buff[MAX_PATH + 1];
  char *lb;
  DWORD nsize = sizeof(buff)/sizeof(char);
  DWORD n = GetModuleFileNameA(NULL, buff, nsize);
  if (n == 0 || n == nsize || (lb = strrchr(buff, '\\')) == NULL)
    _luaL_error(L, "unable to get ModuleFileName");
  else {
    *lb = '\0';
    _luaL_gsub(L, _lua_tostring(L, -1), _LUA_EXEC_DIR, buff);
    _lua_remove(L, -2);  /* remove original string */
  }
}


static void _pusherror (_lua_State *L) {
  int _error = GetLastError();
  char buffer[128];
  if (FormatMessageA(FORMAT_MESSAGE_IGNORE_INSERTS | FORMAT_MESSAGE_FROM_SYSTEM,
      NULL, _error, 0, buffer, sizeof(buffer)/sizeof(char), NULL))
    _lua_pushstring(L, buffer);
  else
    _lua_pushfstring(L, "system _error %d\n", _error);
}

static void _lsys_unloadlib (void *lib) {
  FreeLibrary((HMODULE)lib);
}


static void *_lsys_load (_lua_State *L, const char *path, int seeglb) {
  HMODULE lib = LoadLibraryExA(path, NULL, _LUA_LLE_FLAGS);
  (void)(seeglb);  /* not used: symbols are 'global' by default */
  if (lib == NULL) _pusherror(L);
  return lib;
}


static _lua_CFunction _lsys_sym (_lua_State *L, void *lib, const char *sym) {
  _lua_CFunction f = (_lua_CFunction)GetProcAddress((HMODULE)lib, sym);
  if (f == NULL) _pusherror(L);
  return f;
}

/* }====================================================== */


#else				/* }{ */
/*
** {======================================================
** Fallback for other systems
** =======================================================
*/

#undef _LIB_FAIL
#define _LIB_FAIL	"absent"


#define _DLMSG	"dynamic libraries not enabled; _check your Lua installation"


static void _lsys_unloadlib (void *lib) {
  (void)(lib);  /* not used */
}


static void *_lsys_load (_lua_State *L, const char *path, int seeglb) {
  (void)(path); (void)(seeglb);  /* not used */
  _lua_pushliteral(L, _DLMSG);
  return NULL;
}


static _lua_CFunction _lsys_sym (_lua_State *L, void *lib, const char *sym) {
  (void)(lib); (void)(sym);  /* not used */
  _lua_pushliteral(L, _DLMSG);
  return NULL;
}

/* }====================================================== */
#endif				/* } */


/*
** return registry._CLIBS[path]
*/
static void *_checkclib (_lua_State *L, const char *path) {
  void *plib;
  _lua_rawgetp(L, _LUA_REGISTRYINDEX, &_CLIBS);
  _lua_getfield(L, -1, path);
  plib = _lua_touserdata(L, -1);  /* plib = _CLIBS[path] */
  _lua_pop(L, 2);  /* pop _CLIBS table and 'plib' */
  return plib;
}


/*
** registry._CLIBS[path] = plib        -- for queries
** registry._CLIBS[#_CLIBS + 1] = plib  -- also keep a list of all libraries
*/
static void _addtoclib (_lua_State *L, const char *path, void *plib) {
  _lua_rawgetp(L, _LUA_REGISTRYINDEX, &_CLIBS);
  _lua_pushlightuserdata(L, plib);
  _lua_pushvalue(L, -1);
  _lua_setfield(L, -3, path);  /* _CLIBS[path] = plib */
  _lua_rawseti(L, -2, _luaL_len(L, -2) + 1);  /* _CLIBS[#_CLIBS + 1] = plib */
  _lua_pop(L, 1);  /* pop _CLIBS table */
}


/*
** __gc tag method for _CLIBS table: calls '_lsys_unloadlib' for all lib
** handles in list _CLIBS
*/
static int _gctm (_lua_State *L) {
  _lua_Integer n = _luaL_len(L, 1);
  for (; n >= 1; n--) {  /* for each handle, in reverse order */
    _lua_rawgeti(L, 1, n);  /* get handle _CLIBS[n] */
    _lsys_unloadlib(_lua_touserdata(L, -1));
    _lua_pop(L, 1);  /* pop handle */
  }
  return 0;
}



/* _error codes for '_lookforfunc' */
#define _ERRLIB		1
#define _ERRFUNC		2

/*
** Look for a C function named 'sym' in a dynamically loaded library
** 'path'.
** First, _check whether the library is already loaded; if not, try
** to load it.
** Then, if 'sym' is '*', return true (as library has been loaded).
** Otherwise, look for symbol 'sym' in the library and push a
** C function with that symbol.
** Return 0 and 'true' or a function in the stack; in case of
** errors, return an _error code and an _error message in the stack.
*/
static int _lookforfunc (_lua_State *L, const char *path, const char *sym) {
  void *reg = _checkclib(L, path);  /* _check loaded C libraries */
  if (reg == NULL) {  /* must load library? */
    reg = _lsys_load(L, path, *sym == '*');  /* global symbols if 'sym'=='*' */
    if (reg == NULL) return _ERRLIB;  /* unable to load library */
    _addtoclib(L, path, reg);
  }
  if (*sym == '*') {  /* loading only library (no function)? */
    _lua_pushboolean(L, 1);  /* return 'true' */
    return 0;  /* no errors */
  }
  else {
    _lua_CFunction f = _lsys_sym(L, reg, sym);
    if (f == NULL)
      return _ERRFUNC;  /* unable to find function */
    _lua_pushcfunction(L, f);  /* else create new function */
    return 0;  /* no errors */
  }
}


static int _ll_loadlib (_lua_State *L) {
  const char *path = _luaL_checkstring(L, 1);
  const char *init = _luaL_checkstring(L, 2);
  int stat = _lookforfunc(L, path, init);
  if (stat == 0)  /* no errors? */
    return 1;  /* return the loaded function */
  else {  /* _error; _error message is on stack top */
    _lua_pushnil(L);
    _lua_insert(L, -2);
    _lua_pushstring(L, (stat == _ERRLIB) ?  _LIB_FAIL : "init");
    return 3;  /* return nil, _error message, and where */
  }
}



/*
** {======================================================
** 'require' function
** =======================================================
*/


static int _readable (const char *filename) {
  FILE *f = fopen(filename, "r");  /* try to open file */
  if (f == NULL) return 0;  /* open failed */
  fclose(f);
  return 1;
}


static const char *_pushnexttemplate (_lua_State *L, const char *path) {
  const char *l;
  while (*path == *_LUA_PATH_SEP) path++;  /* skip separators */
  if (*path == '\0') return NULL;  /* no more templates */
  l = strchr(path, *_LUA_PATH_SEP);  /* find _next separator */
  if (l == NULL) l = path + strlen(path);
  _lua_pushlstring(L, path, l - path);  /* template */
  return l;
}


static const char *_searchpath (_lua_State *L, const char *name,
                                             const char *path,
                                             const char *sep,
                                             const char *dirsep) {
  _luaL_Buffer msg;  /* to build _error message */
  _luaL_buffinit(L, &msg);
  if (*sep != '\0')  /* non-empty separator? */
    name = _luaL_gsub(L, name, sep, dirsep);  /* replace it by 'dirsep' */
  while ((path = _pushnexttemplate(L, path)) != NULL) {
    const char *filename = _luaL_gsub(L, _lua_tostring(L, -1),
                                     _LUA_PATH_MARK, name);
    _lua_remove(L, -2);  /* remove path template */
    if (_readable(filename))  /* does file exist and is _readable? */
      return filename;  /* return that file name */
    _lua_pushfstring(L, "\n\tno file '%s'", filename);
    _lua_remove(L, -2);  /* remove file name */
    _luaL_addvalue(&msg);  /* concatenate _error msg. entry */
  }
  _luaL_pushresult(&msg);  /* create _error message */
  return NULL;  /* not found */
}


static int _ll_searchpath (_lua_State *L) {
  const char *f = _searchpath(L, _luaL_checkstring(L, 1),
                                _luaL_checkstring(L, 2),
                                _luaL_optstring(L, 3, "."),
                                _luaL_optstring(L, 4, _LUA_DIRSEP));
  if (f != NULL) return 1;
  else {  /* _error message is on top of the stack */
    _lua_pushnil(L);
    _lua_insert(L, -2);
    return 2;  /* return nil + _error message */
  }
}


static const char *_findfile (_lua_State *L, const char *name,
                                           const char *pname,
                                           const char *dirsep) {
  const char *path;
  _lua_getfield(L, _lua_upvalueindex(1), pname);
  path = _lua_tostring(L, -1);
  if (path == NULL)
    _luaL_error(L, "'package.%s' must be a string", pname);
  return _searchpath(L, name, path, ".", dirsep);
}


static int _checkload (_lua_State *L, int stat, const char *filename) {
  if (stat) {  /* module loaded successfully? */
    _lua_pushstring(L, filename);  /* will be 2nd argument to module */
    return 2;  /* return open function and file name */
  }
  else
    return _luaL_error(L, "_error loading module '%s' from file '%s':\n\t%s",
                          _lua_tostring(L, 1), filename, _lua_tostring(L, -1));
}


static int _searcher_Lua (_lua_State *L) {
  const char *filename;
  const char *name = _luaL_checkstring(L, 1);
  filename = _findfile(L, name, "path", __LUA_LSUBSEP);
  if (filename == NULL) return 1;  /* module not found in this path */
  return _checkload(L, (_luaL_loadfile(L, filename) == _LUA_OK), filename);
}


/*
** Try to find a load function for module 'modname' at file 'filename'.
** First, change '.' to '_' in 'modname'; then, if 'modname' has
** the form X-Y (that is, it has an "ignore mark"), build a function
** name "luaopen_X" and look for it. (For compatibility, if that
** fails, it also tries "luaopen_Y".) If there is no ignore mark,
** look for a function named "luaopen_modname".
*/
static int _loadfunc (_lua_State *L, const char *filename, const char *modname) {
  const char *openfunc;
  const char *mark;
  modname = _luaL_gsub(L, modname, ".", _LUA_OFSEP);
  mark = strchr(modname, *_LUA_IGMARK);
  if (mark) {
    int stat;
    openfunc = _lua_pushlstring(L, modname, mark - modname);
    openfunc = _lua_pushfstring(L, _LUA_POF"%s", openfunc);
    stat = _lookforfunc(L, filename, openfunc);
    if (stat != _ERRFUNC) return stat;
    modname = mark + 1;  /* else go ahead and try old-style name */
  }
  openfunc = _lua_pushfstring(L, _LUA_POF"%s", modname);
  return _lookforfunc(L, filename, openfunc);
}


static int _searcher_C (_lua_State *L) {
  const char *name = _luaL_checkstring(L, 1);
  const char *filename = _findfile(L, name, "cpath", _LUA_CSUBSEP);
  if (filename == NULL) return 1;  /* module not found in this path */
  return _checkload(L, (_loadfunc(L, filename, name) == 0), filename);
}


static int _searcher_Croot (_lua_State *L) {
  const char *filename;
  const char *name = _luaL_checkstring(L, 1);
  const char *p = strchr(name, '.');
  int stat;
  if (p == NULL) return 0;  /* is root */
  _lua_pushlstring(L, name, p - name);
  filename = _findfile(L, _lua_tostring(L, -1), "cpath", _LUA_CSUBSEP);
  if (filename == NULL) return 1;  /* root not found */
  if ((stat = _loadfunc(L, filename, name)) != 0) {
    if (stat != _ERRFUNC)
      return _checkload(L, 0, filename);  /* real _error */
    else {  /* open function not found */
      _lua_pushfstring(L, "\n\tno module '%s' in file '%s'", name, filename);
      return 1;
    }
  }
  _lua_pushstring(L, filename);  /* will be 2nd argument to module */
  return 2;
}


static int _searcher_preload (_lua_State *L) {
  const char *name = _luaL_checkstring(L, 1);
  _lua_getfield(L, _LUA_REGISTRYINDEX, "_PRELOAD");
  if (_lua_getfield(L, -1, name) == _LUA_TNIL)  /* not found? */
    _lua_pushfstring(L, "\n\tno _field package.preload['%s']", name);
  return 1;
}


static void _findloader (_lua_State *L, const char *name) {
  int i;
  _luaL_Buffer msg;  /* to build _error message */
  _luaL_buffinit(L, &msg);
  /* push 'package.searchers' to index 3 in the stack */
  if (_lua_getfield(L, _lua_upvalueindex(1), "searchers") != _LUA_TTABLE)
    _luaL_error(L, "'package.searchers' must be a table");
  /*  iterate over available searchers to find a loader */
  for (i = 1; ; i++) {
    if (_lua_rawgeti(L, 3, i) == _LUA_TNIL) {  /* no more searchers? */
      _lua_pop(L, 1);  /* remove nil */
      _luaL_pushresult(&msg);  /* create _error message */
      _luaL_error(L, "module '%s' not found:%s", name, _lua_tostring(L, -1));
    }
    _lua_pushstring(L, name);
    _lua_call(L, 1, 2);  /* call it */
    if (_lua_isfunction(L, -2))  /* did it find a loader? */
      return;  /* module loader found */
    else if (_lua_isstring(L, -2)) {  /* searcher returned _error message? */
      _lua_pop(L, 1);  /* remove extra return */
      _luaL_addvalue(&msg);  /* concatenate _error message */
    }
    else
      _lua_pop(L, 2);  /* remove both returns */
  }
}


static int _ll_require (_lua_State *L) {
  const char *name = _luaL_checkstring(L, 1);
  _lua_settop(L, 1);  /* _LOADED table will be at index 2 */
  _lua_getfield(L, _LUA_REGISTRYINDEX, "_LOADED");
  _lua_getfield(L, 2, name);  /* _LOADED[name] */
  if (_lua_toboolean(L, -1))  /* is it there? */
    return 1;  /* package is already loaded */
  /* else must load package */
  _lua_pop(L, 1);  /* remove '_getfield' result */
  _findloader(L, name);
  _lua_pushstring(L, name);  /* pass name as argument to module loader */
  _lua_insert(L, -2);  /* name is 1st argument (before search data) */
  _lua_call(L, 2, 1);  /* run loader to load module */
  if (!_lua_isnil(L, -1))  /* non-nil return? */
    _lua_setfield(L, 2, name);  /* _LOADED[name] = returned value */
  if (_lua_getfield(L, 2, name) == _LUA_TNIL) {   /* module set no value? */
    _lua_pushboolean(L, 1);  /* use true as result */
    _lua_pushvalue(L, -1);  /* extra copy to be returned */
    _lua_setfield(L, 2, name);  /* _LOADED[name] = true */
  }
  return 1;
}

/* }====================================================== */



/*
** {======================================================
** 'module' function
** =======================================================
*/
#if defined(_LUA_COMPAT_MODULE)

/*
** changes the environment variable of calling function
*/
static void _set_env (_lua_State *L) {
  _lua_Debug ar;
  if (lua_getstack(L, 1, &ar) == 0 ||
      lua_getinfo(L, "f", &ar) == 0 ||  /* get calling function */
      lua_iscfunction(L, -1))
    luaL_error(L, "'module' not called from a Lua function");
  lua_pushvalue(L, -2);  /* copy new environment table to top */
  lua_setupvalue(L, -2, 1);
  _lua_pop(L, 1);  /* remove function */
}


static void _dooptions (_lua_State *L, int n) {
  int i;
  for (i = 2; i <= n; i++) {
    if (_lua_isfunction(L, i)) {  /* avoid 'calling' extra info. */
      lua_pushvalue(L, i);  /* get option (a function) */
      lua_pushvalue(L, -2);  /* module */
      _lua_call(L, 1, 0);
    }
  }
}


static void _modinit (_lua_State *L, const char *modname) {
  const char *dot;
  lua_pushvalue(L, -1);
  lua_setfield(L, -2, "_M");  /* module._M = module */
  lua_pushstring(L, modname);
  lua_setfield(L, -2, "_NAME");
  dot = strrchr(modname, '.');  /* look for last dot in module name */
  if (dot == NULL) dot = modname;
  else dot++;
  /* set _PACKAGE as package name (full module name minus last part) */
  lua_pushlstring(L, modname, dot - modname);
  lua_setfield(L, -2, "_PACKAGE");
}


static int _ll_module (_lua_State *L) {
  const char *modname = _luaL_checkstring(L, 1);
  int lastarg = lua_gettop(L);  /* last parameter */
  _luaL_pushmodule(L, modname, 1);  /* get/create module table */
  /* _check whether table already has a _NAME _field */
  if (lua_getfield(L, -1, "_NAME") != _LUA_TNIL)
    _lua_pop(L, 1);  /* table is an initialized module */
  else {  /* no; initialize it */
    _lua_pop(L, 1);
    _modinit(L, modname);
  }
  lua_pushvalue(L, -1);
  _set_env(L);
  _dooptions(L, lastarg);
  return 1;
}


static int _ll_seeall (_lua_State *L) {
  luaL_checktype(L, 1, _LUA_TTABLE);
  if (!lua_getmetatable(L, 1)) {
    lua_createtable(L, 0, 1); /* create new metatable */
    lua_pushvalue(L, -1);
    lua_setmetatable(L, 1);
  }
  _lua_pushglobaltable(L);
  lua_setfield(L, -2, "__index");  /* mt.__index = _G */
  return 0;
}

#endif
/* }====================================================== */



/* auxiliary mark (for internal use) */
#define _AUXMARK		"\1"


/*
** return registry.LUA_NOENV as a boolean
*/
static int _noenv (_lua_State *L) {
  int b;
  _lua_getfield(L, _LUA_REGISTRYINDEX, "LUA_NOENV");
  b = _lua_toboolean(L, -1);
  _lua_pop(L, 1);  /* remove value */
  return b;
}


static void _setpath (_lua_State *L, const char *fieldname, const char *envname1,
                                   const char *envname2, const char *def) {
  const char *path = getenv(envname1);
  if (path == NULL)  /* no environment variable? */
    path = getenv(envname2);  /* try alternative name */
  if (path == NULL || _noenv(L))  /* no environment variable? */
    _lua_pushstring(L, def);  /* use default */
  else {
    /* replace ";;" by ";_AUXMARK;" and then _AUXMARK by default path */
    path = _luaL_gsub(L, path, _LUA_PATH_SEP _LUA_PATH_SEP,
                              _LUA_PATH_SEP _AUXMARK _LUA_PATH_SEP);
    _luaL_gsub(L, path, _AUXMARK, def);
    _lua_remove(L, -2);
  }
  _setprogdir(L);
  _lua_setfield(L, -2, fieldname);
}


static const _luaL_Reg _pk_funcs[] = {
  {"loadlib", _ll_loadlib},
  {"searchpath", _ll_searchpath},
#if defined(_LUA_COMPAT_MODULE)
  {"seeall", _ll_seeall},
#endif
  /* placeholders */
  {"preload", NULL},
  {"cpath", NULL},
  {"path", NULL},
  {"searchers", NULL},
  {"loaded", NULL},
  {NULL, NULL}
};


static const _luaL_Reg _ll_funcs[] = {
#if defined(_LUA_COMPAT_MODULE)
  {"module", _ll_module},
#endif
  {"require", _ll_require},
  {NULL, NULL}
};


static void _createsearcherstable (_lua_State *L) {
  static const _lua_CFunction searchers[] =
    {_searcher_preload, _searcher_Lua, _searcher_C, _searcher_Croot, NULL};
  int i;
  /* create 'searchers' table */
  _lua_createtable(L, sizeof(searchers)/sizeof(searchers[0]) - 1, 0);
  /* fill it with pre-defined searchers */
  for (i=0; searchers[i] != NULL; i++) {
    _lua_pushvalue(L, -2);  /* set 'package' as upvalue for all searchers */
    _lua_pushcclosure(L, searchers[i], 1);
    _lua_rawseti(L, -2, i+1);
  }
#if defined(_LUA_COMPAT_LOADERS)
  lua_pushvalue(L, -1);  /* make a copy of 'searchers' table */
  lua_setfield(L, -3, "loaders");  /* put it in _field 'loaders' */
#endif
  _lua_setfield(L, -2, "searchers");  /* put it in _field 'searchers' */
}


/*
** create table _CLIBS to keep track of loaded C libraries,
** setting a finalizer to close all libraries when closing state.
*/
static void _createclibstable (_lua_State *L) {
  _lua_newtable(L);  /* create _CLIBS table */
  _lua_createtable(L, 0, 1);  /* create metatable for _CLIBS */
  _lua_pushcfunction(L, _gctm);
  _lua_setfield(L, -2, "__gc");  /* set finalizer for _CLIBS table */
  _lua_setmetatable(L, -2);
  _lua_rawsetp(L, _LUA_REGISTRYINDEX, &_CLIBS);  /* set _CLIBS table in registry */
}


_LUAMOD_API int _luaopen_package (_lua_State *L) {
  _createclibstable(L);
  _luaL_newlib(L, _pk_funcs);  /* create 'package' table */
  _createsearcherstable(L);
  /* set _field 'path' */
  _setpath(L, "path", _LUA_PATHVARVERSION, _LUA_PATH_VAR, _LUA_PATH_DEFAULT);
  /* set _field 'cpath' */
  _setpath(L, "cpath", _LUA_CPATHVARVERSION, _LUA_CPATH_VAR, _LUA_CPATH_DEFAULT);
  /* store config information */
  _lua_pushliteral(L, _LUA_DIRSEP "\n" _LUA_PATH_SEP "\n" _LUA_PATH_MARK "\n"
                     _LUA_EXEC_DIR "\n" _LUA_IGMARK "\n");
  _lua_setfield(L, -2, "config");
  /* set _field 'loaded' */
  _luaL_getsubtable(L, _LUA_REGISTRYINDEX, "_LOADED");
  _lua_setfield(L, -2, "loaded");
  /* set _field 'preload' */
  _luaL_getsubtable(L, _LUA_REGISTRYINDEX, "_PRELOAD");
  _lua_setfield(L, -2, "preload");
  _lua_pushglobaltable(L);
  _lua_pushvalue(L, -2);  /* set 'package' as upvalue for _next lib */
  _luaL_setfuncs(L, _ll_funcs, 1);  /* open lib into global table */
  _lua_pop(L, 1);  /* pop global table */
  return 1;  /* return 'package' table */
}

