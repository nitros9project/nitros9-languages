/*
    Modification history for declare.c:
        23-May-83       Handle direct initializers.
        25-May-83       Make initstruct pointers be DIRECT.
                        Better use of register variables.
        14-Apr-84 LAC   Conversion for UNIX.
        11-Feb-86 LAC   fixed array subscript ordering bug.
*/

#include "cj.h"
#include "ir.h"
#define  MPOINT 1

#ifdef USE_YREG
# define MAXREG	2
#else
# define MAXREG	1
#endif

/**********************************
 *                                *
 *  declarations and definitions  *
 *                                *
 **********************************/

static direct int reguse;
static direct struct initstruct *initlist,*initlast,*initfree;
int ininit;     /* block() is compiling the initialisers: a const local's
                 * own = is no assignment to refuse (optim.c noconst, D134) */

/* D134: a declaration whose specifiers say const makes its object const
 * when the object is a value, an array of them or a struct: "const char
 * *s" is a pointer that may change (its chars may not, unchecked) */
static conmark(s,t)
SYM s;
register int t;
{
    while (isary(t)) t = decref(t);
    if ((t & XTYPE) == 0) qualset(s,qualget(s) | QCONST);
}

#ifdef FUNCNAME
direct int fnline;
#endif

/* step 34, C89: the depth of prototype lists being read, and whether the
 * file-level one just read had a parameter without a name */
static int pdepth, protononame;
extern int initeq;      /* inits.c */

/* step 34: the function being compiled, and the static buffer its struct
 * value is returned in (doreturn, stats.c) */
SYM curfunc, retbuf;

extern int autoinit;    /* C99's run-time elements (inits.c, D93) */
extern expnode *autoelts;

/* -m (CMOC's convention, D90): a function returning a long gets the
 * address to store it at as a hidden first parameter; doreturn (stats.c)
 * makes "return e;" "*rethid = e;" */
SYM rethid;

/* step 34, C89: the declaration settype() just read was an enum, which
 * needs no declarator ("enum color { RED, GREEN };") */
static int enumdecl;

/* step 34: CMOC's "asm" (1) and "__norts__" (2) before a function
 * definition (nitros9-c-libs' printf.c): its body is asm statements, so
 * no prologue, no epilogue, and an rts unless __norts__ */
static int asmfn;


/* no pointer and no function in type t (D90) */
static
noptr(t)
register int t;
{
    for ( ; t & XTYPE; t = decref(t))
        if ((t & XTYPE) != ARRAY) return 0;
    return 1;
}


extdef()
{
    register SYM ptr;
    register symrec *p;
    SYM ptemp;
    CELL dimptr, tdp;
    int size,ssize,tsc,sclass,type,temp,isconst,isvolat;
    CELL eptr;

    while (sym == RBRACE) {
        error(M_TOO_MANY_BRACKETS);
        getsym();
    }

    if (sym == LBRACE) {
        error(M_FUNCTION_HEADER_MISSING);
        block(0);
        clear(&labelist);
        getsym();
        return;
    }

    for (asmfn = 0; sym == KEYWORD && (symval == ASMK || symval == NORTSK);
            getsym())
        asmfn |= (symval == ASMK) ? 1 : 2;

    switch (sclass = setclass()) {
        case REG:
        case AUTO:
            storerr();
        case 0:
            sclass = EXTDEF;
    }

    if ((type = settype(&size,&dimptr,&eptr)) == UNDECL) type = INT;
    isconst = qconst;   /* const among the specifiers (D90) */
    isvolat = qvol;     /* an initialiser's '{' clears qvol */

#ifdef FUNCNAME
     fnline = symline;
#endif
    for ( ; ; ) {
        tdp = dimptr;
        temp = declarator(&ptemp,&tdp,type);
        ptr = ptemp;     /* decl ptr to register */

        if (ptr == 0) {
            /* C89: "struct tag;" declares an incomplete struct (step 34) */
            if (temp != STRUCT && temp != UNION && temp != USTRUCT
                    && !enumdecl) identerr();
            goto next;
        }
/*
        if(isftn(temp))
            tsc = (sym==COMMA || sym==SEMICOL) ? EXTERN : EXTDEF;
        else tsc=sclass;
*/
        tsc = isftn(temp) ? ((sym == COMMA || sym == SEMICOL) ? EXTERN
                                                        : EXTDEF) : sclass;
        /* step 34: a prototype is a definition only before '{'; after an
         * error in it, not taking the following declarations as K&R
         * parameter declarations (one error, not one per line to the
         * next '{') */
        if (isftn(temp) && tsc == EXTDEF && sym != LBRACE
                && tdp && car(tdp)) {
            clear(&arglist);
            if (need(SEMICOL)) junk();
            return;
        }

        if (isvolat || qvol) volset(ptr,1);  /* qvol: "* volatile p" */
        if (isconst && tsc != TYPEDEF) conmark(ptr,temp);
        if (SG_TYPE(ptr) != UNDECL) {
            if (check_same(ptr,temp,eptr,tdp)) ;
            else if (tsc != EXTERN) {
                p = SYMP(ptr);
                if (p->storage != EXTERN && p->storage != EXTERND)
                    multidef();
                else {
                    p->storage = tsc;
                    if (isftn(temp)) tdp = p->dims;   /* check_same chose */
                    else p->dims = tdp;
                    p->x = eptr;
                    goto onlist;
                }
            }
        } else {
            p = SYMP(ptr);
            p->type = temp;
            p->blklev = 0;
            p->storage = tsc;
            p->x = eptr;
onlist:
            /* C89: "typedef int A[]; A a = {1, 2};" -- the initialiser sets
             * the first dimension, which must be this object's own, not
             * the typedef's shared cell (step 34) */
            if (isary(temp) && tdp && car(tdp) == 0 && sym == ASSIGN)
                tdp = withcell(tdp,0);
            ssize = sizeup(ptr,tdp,size);
            /* -m: a const object without a pointer in it, declared extern
             * or defined with a value, is in the code, as CMOC's rodata
             * (D90); OS-9 code can't hold a pointer (position independent) */
            if (mflag && isconst && noptr(temp)
                    && (tsc == EXTERN || (tsc == EXTDEF && sym == ASSIGN)))
                SP_OFFSET(ptr,INCODE);
            if (!isftn(temp)) {
                if (sym == ASSIGN) initialise(ptr,tsc,temp);
                /* C89: a typedef names a type and needs no size:
                 * "typedef struct s S;", "typedef void V;", "typedef int
                 * A[];" (step 34) */
                else if (ssize == 0 && tsc != EXTERN && tsc != TYPEDEF)
                    sizerr();
                else switch(tsc) {
                        case STATICD:
                        case STATIC:
                            extstat(ptr,ssize,(tsc == STATICD));
                            break;
                        case DIRECT:
                        case EXTDEF:
                            defglob(ptr,ssize,(tsc == DIRECT));
                            break;
                    }
                if (tsc == STATIC || tsc == STATICD)
                    SP_STORAGE(ptr,tsc == STATIC ? EXTDEF : DIRECT);
            }
        }
        if (isftn(temp)) {
            temp = decref(temp);
            if (isary(temp) || isftn(temp) || ((temp == STRUCT
                            || temp == UNION) && kflag)) {
                error(M_FUNCTION_TYPE_ERROR);
                SP_TYPE(ptr,INT | FUNCTION);
                temp = INT;
            }
            if (tsc == EXTERN) clear(&arglist);
            else {
                if (protononame) identerr();    /* a definition needs them */
                ftype = temp;
                newfunc(ptr,sclass);
                return;
            }
        }
next:
        if (sym != COMMA) break;
        getsym();
    }
    if (need(SEMICOL)) junk();
}


