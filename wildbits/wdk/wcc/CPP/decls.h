/* decls.h - wcpp, the preprocessor: every function it defines, declared
 * (step 33, D72). Made by harness/mkdecls.py, which says why; plain
 * K&R declarations, so the 6809 build reads them too. */
#ifndef DECLS_H
#define DECLS_H

extern int _inline();
extern macro *addmac();
extern int an();
extern int chkpost();
extern char *copystr();
extern int delmac();
extern int dirblanks();
extern int docond();
extern int dodefine();
extern int doelif();
extern int doelse();
extern int doerr();
extern int doerror();
extern int doifdef();
extern int doinclude();
extern int doliner();
extern int dowarning();
extern int dumpmac();
extern int errexit();
extern int error();
extern int eval();
extern int fatal();
extern int findcmd();
extern macro *findmac();
extern int gch();
extern int getfile();
extern int getline1();
extern int getsym();
extern int getword();
extern char *grab();
extern int hash();
extern int ishex();
extern int isoct();
extern int isop();
extern int lerror();
extern int lwarning();
extern char *makename();
extern int need();
extern int newline();
extern char *nextname();
extern int number();
extern int nxtch();
extern long parsexp();
extern int preinit();
extern long primary();
extern int printmac();
extern int pstr();
extern int putesc();
extern int qstr();
extern int quoexp();
extern int redefmac();
extern macdef *revlist();
extern char *savestr();
extern int scan();
extern char *setfile();
extern int setline();
extern int skipsp();
extern int stamp();
extern int supergch();
extern char *sysdrive();
extern int unstack();
extern int warning();

#endif /* DECLS_H */
