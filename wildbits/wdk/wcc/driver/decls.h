/* decls.h - wcc, the compiler driver: every function it defines, declared
 * (step 33, D72). Made by harness/mkdecls.py, which says why; plain
 * K&R declarations, so the 6809 build reads them too. */
#ifndef DECLS_H
#define DECLS_H

extern int argsfile();
extern int chgsuff();
extern char *chkccdev();
extern int cleanup();
extern int dummy();
extern int findsuff();
extern int logo();
extern int runit();
extern int runpipe();
extern int splcat();
extern int trap();
extern int trmcat();
extern int usage();

#endif /* DECLS_H */
