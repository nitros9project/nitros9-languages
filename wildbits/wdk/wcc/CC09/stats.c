/*
     Modification History:

     29-Aug-83      Improved while() code.
     29-Aug-83      Improved for() code.
     12-Sep-83 LAC  added register contents tracking code
     13-Apr-84 LAC  Conversion for UNIX.
*/

#include "cj.h"
#include "ir.h"

/*******************************
 *                             *
 *   statement parser          *
 *                             *
 *******************************/

static swcherr();

typedef struct casestct {
    struct casestct *clink;     /* next case in case list */
    int cval;                   /* case value */
    short clab;                 /* case label */
} casnode;

#define CASESIZE    sizeof(casnode)

direct  casnode *caseptr,   /* list of cases */
                *lastcase,  /* last case in current list */
                *freecase;  /* list of spare case nodes */

#if 0
static int  swflag,         /* current switch level */
#else
static int
#endif
            deflabel;       /* switch default label */

static labstruc *breakptr,      /* break label */
                *contptr;       /* continue label */

#ifdef REGCONTS
extern  expnode *dregcont,      /* D register content */
                *xregcont;      /* X register content */
#endif

static  expnode *emit(), *getptest(), *gettest(), *sidexp();
static  doasm(), asmline(), kwis();

static  SYM checklabel();

statement()
{
   if (sym!=SEMICOL) IR_LASTST(0);

contin:

    switch (sym) {
        case SEMICOL: break;
        case KEYWORD:
            switch (symval) {
                case IF:        doif();         return;
                case WHILE:     dowhile();      return;
                case RETURN:    doreturn();     break;
                case CASE:      docase();       return;
                case SWITCH:    doswitch();     return;
                case BREAK:     dobreak();      break;
                case CONTIN:    docont();       break;
                case DEFAULT:   dodefault();    return;
                case FOR:       dofor();        return;
                case DO:        dodo();         break;
                case GOTO:      dogoto();       break;
                case ASMK:      doasm();        return;
                case ELSE:
                    error(M_NO_IF_FOR_ELSE);
                    getsym();
                    goto contin;
                default:        goto what;
            }
            break;
        case LBRACE:
            block(0);
            getsym();
        case EOF:
            return;
        case NAME:
            blanks();
            if (cc==':') {
                dolabel();
                goto contin;
            }
            goto tryexp;
        default:
what:
            if (issclass() || istype()) {
                error(M_ILLEGAL_DECLARATION);
                do {getsym();} while(sym!=SEMICOL);
                break;
            } else {
tryexp:
                if (sidexp(0)==0) {
                    error(M_SYNTAX_ERROR);
                    junk();
                    return;
                }
            }
    }
    need(SEMICOL);
}


doif()
{
    register expnode *ptr;
    labstruc tl,fl;
    register int et;

    IR_LABNEW(tl);
    IR_LABNEW(fl);
    getsym();
    ptr = getptest();

    IR_SETNUM2(tl,fl,0);
#ifdef REGCONTS
    IR_LABNOREGS2(tl,fl);
#endif

    if (et = (sym == SEMICOL)) {
        getsym();
        IR_TEST(ptr,tl,fl,FALSE);
        IR_USELABEL(fl);
    } else {
        IR_TEST(ptr,tl,fl,TRUE) ;
        IR_USELABEL(tl);
        statement();
    }
    if (sym==KEYWORD && symval==ELSE) {
        getsym();
        if (sym != SEMICOL) {
            if (et == 0) {
                et = 1;
                IR_JMP(IR_SETNUM(tl,IR_NEWLAB()));
#ifdef REGCONTS
                IR_REGSTOLAB(tl);
                IR_REGSFROMLAB(fl);
#endif
                IR_USELABEL(fl);
            }
            statement();
        }
    }
    IR_USELABP(et ? LABREF(tl) : LABREF(fl));
}