argdef()
{
    register SYM ptr;
    register symrec *p;
    SYM ptemp;
    CELL dimptr, tdp;
    int sclass,type,size,stemp,temp,isvolat,isconst;
    CELL eptr;

    switch (sclass = setclass()) {
        default:    error(M_ARGUMENT_STORAGE);
        case 0:     sclass = AUTO;
        case REG:   break;
    }
    if ((type = settype(&size,&dimptr,&eptr)) == UNDECL) type = INT;
    isvolat = qvol;
    isconst = qconst;

    for ( ; ; ) {
        tdp = dimptr;
        temp = declarator(&ptemp,&tdp,type);
        ptr = ptemp;        /* decl ptr to register */

        if (isftn(temp) || temp == USTRUCT || (temp == STRUCT && kflag)) {
            error(M_ARGUMENT_ERROR);    /* K&R took a union parameter, */
            goto next;                  /* as an int's 2 bytes */
        } else if (isary(temp)) {
            temp = incref(decref(temp));
            tdp = tdp ? cdr(tdp) : 0;
        }
#ifdef DOFLOATS
        else if (temp == FLOAT) temp = DOUBLE;
#endif
        if (ptr == 0) {
            identerr();
            goto next;
        }
        stemp = chkreg(sclass,temp);

        if (isvolat || qvol) volset(ptr,1);
        if (isconst) conmark(ptr,temp);
        switch ((p = SYMP(ptr))->storage) {
            case ARG:
                p->type = temp;
                p->storage = stemp;
                p->x = eptr;
                if (!sizeup(ptr,tdp,size)) sizerr();
                break;
            case AUTO:
            case REG:
                multidef();
                break;
            default:
                error(M_NOT_AN_ARGUMENT);
        }
next:
        if (sym == ASSIGN) initerr();
        if (sym != COMMA) break;
        getsym();
    }
    if (need(SEMICOL)) junk();
}


