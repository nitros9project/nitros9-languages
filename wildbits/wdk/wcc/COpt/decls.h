/* decls.h - wco68, the optimiser: every function it defines, declared
 * (step 33, D72). Made by harness/mkdecls.py, which says why; plain
 * K&R declarations, so the 6809 build reads them too. */
#ifndef DECLS_H
#define DECLS_H

extern char *argcopy();
extern int asmcopy();
extern H bank_alloc();
extern int bank_blocks();
extern int bank_done();
extern int bank_map();
extern char *bank_ptr();
extern H bank_static();
extern int dbgaction();
extern int delete();
extern int duplrefs();
extern int duplsrch();
extern int endsect();
extern int estimate();
extern H findlabel();
extern int fixcond();
extern int freearg();
extern int freechain();
extern int freelabel();
extern char *grab();
extern int hash();
extern int insinit();
extern H insins();
extern H inslabel();
extern int insref();
extern int labelinit();
extern char *lgets();
extern int lhash();
extern int loadfile();
extern int match();
extern int matchcpy();
extern int mnemix();
extern int movlab();
extern H newarg();
extern char *newbra();
extern H newchain();
extern H newins();
extern H newlabel();
extern int optimise();
extern int optinit();
extern char *parse();
extern int percent();
extern int prtins();
extern int remins();
extern int remref();
extern int retadd();
extern int retrem();
extern int setarg();
extern char **srchmnem();
extern char *strinst();
extern H talloc();
extern int tfreerec();

#ifndef _OS9
extern void finddupl();
extern void fix();
extern void optim();
#endif /* !_OS9 */

#endif /* DECLS_H */