dowhile()
{
    register expnode *ptr;
    labstruc brk,cnt,*savbreak,*savcont;
    register int tlab;

    IR_LABNEW(brk);
    IR_LABNEW(cnt);
    savbreak = breakptr;
    savcont = contptr;
    breakptr = LABREF(brk);
    contptr = LABREF(cnt);

    getsym();

    IR_SETNUM(brk, 0);
#ifdef REGCONTS
    IR_LABNOREGS(brk);
#endif
    IR_SETNUM(cnt,IR_NEWLAB());
#ifdef REGCONTS
    IR_REGSTOLAB(cnt);
    IR_REGSNONE();
#endif
    IR_LABSP2(brk,cnt);

    ptr = getptest();
    if (sym == SEMICOL)
        tlab = cnt.labnum;
    else {
        IR_JMP(cnt.labnum);
        IR_LABEL(tlab = IR_NEWLAB());
        statement();
    }

    IR_USELABEL(cnt);
    IR_SETNUM(cnt,tlab);
    IR_TEST(ptr,cnt,brk,FALSE);
    IR_USELABEL(brk);

    breakptr = savbreak;
    contptr = savcont;
}


doswitch()
{
    register expnode *ptr;
    labstruc brk,*savbreak;
    casnode *savcase,*savlast,*cptr,*temp;
    int savdef,tests;

    IR_LABNEW(brk);
    getsym();
    ++swflag;

    savcase = caseptr;
    savlast = lastcase;
    savdef = deflabel;
    caseptr = NULL;

    savbreak = breakptr;
    breakptr = LABREF(brk);

    IR_SETNUM(brk,deflabel = 0);
#ifdef REGCONTS
    IR_LABNOREGS(brk);
#endif
    IR_LABSP(brk);

    need(LPAREN);
    if (ptr = optim(parsexp(LEV_0))) {
           chkdecl(ptr);
           novoid(ptr);
           switch(ptr->type) {
               case CHAR:
               case UCHAR:
               case LONG:
               case ULONG: cvt(ptr,INT);
               case INT:
               case UNSIGN: break;
               default: integerr(ptr);
                        makedummy(ptr);
           }
           IR_SWITCHVAL(ptr);
           reltree(ptr);
    }
    else experr();
    need(RPAREN);

    IR_JMP(tests=IR_NEWLAB());
    statement();

    IR_JMPLABIF0(brk);

    IR_LABEL(tests);
    cptr = caseptr;
    while (cptr) {
        temp = cptr->clink;
        IR_JMPEQ(cptr->clab,cptr->cval);
        cptr->clink = freecase;
        freecase = cptr;
        cptr = temp;
    }

#ifdef REGCONTS
    IR_CLRCONTS();
#endif
    if (deflabel) {
        IR_JMP(deflabel);
#ifdef REGCONTS
        IR_REGSFROMLAB(brk);
#endif
    }
    IR_USELABEL(brk);

    --swflag;
    caseptr = savcase;
    deflabel = savdef;
    lastcase = savlast;

    breakptr = savbreak;
}


docase()
{
    register casnode *ptr;
    register int val;

    getsym();
    val=constexp(0);
    need(COLON);
#ifdef REGCONTS
    IR_CLRCONTS();     /* clear register contents */
#endif

    if (swflag) {
        if (ptr = freecase) freecase = ptr->clink;
        else ptr = (casnode *) grab(CASESIZE);

        if (caseptr) lastcase->clink = ptr;
        else caseptr = ptr;

        lastcase = ptr;
        ptr->clink = NULL;

        ptr->cval = val;
        IR_LABEL(ptr->clab = IR_NEWLAB());
    } else swcherr();
}


dodefault()
{
    getsym();
    if (swflag == 0) swcherr();
    if (deflabel) error(M_MULTIPLE_DEFAULTS);
    else IR_LABEL(deflabel = IR_NEWLAB());
    need(COLON);
#ifdef REGCONTS
    IR_CLRCONTS();     /* clear register contents */
#endif
}


static swcherr()
{
       error(M_NO_SWITCH_STATEMENT);
}