blkdef()
{
    register SYM ptr;
    register symrec *p;
    SYM ptemp;
    CELL dimptr, tdp;
    expnode *ep;
    int sclass,type,temp,size,stemp,ssize,asinit,isvolat,isconst;
    CELL eptr;
    initnode *i;
    SYM tmp;
    int c;

    asinit = 0;

    switch (sclass = setclass()) {
        case DIRECT:
            storerr();
            /* fall through to.. */
        case 0:
            sclass = AUTO;
    }
    if ((type = settype(&size,&dimptr,&eptr)) == UNDECL) type = INT;
    isvolat = qvol;
    isconst = qconst;

    for ( ; ; ) {
        tdp = dimptr;
        temp = declarator(&ptemp,&tdp,type);
        ptr = ptemp;
        if (ptr == 0) {
            /* C89: "struct tag;" declares an incomplete struct (step 34) */
            if (temp != STRUCT && temp != UNION && temp != USTRUCT
                    && !enumdecl) identerr();
            goto next;
        }
        if (isftn(temp) || sclass == EXTERN) {
            if (isvolat || qvol) volset(ptr,1);
            if (isconst) conmark(ptr,temp);
            if ((p = SYMP(ptr))->type == UNDECL){
                p->type = temp;
                p->storage = EXTERN;
                p->blklev = 0;
                p->x = eptr;
                sizeup(ptr,tdp,size);
            } else check_same(ptr,temp,eptr,tdp);
            goto next;
        }
        stemp = chkreg(sclass,temp);

        if ((p = SYMP(ptr))->type != UNDECL) {
            if (p->blklev == blklev) {
                multidef();
                goto next;
            }
            pushdown(ptr);
            p = SYMP(ptr);
        }
        if (isvolat || qvol) volset(ptr,1);
        if (isconst && stemp != TYPEDEF) conmark(ptr,temp);
        p->type = temp;
        p->storage = stemp;
        p->x = eptr;
        p->blklev = blklev;
        p->next = vlist;
        vlist = ptr;

        if (isary(temp) && tdp && car(tdp) == 0 && sym == ASSIGN)
            tdp = withcell(tdp,0);      /* its own first dimension */
        if (!(ssize = sizeup(ptr,tdp,size)) && sym != ASSIGN
                && stemp != TYPEDEF) sizerr();  /* a type needs no size */
        /* C89 (step 34): an automatic array or struct with a { } or
         * string initialiser. Its constants go into an anonymous static
         * copy (initialise(), as a static local's), and block() copies it
         * in with _strass. Read first, so "char s[] = "hi"" has its size
         * (the copy shares the dimension list) before the stack space */
        tmp = 0;
        if (sym == ASSIGN && stemp == AUTO
                && (isary(temp) || temp == STRUCT || temp == UNION)) {
            /* a char array's string must be read by initialise(), which
             * makes the lexer write it as data: its = is left there */
            if (temp == (CHAR | ARRAY) || temp == (UCHAR | ARRAY)) c = 1;
            else {
                getsym();
                c = initeq = (sym == LBRACE || sym == STRING);
            }
            if (c) {
                tmp = symanon();
                p = SYMP(tmp);
                p->type = temp;
                p->storage = STATIC;
                p->x = eptr;
                p->blklev = blklev;
                sizeup(tmp,tdp,size);
                SP_OFFSET(tmp,IR_NEWLAB());
                autostart();            /* C99's run-time elements */
                initialise(tmp,STATIC,temp);
                autoinit = 0;
                if (!(ssize = sizeup(ptr,tdp,size))) sizerr();
            } else if (isary(temp)) initerr();
            else asinit = 1;        /* struct s x = expr; */
        }
        switch (stemp) {
            case AUTO:
                stlev -= ssize;
                SP_OFFSET(ptr,stlev);
                break;
            case STATICD:
            case STATIC:
                SP_OFFSET(ptr,IR_NEWLAB());
        }

        if (tmp) {      /* the static copy, copied in by block() */
            ep = newnode(NAME,0,0,tmp,symline,symptr);
            goto addinit;
        }
        if (sym == ASSIGN || asinit) {
            if (stemp == STATIC || stemp == STATICD)
                initialise(ptr,stemp,temp);
            else {
                if (asinit) asinit = 0;     /* its = is read */
                else getsym();
                if (isary(temp)) initerr();
                else if (ep = parsexp(LEV_2)) {
addinit:
                    if (initfree) {
                        initfree = (i = initfree)->initnext;
                        i->initnext = NULL;
                    } else i = (initnode *) grab(sizeof(initnode));
                    i->initp = ep;
                    i->initname = ptr;
                    i->initelts = tmp ? autoelts : NULL;
                    if (initlist) initlast->initnext = i;
                    else initlist = i;
                    initlast = i;
                } else initerr();
            }
        } else switch(stemp) {
                case STATIC:
                case STATICD:
                    locstat(SG_OFFSET(ptr),ssize,(stemp == STATICD));
            }
next:
        if (sym != COMMA) break;
        getsym();
    }
    need(SEMICOL);
}


check_same(ptr,type,eptr,dims)
register SYM ptr;
register int type;
register CELL eptr;
CELL dims;
{
     register symrec *p = SYMP(ptr);
     CELL old, new;

     /* -m: a function called before it was declared (so an int
      * function, without a prototype), then defined void: CMOC takes it,
      * and nitros9-c-libs' cgfx (object.c's DelObj) has it; the calls
      * made return nothing anyone used (devsys D98) */
     if (mflag && p->type == (INT | FUNCTION) && type == (VOID | FUNCTION)
               && !p->dims) {
          SP_TYPE(ptr,type);
          p = SYMP(ptr);
     }
     if (p->type != type || (type == STRUCT && p->x != eptr)) {
          error(M_DECLARATION_MISMATCH);
          return TRUE;
     }
     /* a function declared again (step 34, C89): two prototypes must
      * agree; a prototype is kept when a later declaration has none, and
      * taken when an earlier one had none */
     if (isftn(type)) {
          old = SG_DIMS(ptr);
          old = old ? car(old) : 0;
          new = dims ? car(dims) : 0;
          if (old && new && !protoeq(old,new)) {
               error(M_DECLARATION_MISMATCH);
               return TRUE;
          }
          if (new && !old) SP_DIMS(ptr,dims);
     }
     return FALSE;
}


/* two prototypes' header cells: the same parameter types and "..." */
protoeq(a,b)
CELL a, b;
{
     register CELL x, y;
     SYM s, t;

     if (cdr(a) != cdr(b)) return FALSE;
     for (x = car(a), y = car(b); x && y; x = cdr(x), y = cdr(y)) {
          s = car(x);
          t = car(y);
          if (SG_TYPE(s) != SG_TYPE(t)) return FALSE;
     }
     return x == y;
}


chkreg(sclass,type)
{
    /* if the user wants a register variable
     * and it is allowed allocate one.
     */
    if (sclass == REG) {
        /* user wants a register variable */
        if (reguse < MAXREG)          /* still registers free */
            switch (type) {
                /* types allowed: int, unsigned and pointer */
                default:
                    if (!isptr(type)) break;
                    /* else fall through to... */
                case INT:
                case UNSIGN:
                    /* he can have one! */
#ifdef USE_YREG
                    return ++reguse == 1 ? UREG : YREG;
#else
                    ++reguse; return UREG;
#endif
            }
        /* otherwise make it auto - this is only called
         * inside a function or its argument declaration
         * area.
         */
        return AUTO;
    }
    /* he did not want one */
    return sclass;
}