dodo()
{
    labstruc brk,cnt,*savbreak,*savcont;
    int looptop;

    IR_LABNEW(brk);
    IR_LABNEW(cnt);
    savbreak = breakptr;
    savcont = contptr;
    breakptr = LABREF(brk);
    contptr = LABREF(cnt);

    IR_LABSP2(brk,cnt);
    IR_SETNUM2(brk,cnt,0);
#ifdef REGCONTS
    IR_LABNOREGS2(brk,cnt);
    IR_CLRCONTS();         /* clear register contents */
#endif
    getsym();
    IR_LABEL(looptop=IR_NEWLAB());
    statement();

    if (sym != KEYWORD || symval != WHILE) error(M_WHILE_EXPECTED);
    getsym();
    IR_USELABEL(cnt);
    IR_SETNUM(cnt,looptop);
    IR_TEST(getptest(),cnt,brk,FALSE);
    IR_USELABEL(brk);

    breakptr = savbreak;
    contptr = savcont;
}


dofor()
{
    labstruc brk,cnt,tst,*savbreak,*savcont;
    int slab;
    register expnode *tptr = 0, *uptr = 0;

    IR_LABNEW(brk);
    IR_LABNEW(cnt);
    IR_LABNEW(tst);
    savbreak = breakptr;
    savcont = contptr;
    breakptr = LABREF(brk);
    contptr = LABREF(cnt);

    IR_LABSP2(brk,cnt);
    IR_SETNUM3(brk,cnt,tst,0);
#ifdef REGCONTS
    IR_LABNOREGS3(brk,cnt,tst);
#endif
    slab = IR_NEWLAB();

    getsym();
    need(LPAREN);

    /* initialization */
    sidexp(0);
    need(SEMICOL);

    /* test */
    if (sym!=SEMICOL) {
        /* there IS a test */
        tptr = gettest();
        IR_JMPLAB(tst);
    }
    need(SEMICOL);

    /* update */
    if (uptr = optim(parsexp(LEV_0))) chkdecl(uptr);
    need(RPAREN);

    /* statement */
#ifdef REGCONTS
    IR_CLRCONTS();         /* clear register contents */
#endif
    IR_LABEL(slab);
    statement();

    IR_USELABEL(cnt);

    /* update code */
    if (uptr) emit(uptr);

    /* testcode */
    if (tptr) {
        IR_USELABEL(tst);
        IR_SETNUM(cnt,slab);
        IR_TEST(tptr,cnt,brk,FALSE);
    } else IR_JMP(slab);

    IR_USELABEL(brk);

    breakptr = savbreak;
    contptr = savcont;
}


/* C89 (step 34): a function returning a struct copies the value into a
 * static buffer of its own (made at its first return, emitted as a
 * static local) and returns the buffer's address in D; the caller reads
 * it at once (optnode makes the call *(address)). As PCC did: the value
 * must be copied before the function is called again. */
extern SYM curfunc, retbuf, rethid;

static expnode *
structret(e)
expnode *e;
{
    register symrec *p;
    register expnode *b;
    int size, lno;
    char *pnt;
    CELL d;

    lno = e->lno;
    pnt = e->pnt;
    size = SG_SIZE(curfunc);
    if (rethid) {       /* -m: _strass(hidden, &e, size); return hidden */
        if (e->type != ftype || e->size != size) {
            terror(e,M_TYPE_MISMATCH);
            reltree(e);
            return optnode(newnode(CONST,0,0,0,lno,pnt));
        }
        b = optnode(newnode(NAME,0,0,rethid,lno,pnt));
        reltree(IR_EXPR(strcopy(b,e,size)));
        return optnode(newnode(NAME,0,0,rethid,lno,pnt));
    }
    if (!retbuf) {
        d = SG_DIMS(curfunc);
        retbuf = symanon();
        p = SYMP(retbuf);
        p->type = ftype;
        p->size = size;
        p->dims = dimwalk(d);       /* past the function's cell */
        p->storage = STATIC;
        p->blklev = 1;
        SP_OFFSET(retbuf,IR_NEWLAB());
        locstat(SG_OFFSET(retbuf),size,0);
    }
    b = optnode(newnode(NAME,0,0,retbuf,lno,pnt));
    reltree(IR_EXPR(strass(b,e)));  /* _strass(&buf, &value, size) */
    b = optnode(newnode(NAME,0,0,retbuf,lno,pnt));
    return optnode(newnode(AMPER,b,0,0,lno,pnt));
}