newfunc(fptr,sclass)
SYM fptr;
{
    register SYM p1;
    register symrec *p;
    SYM p2;
    int offset,stemp,paramlev;
    char *cp;
#ifdef PROF
    int prlab;
#endif

    blklev = 1;
    curfunc = fptr;     /* step 34: for a struct return (doreturn) */
    retbuf = 0;
    IR_FUNCINIT(reguse,stlev);

    while (sym != LBRACE) argdef();

    cp = symname(fptr);

#ifdef PROF
    /* make the profiler function name string */
    if (pflag) IR_PROFNAME(cp,prlab=IR_NEWLAB());
#endif

    paramlev = 0;

    p1 = arglist;
    if (asmfn & 1) {    /* CMOC's asm function: only its name */
#ifdef FUNCNAME
        fprintf(code," ttl %.8s,%.10s,%d\n",cp,filename,fnline);
#else
        fprintf(code," ttl %.8s\n",cp);
#endif
        nlabel(cp,(sclass != STATIC));
    } else {
#ifdef REGPARMS /* FIXME: see if we can do this for static funcs */
    if (p1) {
# ifdef DEBUG
        if (dflag) {printf("newfunc node:\n"); pnode(p1);}
# endif
        switch (SG_TYPE(p1)) {
            case LONG:
            case ULONG:
# ifdef DOFLOATS
            case FLOAT:
            case DOUBLE:
# endif
                /* generate register save & stack checking */
# ifdef PROF
                IR_STARTFUNC(cp,(sclass != STATIC),0,prlab);
# else
                IR_STARTFUNC(cp,(sclass != STATIC),0);
# endif
                break;
            default:
                switch (SG_STORAGE(p1)) {
                    case UREG:
#ifdef USE_YREG
                    case YREG:
#endif
# ifdef PROF
                        IR_STARTFUNC(cp,(sclass != STATIC),SG_STORAGE(p1),prlab);
# else
                        IR_STARTFUNC(cp,(sclass != STATIC),SG_STORAGE(p1));
# endif
                        break;
                    case ARG:
                        SP_STORAGE(p1,AUTO);
                    case AUTO:
# ifdef PROF
                        IR_STARTFUNC(cp,(sclass != STATIC),DREG,prlab);
# else
                        IR_STARTFUNC(cp,(sclass != STATIC),DREG);
# endif
                        SP_OFFSET(p1,(paramlev -= 2));
                        if (SG_TYPE(p1) == CHAR || SG_TYPE(p1) == UCHAR)
                            SP_OFFSET(p1,SG_OFFSET(p1) + 1);
                        break;
                    default:
                        error(M_ARGUMENT_TYPE_IN_NEWFUNC);
                }
                p1 = SG_NEXT(p1);
        }
    } else {
# ifdef PROF
        IR_STARTFUNC(cp,(sclass != STATIC),prlab);
# else
        IR_STARTFUNC(cp,(sclass != STATIC));
# endif
    }
#else   /* !REGPARMS */
# ifdef PROF
    IR_STARTFUNC(cp,(sclass != STATIC),prlab);
# else
    IR_STARTFUNC(cp,(sclass != STATIC));
# endif
#endif
    }

    IR_STLEVSP(stlev,paramlev);
    offset = 2 + (MAXREG * 2);
    rethid = 0;
    if (mflag && (ftype == LONG || ftype == ULONG || ftype == DOUBLE
                  || ftype == STRUCT || ftype == UNION)) {
        static SYM hidsym;      /* one, in no table, for every function */

        if (!hidsym) hidsym = symanon();
        p = SYMP(rethid = hidsym);
        /* a struct's: only its value is used (structret, stats.c) */
        p->type = incref(ftype == STRUCT || ftype == UNION ? CHAR : ftype);
        p->size = POINTSIZE;
        p->storage = AUTO;
        p->blklev = 1;
        p->offset = offset;
        p->next = 0;
        offset += POINTSIZE;
    }
    while (p1) {
        int size;

        p = SYMP(p1);
        p->offset = offset;
        switch (p->type) {
            case LONG:
            case ULONG:
                size = LONGSIZE;
                break;
#ifdef  DOFLOATS
            case FLOAT:
                size = FLOATSIZE;
                break;
            case DOUBLE:
                size = DSIZE;
                break;
#endif
            case STRUCT:            /* passed whole (C89, step 34); */
            case UNION:             /* K&R: a union as an int */
                if (!kflag) {
                    size = p->size;
                    break;
                }
                size = INTSIZE;
                break;
            case CHAR:
            case UCHAR:
                ++p->offset;
            default:
                size = INTSIZE;
        }
        switch (stemp = p->storage) {
            case UREG:
#ifdef USE_YREG
            case YREG:
#endif
                IR_REGPARM(stemp,offset);
                break;
            case ARG:
                p->storage = AUTO;
        }
        offset += size;
        p1 = SG_NEXT(p1);
    }
    p2 = arglist;
    arglist = 0;

#ifdef REGCONTS
    IR_CLRCONTS();         /* clear register contents */
#endif
    block(-paramlev);

    clear(&p2);
    rethid = 0;
    clear(&labelist);
    if (asmfn & 1) {
        if (!(asmfn & 2)) fprintf(code," rts\n");
        IR_LASTST(0);
    } else {
        IR_FUNCRET();

        /* generate stack reservation */
        IR_ENDFUNC();
    }

    blklev = 0;
    if (sym == EOF) error(M_FUNCTION_UNFINISHED);
    getsym();
}


/* C99 (D93): an automatic object's elements that weren't constants
 * (inits.c), each *(type *) ((char *) &object + offset) = expression */
static
eltinit(i)
register struct initstruct *i;
{
    register expnode *e, *p, *q;

    while (e = i->initelts) {
        i->initelts = e->right;
        p = newnode(NAME,0,0,i->initname,e->left->lno,e->left->pnt);
        if (!isary(SG_TYPE(i->initname)))  /* an array's name is its address */
            p = newnode(AMPER,p,0,0,p->lno,p->pnt);
        p = newnode(CAST,p,0,0,p->lno,p->pnt);
        p->type = POINTER | CHAR;
        p->size = 1;
        q = newnode(CONST,0,0,e->val.num,p->lno,p->pnt);
        p = newnode(PLUS,p,q,0,p->lno,p->pnt);
        p = newnode(CAST,p,0,0,p->lno,p->pnt);
        p->type = incref(e->type);
        p->size = tsize(e->type);
        p = newnode(STAR,p,0,0,p->lno,p->pnt);
        p = newnode(ASSIGN,p,e->left,0,p->lno,p->pnt);
        reltree(IR_EXPR(optim(p)));
        release(e);
    }
}