doreturn()
{
    getsym();
    if (sym != SEMICOL) {
        register expnode *ptr;

        if (ptr=parsexp(LEV_0)) {
            ptr=optim(ptr);
            chkdecl(ptr);
            if (ftype == STRUCT || ftype == UNION) ptr = structret(ptr);
            else {
                chkstrct(ptr);
                if (ftype == VOID) error(M_VOID_RETURN);    /* C89 */
                else novoid(ptr);
                cvt(ptr,isptr(ftype) ? INT : ftype);
                if (rethid) {   /* -m: *hidden = e (D90) */
                    register expnode *b;

                    b = optnode(newnode(NAME,0,0,rethid,ptr->lno,ptr->pnt));
                    b = optnode(newnode(STAR,b,0,0,ptr->lno,ptr->pnt));
                    ptr = optnode(newnode(ASSIGN,b,ptr,0,ptr->lno,ptr->pnt));
                }
            }
#ifdef  WPASS1
            ir_tree(OP_RETVAL,ptr);
#else
#ifdef  SPLIT
            pass2(RETURN,ptr,ftype);
#else
            switch(ftype) {
                case LONG:
                case ULONG:
                    lload(ptr);
#ifdef  DOFLOATS
                    goto common;
                case FLOAT:
                case DOUBLE:
                    dload(ptr);
common:
#endif
                    if(ptr->op!=FREG) {
                        gen(LOADIM,UREG,FREG);
                        gen(PUSH,UREG);
#ifdef  DOFLOATS
                        switch(ftype) {
                            case FLOAT:
                            case DOUBLE:
                                gen(DBLOP,MOVE,ftype);
                                break;
                            default:
                                gen(LONGOP,MOVE);
                        }
#else
                        gen(LONGOP,MOVE);
#endif
                    }
                    break;

                default:
                    lddexp(ptr);
            }
#endif
#endif
            reltree(ptr);
        }
    }

    IR_RETEND();       /* devsys: see xmodstk (codgen.c) */
    IR_LASTST(RETURN);
}


dobreak()
{
    if (breakptr) IR_MODNJMP(breakptr);
    else error(M_BREAK_ERROR);
    getsym();
    IR_LASTST(BREAK);
}


docont()
{
    if (contptr) IR_MODNJMP(contptr);
    else error(M_CONTINUE_ERROR);
    getsym();
    IR_LASTST(CONTIN);
}


#ifndef WPASS1	/* pass 1 asks pass 2 (ir.h) */
modnjmp(labptr)
register labstruc *labptr;
{
    modstk(labptr->labsp);
    gen(JMP,setlabel(labptr),0);
}
#endif


dogoto()
{
    register SYM ptr;

    getsym();

    if (sym != NAME) error(M_LABEL_REQUIRED);
    else {
        if (ptr = checklabel()) {
            IR_GOTO(SG_OFFSET(ptr));
            SYMP(ptr)->x |= GONETO;
        }
        getsym();
    }
    IR_LASTST(GOTO);
}


dolabel()
{
    register SYM ptr;
    register symrec *p;

    if (ptr = checklabel()) {
        if ((p = SYMP(ptr))->storage == STATIC) multidef();
        else {
            p->storage = STATIC;
            IR_GLABEL(p->offset);
            SYMP(ptr)->x |= DEFINED;
        }
    }
#ifdef REGCONTS
    IR_CLRCONTS();         /* clear register contents */
#endif
    getsym();
    getsym();
}


static SYM
checklabel()
{
    register SYM ptr;
    register symrec *p;
    int lab;

    p = SYMP(ptr = symval);

    if (p->type == LABEL) return ptr;

    if (p->type != UNDECL) {
        if (p->blklev != 0) {
            error(M_ALREADY_A_LOCAL_VARIABLE);
            return 0;
        }
        pushdown(ptr);
    }
    lab = IR_NEWLAB();
    p = SYMP(ptr);
    p->type = LABEL;
    p->storage = AUTO;
    p->offset = lab;
    p->x = 0;
    p->blklev = blklev;
    p->next = labelist;
    labelist = ptr;
    return ptr;
}