block(stkadj)
int stkadj;
{
    getsym();
    blkbody(stkadj);
}


/* a block's declarations and statements, to its '}'. C99 (step 34,
 * nitros9-c-libs' tests): a declaration after a statement starts an inner
 * block that ends at the same '}', so its names are known from there on,
 * its room is taken there and its initialisers run there */
blkbody(stkadj)
int stkadj;
{
    register expnode *p;
    struct initstruct *i;
    register SYM varlist;
    int savlev;

    varlist = vlist;
    vlist = 0;
    ++blklev;
    savlev = stlev + stkadj;

    while (issclass() || istype()) blkdef();
    IR_BLOCKSTART(stlev);

    ininit = 1;
    while (initlist) {
        i = initlist;
        p = i->initp;
        p = newnode(NAME,0,0,i->initname,p->lno,p->pnt);
        if (isary(SG_TYPE(i->initname))) {
            /* an array from its static copy (step 34): _strass(a, copy,
             * size), both names giving their addresses */
            register expnode *q;
            SYM v = i->initname;
            int savmos = mosflg;

            q = newnode(ARG,p,0,0,p->lno,p->pnt);
            q = newnode(ARG,i->initp,q,0,p->lno,p->pnt);
            q = newnode(ARG,newnode(CONST,0,0,
                        getsize(SG_TYPE(v),SG_SIZE(v),SG_DIMS(v)),
                        p->lno,p->pnt),q,0,p->lno,p->pnt);
            mosflg = 0;
            p = newnode(NAME,0,0,lookup("_strass"),p->lno,p->pnt);
            mosflg = savmos;
            p = newnode(CALL,p,q,0,p->lno,p->pnt);
        } else p = newnode(ASSIGN,p,i->initp,0,p->lno,p->pnt);
        reltree(IR_EXPR(optim(p)));
        eltinit(i);             /* C99: what wasn't a constant */
        i = i->initnext;
        initlist->initnext = initfree;
        initfree = initlist;
        initlist = i;
    }
    ininit = 0;

    while (sym != RBRACE && sym != EOF) {
        if (!kflag && (issclass() || istype())) {
            blkbody(0);
            break;
        }
        statement();
    }

#ifdef REGCONTS
    if (vlist) IR_CLRCONTS();
#endif
     clear(&vlist);
     vlist = varlist;
     --blklev;
     stlev = savlev;
/*
     if(lastst!=RETURN)
          sp=modstk(savlev);
     else sp=savlev;
*/
     IR_BLOCKEND(savlev);
}


declist(list)
register SYM *list;
{
    register SYM ptr,last;
    register symrec *p;

    *list = 0;

    for (;;) {
        if (sym == RPAREN) break;
        if (sym == NAME) {
            ptr = symval;
            if ((p = SYMP(ptr))->storage == ARG) error(M_NAMED_TWICE);
            else if (p->type != UNDECL) pushdown(ptr);
            if (*list) SP_NEXT(last,ptr);
            else *list = ptr;
            p = SYMP(ptr);
            p->type = INT;
            p->storage = ARG;
            p->blklev = 1;
            p->size = 2;
            p->next = 0;
            last = ptr;
            getsym();
        } else identerr();

        if (sym != COMMA) break;
        getsym();
    }
    need(RPAREN);
}


/* A function declarator's parameter list (after its '('): a prototype
 * if it starts with a type, otherwise K&R's names. fcell is the function
 * level's cell in the dimension list; a prototype sets its car to a
 * header cell: car the list of parameter types (each an anonymous
 * record: type, size, dims, x), cdr 1 if it ends in "...". With reg set
 * (the parameters of a function declared at file level) each named
 * parameter also goes on *list as an ARG symbol with its type, as K&R's
 * names and their declarations would, for newfunc (step 34, C89). */
paramlist(list,fcell,reg)
SYM *list;
CELL fcell;
{
    register SYM ptr;
    register symrec *p;
    SYM ptemp, last;
    CELL dimptr, tdp, eptr, h, plast, c;
    int type, size, temp, n;

    getsym();
    if (reg) protononame = 0;
    if (!istype() && !(sym == KEYWORD && symval == REG)) {
        declist(list);
        return;
    }
    *list = last = 0;
    h = cons(0,0);
    setcar(fcell,h);
    plast = 0;
    ++pdepth;
    if (sym == KEYWORD && symval == VOIDK) {
        getsym();
        if (sym == RPAREN) goto done;       /* (void): no parameters */
        type = kflag ? INT : VOID;          /* void *p */
        size = kflag ? INTSIZE : 0;
        dimptr = eptr = 0;
        goto decl;
    }
    for (;;) {
        if (sym == ELLIPSIS) {
            if (plast == 0) error(M_ELLIPSIS);
            setcdr(h,1);
            getsym();
            break;
        }
        if (sym == KEYWORD && symval == REG) getsym();  /* a hint */
        if ((type = settype(&size,&dimptr,&eptr)) == UNDECL) type = INT;
decl:
        tdp = dimptr;
        temp = declarator(&ptemp,&tdp,type);
        if (isary(temp)) {          /* an array parameter is a pointer */
            temp = incref(decref(temp));
            tdp = dimwalk(tdp);
        } else if (isftn(temp)) temp = incref(temp);    /* so is a function */
        if ((temp == STRUCT && kflag) || temp == USTRUCT || temp == VOID) {
            error(M_ARGUMENT_ERROR);    /* C89 passes structs (step 34) */
            temp = INT;
        }
        /* the parameter's type */
        c = symanon();
        p = SYMP(c);
        p->type = temp;
        p->size = (n = basesize(temp,size)) ? n : size;
        p->dims = tdp;
        p->x = eptr;
        c = cons(c,0);
        if (plast) setcdr(plast,c);
        else setcar(h,c);
        plast = c;
        /* and, in a definition, the parameter itself */
        if ((ptr = ptemp) == 0) {
            if (reg) protononame = 1;
        } else if (reg) {
            if ((p = SYMP(ptr))->storage == ARG) error(M_NAMED_TWICE);
            else if (p->type != UNDECL) pushdown(ptr);
            if (*list) SP_NEXT(last,ptr);
            else *list = ptr;
            p = SYMP(ptr);
#ifdef DOFLOATS
            p->type = temp == FLOAT ? DOUBLE : temp;    /* passed so */
#else
            p->type = temp;
#endif
            p->storage = ARG;
            p->blklev = 1;
            p->next = 0;
            p->x = eptr;
            if (!sizeup(ptr,tdp,size)) sizerr();
            last = ptr;
        }
        if (sym != COMMA) break;
        getsym();
    }
done:
    --pdepth;
    need(RPAREN);
}


setclass()
{
     int class;
     if(issclass()) {
          class=symval;
          getsym();
          if(sym==KEYWORD && symval==DIRECT) {
               switch(class) {
                    case STATIC: class=STATICD; break;
                    case EXTERN: class=EXTERND; break;
               }
               getsym();
          }
          return class;
     }
     return 0;
}

int
modifier (size)
int *size;
{
    int is_long=0, isshort=0, issign=0, isunsign=0;
    int type = UNDECL, tsize = 0;

    while (sym == KEYWORD) {
        switch (symval) {
        default:    /* some keyword other than what we're interested in... */
            goto done;
        /* type modifiers (nonterminal) */
        case SIGN:
            if (issign || isunsign) goto err;
            issign=1;
            break;
        case UNSIGN:
            if (issign || isunsign) goto err;
            isunsign=1;
            break;
        case LONG:
            if (is_long || isshort) goto err;
            is_long=1;
            break;
        case SHORT:
            if (is_long || isshort) goto err;
            isshort=1;
            break;
        /* final types (terminal) */
        case CHAR:
            if (is_long || isshort) goto err;
            tsize = 1;
            type = isunsign ? UCHAR : CHAR;
            getsym();
            goto done;
        case INT:
            if (is_long) {
                tsize = LONGSIZE;
                type = isunsign ? ULONG : LONG;
            } else {
                tsize = INTSIZE;
                type = isunsign ? UNSIGN : INT;
            }
            getsym();
            goto done;
#ifdef DOFLOATS
        case DOUBLE:
            if (isshort || issign || isunsign) goto err;
            tsize = DSIZE;
            type = DOUBLE;
            getsym();
            goto done;
        case FLOAT:
            if (isshort || issign || isunsign) goto err;
            if (is_long || mflag) {     /* -m: float is double (D94) */
                tsize = DSIZE;
                type = DOUBLE;
            } else {
                tsize = FLOATSIZE;
                type = FLOAT;
            }
            getsym();
            goto done;
#endif
        }
        getsym();
    }
done:
    if (!type) {    /* allow only modifiers, default "int" size */
        if (is_long) {
            tsize = LONGSIZE;
            type = isunsign ? ULONG : LONG;
        } else {
            tsize = INTSIZE;
            type = isunsign ? UNSIGN : INT;
        }
    }
    *size = tsize;
    return type;
err:
    error (M_BAD_TYPE);
    return 0;
}

/* "enum" [tag] [{ name [= constant], ... }] (step 34, C89): the type is
 * an int. A tag shares the struct tags' table; each name becomes an
 * enumeration constant (storage ENUMC, its value in offset), which
 * chtype() turns into a CONST. Names declared in a block go on vlist, so
 * the block's end removes them, as it does its variables. */
enumdef()
{
    register SYM ptr;
    register symrec *p;
    int n, savflg;

    enumdecl = 1;
    ++mosflg;           /* the tag is looked up with the struct tags */
    getsym();
    --mosflg;
    if (sym == NAME) {
        p = SYMP(symval);
        if (p->type == UNDECL) {
            p->type = INT;
            p->storage = ENUMTAG;
        } else if (p->storage != ENUMTAG) error(M_NAME_CLASH);
        getsym();
    }
    if (sym != LBRACE) return;
    savflg = mosflg;
    mosflg = 0;         /* the names are ordinary identifiers */
    getsym();
    n = 0;
    while (sym == NAME) {
        ptr = symval;
        getsym();
        if (sym == ASSIGN) {
            getsym();
            n = constexp(LEV_2);
        }
        if ((p = SYMP(ptr))->type != UNDECL) {
            if (p->blklev == blklev) {
                multidef();
                goto next;
            }
            pushdown(ptr);
        }
        p = SYMP(ptr);
        p->type = INT;
        p->size = INTSIZE;
        p->dims = 0;
        p->storage = ENUMC;
        p->offset = n;
        p->x = 0;
        p->blklev = blklev;
        p->next = vlist;
        vlist = ptr;
next:
        ++n;
        if (sym != COMMA) break;
        getsym();
    }
    mosflg = savflg;
    need(RBRACE);
}