static expnode *
sidexp(l)
{
    register expnode *ptr;

    if (ptr = parsexp(l)) ptr = emit(optim(ptr));
    return ptr;
}


static expnode *
emit(ptr)
register expnode *ptr;
{
    chkdecl(ptr);
    switch (ptr->op) {
        case INCAFT:
            ptr->op = INCBEF;
            break;
        case DECAFT:
            ptr->op = DECBEF;
            break;
    }
    ptr = IR_EXPR(ptr);
    reltree(ptr);
    return ptr;
}


static expnode *
getptest()
{
    register expnode *ptr;

    need(LPAREN);
    ptr = gettest();
    need(RPAREN);
    return ptr;
}


static expnode *
gettest()
{
    register expnode *ptr;

    if (ptr = optim(parsexp(LEV_0))) {
        chkdecl(ptr);
        novoid(ptr);
    } else error(M_CONDITION_NEEDED);
    return ptr;
}


#ifndef WPASS1	/* pass 1 asks pass 2 (ir.h) */
dotest(ptr,tl,fl,nj)
register expnode *ptr;
labstruc *tl,*fl;
{
    if (ptr) {
        tranbool(ptr,tl,fl,nj);
        reltree(ptr);
    }
}
#endif


/* CMOC's "asm { text }" (step 34, nitros9-c-libs): the text between the
 * braces goes to the output line by line as it is, as #asm's does (after
 * wcpp, so macros in it are expanded), between two comment lines that
 * tell wco68 to leave it alone; braces inside it nest. The lexer
 * stands just past "asm". getch() gives a ' ' between two lines (getlin,
 * get.c): first with lptr at "", then with lptr at the new line's start,
 * so a character is the line's own only when lptr is past line[0]. */
#define REALCH  (lptr > line && lptr <= line + LINESIZE)

/* one line of it; CMOC's "section rodata" ... "endsection" and "section
 * code" (debug.c) become comments: in wcc's psect the read-only data is
 * code where it stands (D90) */
static
asmline(b,n)
register char *b;
{
    register char *p = b;

    b[n] = '\0';
    while (*p && *p != ' ' && *p != '\t') ++p;    /* past a label */
    while (*p == ' ' || *p == '\t') ++p;
    if ((p[0] | 0x20) == 's' && kwis(p,"section")
            || (p[0] | 0x20) == 'e' && kwis(p,"endsection"))
        putc('*',code);
    fprintf(code,"%s\n",b);
}

/* the word at p is kw, in any case */
static
kwis(p,kw)
register char *p, *kw;
{
    while (*kw && (*p | 0x20) == *kw) ++p, ++kw;
    return !*kw && (!*p || *p == ' ' || *p == '\t');
}

static
doasm()
{
    register int depth = 0, text = 0;
    char buf[LINESIZE];

    while (cc == ' ' || cc == '\t') getch();
    if (cc != '{') {
        error(M_SYNTAX_ERROR);
        junk();
        return;
    }
    getch();
    fprintf(code,"*asm {\n");     /* wco68 leaves it as it is (main.c) */
    for (;;) {
        if (cc == EOF) {
            error(M_FUNCTION_UNFINISHED);
            return;
        }
        if (!REALCH) {
            if (lptr != line && text) {     /* a line ended */
                asmline(buf,text);
                text = 0;
            }
        } else {
            if (cc == '{') ++depth;
            else if (cc == '}' && depth-- == 0) break;
            if (text < sizeof buf - 1) buf[text++] = cc;
        }
        getch();
    }
    if (text) asmline(buf,text);
    fprintf(code,"*} asm\n");
    getch();                /* past the '}' */
#ifdef REGCONTS
    IR_CLRCONTS();          /* the text may change any register */
#endif
    getsym();
}