settype(size,dimptr,ellist)
int *size;
CELL *dimptr;
CELL *ellist;
{
    register SYM ptr, tagptr;
    register symrec *p;
    CELL dptr;
    int offset,msize,mtype,savflg,dtype,s,priv;
    CELL eptr,elast,elocal;
    CELL mlist,mlast,dcell;
    char mname[NAMESIZE+1];
    int type = UNDECL, tsize = INTSIZE;

    dcell = 0;  /* step 34: a struct's cell, after its type's level cells */

    *ellist = 0;
    enumdecl = 0;
    *dimptr = 0;        /* devsys: the early returns for "struct tag x[n]"
                         * left the caller's dimension list unset (a crash
                         * in declarator() on XLisp/xlkmap.c) */
    if (sym==KEYWORD) {
        switch (type=symval) {
            case LONG:
            case SHORT:
            case SIGN:
            case UNSIGN:
                type = modifier(&tsize);
                break;
            case VOIDK:         /* C89's void (step 34); -k: an int */
                if (kflag) type = INT;
                else {
                    type = VOID;
                    tsize = 0;
                }
                getsym();
                break;
            case ENUMK:         /* C89: an enum is an int (step 34) */
                enumdef();
                type = INT;
                break;
            case CHAR:
                tsize=1;
            case INT:
                getsym();
                break;
#ifdef DOFLOATS
            case DOUBLE:
                tsize=DSIZE;
                getsym();
                break;
            case FLOAT:
                if (mflag) {        /* -m: float is double (D94) */
                    type = DOUBLE;
                    tsize = DSIZE;
                } else tsize=FLOATSIZE;
                getsym();
#endif
                break;
default:
                type = UNDECL;
                break;
            case UNION:
            case STRUCT:
                tsize=offset=0;
                ++mosflg;	/* go into special "struct" lexer mode */
                tagptr=0;
                getsym();
                --mosflg;	/* and get back out */
                if (sym==NAME) {
                    p = SYMP(tagptr = symval);
                    if (p->type==UNDECL) {
                        p->type = USTRUCT;
                        p->storage = STRTAG;
                    } else if (p->storage!=STRTAG)
                        error(M_NAME_CLASH);
                    getsym();
                    if (sym != LBRACE) {
                        if((p = SYMP(tagptr))->type==STRUCT) {
                            *size=p->size;
                            *ellist=p->x;
                            *dimptr=p->dims;    /* its member list's cell */
                            return STRUCT;
                        }
                        /* incomplete: the size field holds the tag */
                        *size = tagptr;
                        return USTRUCT;
                    } else if(SG_TYPE(tagptr)==STRUCT) multidef();
                }
                if (sym!=LBRACE) error(M_STRUCT_SYNTAX);
                else {
                    mlist = mlast = 0;
                    ++mosflg;	/* go into special "struct" lexer mode */
                    do {
                        savflg=mosflg;
                        mosflg=0;
                        getsym();
                        mosflg=savflg;
                        if (sym==RBRACE) break;
                        mtype=settype(&msize,&dptr,&elocal);
                        while (1) {
                            SYM ptemp;
                            CELL tdptr;

                            tdptr = dptr;
                            if (sym == SEMICOL) break;
                            ++blklev;
                            dtype = declarator(&ptemp,&tdptr,mtype);
                            ptr = ptemp;     /* decl ptr to register */
                            --blklev;
                            if (ptr == 0) {
                                identerr();
                                goto next;
                            }
                            priv = 0;   /* 1: a member of this struct only */
                            if ((p = SYMP(ptr))->type != UNDECL) {
                                if (p->blklev == blklev) {
                                    if (p->type != dtype
                                            || p->storage != MOS
                                            || p->offset != offset) {
                                        /* C89: each struct has its own
                                         * members (step 34); K&R: one
                                         * table, so an error */
                                        if (kflag)
                                            error(M_STRUCT_MEMBER_MISMATCH);
                                        else priv = 1;
                                    }
                                } else pushdown(ptr);
                            }
                            strncpy(mname,symname(ptr),NAMESIZE);
                            mname[NAMESIZE] = '\0';
                            for (eptr = mlist; eptr; eptr = cdr(eptr)) {
                                SYM o = car(eptr);
                                if (strcmp(symname(o),mname) == 0) {
                                    error(M_NAMED_TWICE);
                                    break;
                                }
                            }
                            if (priv) ptr = symmember(mname);
                            if (dtype == USTRUCT)
                                    error(M_UNDEFINED_STRUCTURE);
                            p = SYMP(ptr);
                            p->type = dtype;
                            p->storage = MOS;
                            p->offset = offset;
                            p->x = elocal;
                            if (s = sizeup(ptr,tdptr,msize)) {
                                if (type == STRUCT) tsize = (offset += s);
                                else tsize = s > tsize ? s : tsize;
                            } else sizerr();
                            p = SYMP(ptr);
                            p->blklev = blklev;
                            if (!priv) {        /* a private one is in */
                                p->next = vlist;    /* no table to leave */
                                vlist = ptr;
                            }
                            eptr = cons(ptr,0);     /* the member list */
                            if (mlist) setcdr(mlast,eptr);
                            else mlist = eptr;
                            mlast = eptr;

                            if (type == STRUCT) {
                                eptr = cons(ptr,0);
                                if (*ellist) setcdr(elast,eptr);
                                else *ellist = eptr;
                                elast = eptr;
                            }
next:
                            if (sym != COMMA) break;
                            getsym();
                        }
                    } while(sym == SEMICOL);
                    --mosflg;	/* get back out of "struct mode" */
                    dcell = cons(mlist,0);
                    if (tagptr) {
                        p = SYMP(tagptr);
                        p->size = tsize;
                        p->type = STRUCT;
                        p->x = *ellist;
                        p->dims = dcell;
                    }
                    need(RBRACE);
                    break;
                }
        }
    } else if (sym == NAME) {
        if ((p = SYMP(symval))->storage == TYPEDEF) {
            *size = p->size;
            *dimptr = p->dims;
            *ellist = p->x;
            type = p->type;
            getsym();
            /* C89 (step 34): a typedef of a struct that was incomplete
             * then ("typedef struct s S;") is that struct once it is
             * defined: its size field holds the tag (as optim() resolves
             * a variable's), and the member list's cell goes after the
             * typedef's own cells (copied: that list is shared) */
            if (btype(type) == USTRUCT) {
                register SYM tag = *size;

                if (bank_ok(tag) && SG_STORAGE(tag) == STRTAG
                        && SG_TYPE(tag) == STRUCT) {
                    type = modtype(type,STRUCT);
                    *size = SG_SIZE(tag);
                    *ellist = SG_X(tag);
                    *dimptr = withcell(*dimptr,SG_DIMS(tag));
                }
            }
            return type;
        }
    }
    *size = tsize;
    *dimptr = dcell;
    return type;
}


/* A declarator's levels come first, outermost first, then the base
 * type's (a typedef's): in the type word and in the dimension list (a
 * cell for each array or function level). devsys (step 34), two fixes:
 * the declarator's levels were shifted in *inside* the typedef's, so
 * "typedef char *STR; STR list[10];" was a pointer to an array (2 bytes,
 * and list[3] read through it); and its cells were appended to the base
 * list, in that list's last cell: "typedef int T[5]; T x[3];" put x[1]
 * 6 bytes on, not 10, and changed T. Now decl1 builds the declarator's
 * levels on the basic type and its own list (inner declarator first),
 * and the base type's levels and list follow, unchanged. */
declarator(ptr,dptr,bastype)
SYM *ptr;
CELL *dptr;
{
    register CELL base, c;
    int t, x, sh;

    base = *dptr;
    *dptr = 0;
    t = decl1(ptr,dptr,btype(bastype));
    for (x = t, sh = 0; x & XTYPE; x >>= 2) sh += 2;
    t += (bastype & ~BASICT) << sh;
    if ((c = *dptr) == 0) *dptr = base;
    else if (base) {
        while (cdr(c)) c = cdr(c);
        setcdr(c,base);
    }
    return t;
}


decl1(ptr,dptr,bastype)
SYM *ptr;
CELL *dptr;
{
    register CELL tempdim, p, p1;
    int dtype, savmos, count, named;
    CELL dummy;
    SYM args;

    *ptr = 0;
    dtype = named = 0;

    while (sym == STAR) {
        dtype = incref(dtype);
        getsym();
    }
    if (sym == NAME) {
        *ptr = symval;
        named = 1;      /* a function level here is the name's own */
        getsym();
    } else if (sym == LPAREN) {
        getsym();
        ++blklev;
        bastype = decl1(ptr,dptr,bastype);
        --blklev;
        need(RPAREN);
    }

    tempdim = 0;
    if (sym == LPAREN) {
        /* a function level has a cell too (step 34, C89): car 0 is
         * "no prototype" */
        dtype = (dtype<<2) + FUNCTION;
        tempdim = p = cons(0,0);
        /* only the parameters of a function being declared at file
         * level can be those of a definition: they go on arglist.
         * devsys: a pointer's list, "int (*fp)(a)", went there too, and
         * nothing cleared it */
        if (blklev == 0 && pdepth == 0 && named) paramlist(&arglist,p,1);
        else {
            paramlist(&args,p,0);
            clear(&args);
        }
    } else {
        p1 = 0;
        savmos = mosflg;
        count = mosflg = 0;
        while (sym == LBRACK) {
            dtype = (dtype << 2) + ARRAY;
            getsym();
            p = cons(0,0);
            if (count == 0 && sym == RBRACK) setcar(p,0);
            else setcar(p,constexp(0));

            if (p1) setcdr(p1,p);
            else tempdim = p;
            p1 = p;
            need(RBRACK);
            ++count;
        }
        mosflg = savmos;
    }
    if (tempdim) {
            if (dummy = *dptr) {
                while (cdr(dummy)) dummy = cdr(dummy);
                setcdr(dummy,tempdim);
            } else {
                setcdr(p,0);
                *dptr = tempdim;
            }
    }

    return shiftin(bastype,dtype);
}


shiftin (a,b)
{
    int temp;

    temp = a;
    while (temp & XTYPE) {
        temp >>= 2;
        b <<= 2;
    }
    return (a + b);
}


sizeup(ptr,dimptr,size)
register SYM ptr;
register CELL dimptr;
{
    register int n,temp;
    register symrec *p;

    p = SYMP(ptr);
    n = basesize(temp = p->type,size);
    p->size = n ? n : size;
    p->dims = dimptr;

    return getsize(temp,n,dimptr);
}


/* the size of one of t's basic type; 0 for an incomplete struct */
basesize(t,size)
{
    register int n;

    n = 0;
    switch (btype(t)) {
        case CHAR:
        case UCHAR:     n = 1; break;
        case INT:
        case UNSIGN:    n = INTSIZE; break;
        case LONG:
        case ULONG:     n = LONGSIZE; break;
#ifdef  DOFLOATS
        case FLOAT:     n = FLOATSIZE; break;
        case DOUBLE:    n = DSIZE; break;
#endif
        case UNION:
        case STRUCT:    n = size; break;
        case USTRUCT:   n = 0; break;
    }
    return n;
}


getsize(t,size,dptr)
register CELL dptr;
{
    int n;

    if (isptr(t) || isftn(t)) return POINTSIZE;

    if (isary(t)) {
        n = 1;
        do {
            n *= car(dptr);
            dptr = cdr(dptr);
        } while (isary(t = decref(t)));

        return n * (isptr(t) ? POINTSIZE : size);
    }
    return size;
}


clear(list)
SYM *list;
{
    register SYM this, next;
    register symrec *p;
    char err[60];

    this = *list;

    while (this) {
        p = SYMP(this);
        next = p->next;
        switch (p->storage) {
#ifdef USE_YREG
            case YREG:
#endif
            case UREG: --reguse;
        }
        if (p->type == LABEL) {
/*
            if(!(this[ELEMS] & GONETO)) {
                strncpy(err,this+(SNAME>>1),8);
                strcat(err," : label unused");
                error(err);
            }
*/
            if(!(p->x & DEFINED)) {
                error(strncat(strcpy(err,msg(M_LABEL_UNDEFINED)),
                                symname(this),NAMESIZE));
            }
        }

        symfree(this);
        this = next;
    }

    *list = 0;
}


sizerr()
{
    error(M_CANNOT_EVALUATE_SIZE);
}


identerr()
{
    error(M_IDENTIFIER_MISSING);
}

