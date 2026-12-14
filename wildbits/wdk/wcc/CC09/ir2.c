/*  ir2.c - pass 2 of the split wcc68 (step 34, D74)

    Reads the intermediate file pass 1 wrote (ir1.c) and makes the
    assembly: text is copied, IR_LREF and an id become the label's number,
    and each request does what the one-pass wcc68 did at that point
    (ir.h), in the same order, so the labels, the register contents and
    the stack come out the same.

    Label ids become numbers in the order pass 1 took them (OP_NEWLAB),
    between the numbers pass 2 takes itself: the one-pass wcc68's order.
    Label objects are kept here by pass 1's id; symbols by pass 1's handle
    (the register contents compare trees by symbol, and an inner block's
    declaration reuses the outer one's handle).
*/

#define MAIN
#include "cj.h"
#include "ir.h"
#include <signal.h>

char strname[] = "cstr.XXXXXX";

#ifdef FUNCNAME
direct int fnline;
#endif

extern expnode *dregcont, *xregcont;
extern direct int datflag;

static labstruc objs[256];      /* label objects, by pass 1's id */

/* label numbers, by pass 1's id: chunks of 256 in banked storage (as
 * the symbols are), labdir[] their handles: room for 16,384 labels */
#define LABCHUNK    256
#define LABDIRS     64
static unsigned labdir[LABDIRS];
static int nlab;

static SYM symhash[128];        /* pass 1's handle -> our symbol */

/* Bytes from the file, and the text to the assembly. On the 6809 most
 * come straight from stdio's buffer and go straight into the output's
 * (a call per byte was a sixth of pass 2's time on te): IRGET reads
 * while the buffer holds bytes, as was's lncopy does; OPUT writes below
 * olim, which is the buffer's end less one once putc has set the output
 * up, else 0 (pass 1's IRPUT) */
#ifdef _OS9
#define IRGET()     (in->_ptr < in->_end ? (*in->_ptr++ & 0xff) : getc(in))
static char *olim;
#define OPUT(c)     (code->_ptr < olim ? (*code->_ptr++ = (c)) : oslow(c))
#define FASTMASK    (_INIT|_WRITTEN|_ERR|_SCF|_WRITE|_UNBUF)

static
oslow(c)
{
    putc(c,code);
    olim = (code->_flag & FASTMASK) == (_INIT|_WRITTEN|_WRITE)
                ? code->_end - 1 : 0;
}
#else
#define IRGET()     getc(in)
#define OPUT(c)     putc(c,code)
#endif

static
get1()
{
    return IRGET();
}

/* 2 bytes, high first, as a signed number: on the 6809 put together
 * without a shift (a library loop there) */
static
get2()
{
#ifdef _OS9
    union { int i; char c[2]; } u;

    u.c[0] = IRGET();
    u.c[1] = IRGET();
    return u.i;
#else
    register int h;

    h = getc(in);
    return (short) ((h << 8) | getc(in));
#endif
}

/* a number in a tree or symbol: 1, 2 or 3 bytes (ir.h) */
static
getv()
{
    register int c;

    if ((c = get1()) < 0x80) return c;
    if (c == 0xff) return get2();
#ifdef _OS9
    {
        union { int i; char c[2]; } u;

        u.c[0] = c - 0x80;
        u.c[1] = IRGET();
        return u.i;
    }
#else
    return ((c - 0x80) << 8) | get1();
#endif
}

static
getstr(s)
register char *s;
{
    while (*s++ = IRGET())
        ;
}

static
mapl(id)
{
    return id ? ((unsigned *) bank_ptr(labdir[id / LABCHUNK]))[id % LABCHUNK]
              : 0;
}

static
newlab()
{
    register int c;

    if ((c = ++nlab / LABCHUNK) >= LABDIRS) fatal(M_OUT_OF_MEMORY);
    if (labdir[c] == 0) labdir[c] = bank_alloc(LABCHUNK * sizeof(unsigned));
    ((unsigned *) bank_ptr(labdir[c]))[nlab % LABCHUNK] = getlabel();
}

/* our symbol for pass 1's handle h */
static SYM
symlook(h)
{
    register SYM s;

    for (s = symhash[h & 127]; s; s = SG_HLINK(s))
        if (SG_DOWN(s) == h) break;
    return s;
}

/* OP_SYMDEF: pass 1's handle h and the fields pass 2 uses */
static
symdef()
{
    register SYM s;
    register symrec *p;
    char name[NAMESIZE+1];
    int h, type, storage, offset, vol;

    h = get2() & 0xffff;
    type = getv();
    storage = getv();
    offset = getv();
    vol = getv();
    getstr(name);

    if ((s = symlook(h)) == 0) {
        s = bank_alloc(S_NFIELDS * sizeof(FIELD) + NAMESIZE + 1);
        p = SYMP(s);
        memset(p,0,S_NFIELDS * sizeof(FIELD));
        p->down = h;
        p->hlink = symhash[h & 127];
        symhash[h & 127] = s;
    }
    /* the label's number first: mapl() maps its chunk, and on the 6809
     * that moves the window away from the symbol (bank.c) */
    if (storage == STATIC || storage == STATICD) offset = mapl(offset);
    p = SYMP(s);
    p->type = type;
    p->storage = storage;
    p->offset = offset;
    strcpy(p->name,name);
    volset(s,vol);
}

static expnode *
gettree()
{
    register expnode *n;
    int flags, op, type, size, lno, col, sux, modifier, k;
    expnode *left, *right;
    INTP val;

    if ((flags = get1()) == 0) return NULL;
    op = get1();
    type = getv();
    size = (flags & TF_SIZE) ? getv() : 0;
    lno = (flags & TF_LNO) ? getv() : lineno;
    col = (flags & TF_COL) ? getv() : -1;
    sux = (flags & TF_SUX) ? getv() : 0;
    modifier = (flags & TF_MOD) ? getv() : 0;
    switch (op) {
        case NAME:
            val = (k = get2() & 0xffff) ? symlook(k) : 0;
            break;
        case LCONST:
            {
                register long *lp = (long *) grab(sizeof(long));

                *lp = (long) get2() << 16;
                *lp |= get2() & 0xffffL;   /* not 0xffff: on the 6809
                                            * that is -1, and a low word
                                            * of $8000 up spread into the
                                            * high one */
                val = (INTP) lp;
            }
            break;
#ifdef DOFLOATS
        case FCONST:
            {
                register unsigned char *b;
                register int i;

                k = get1();
                b = (unsigned char *) grab(sizeof(DBLETYPE));
                for (i = 0; i < k; ++i) b[i] = get1();
                val = (INTP) b;
            }
            break;
#endif
        case STRING:
            val = mapl((flags & TF_VAL) ? getv() : 0);
            break;
        default:
            val = (flags & TF_VAL) ? getv() : 0;
    }
    left = gettree();
    right = gettree();
    n = newnode(op,left,right,0,lno,col < 0 ? NULL : line + col);
    switch (op) {
        case NAME:      n->val.sp = (SYM) val; break;
        case LCONST:    n->val.lp = (long *) val; break;
#ifdef DOFLOATS
        case FCONST:    n->val.dp = (DBLETYPE *) val; break;
#endif
        default:        n->val.num = val;
    }
    n->type = type;
    n->size = size;
    n->dimptr = 0;
    n->sux = sux;
    n->modifier = modifier;
    return n;
}


/* build.c's, lex.c's and cmain.c's, which pass 2 doesn't link */

expnode *
newnode(op,left,right,value,lno,errpnt)
expnode *left,*right;
INTP value;
char *errpnt;
{
    register expnode *node;

    if (freenode) {
        node = freenode;
        freenode = node->left;
    } else node = (expnode *) grab(NODESIZE);
    node->op = op;
    node->left = left;
    node->right = right;
    NODEVAL(node) = value;
    node->lno = lno;
    node->pnt = errpnt;
    node->modifier = 0;

    return node;
}

char *
grab(size)
int size;
{
    char *oldptr;

    if ((oldptr = ALLOCATE(size)) == (char *) -1) fatal(M_OUT_OF_MEMORY);

    if (!lobrk) lobrk = oldptr;
    hibrk = oldptr+size;

    return oldptr;
}

errexit()
{
    rmstrings();
    symdone();
    exit(1);
}


/* stats.c's, for pass 1's requests */

modnjmp(labptr)
register labstruc *labptr;
{
    modstk(labptr->labsp);
    gen(JMP,setlabel(labptr),0);
}

static
retval(ptr)
register expnode *ptr;
{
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
}


/* one request */
static
request(op)
{
    register labstruc *o;
    register expnode *t;
    int a, b, c;
    char name[NAMESIZE+1];

    switch (op) {
        case OP_HEADER:
            a = get2();
            sflag = a & 1;
            mflag = (a >> 1) & 1;   /* -m (D90) */
#ifdef PROF
            pflag = get2();
#else
            get2();
#endif
            break;
        case OP_FILE:
            getstr(filename);
            break;
        case OP_LINE:
            strcpy(lastline,line);
            getstr(line);
            if (get1()) getstr(lastline);
            break;
        case OP_POS:
            lineno = get2();
            symline = get2();
            symptr = line + get2();
            break;
        case OP_ERROR:
            {
                char text[LINESIZE], m[100];
                int lno, n, has;

                lno = get2();
                n = get2();
                if (has = get1()) getstr(text);
                getstr(m);
                eprintf("%s:%d: *** %s ***\n", filename, lno, m);
                if (has) {
                    eputs(text);
                    for ( ; n > 0; --n) eputchar(' ');
                    eputs("^");
                }
                if(++errcount>30) {
                    fflush(stderr);
                    eputs("too many errors");
                    tidy();
                }
            }
            break;
        case OP_PPMSG:
            {
                char temp[LINESIZE], text[LINESIZE];
                int n, lno, x;

                n = get2();
                lno = get2();
                x = get2();
                getstr(temp);
                getstr(text);
                if (lno)
                        eprintf("%s:%d: ",filename,lno);
                else
                        eprintf("args: ");
                if (n == PP_WARNLEV)
                        eprintf("*** warning: %s ***\n",text);
                else {
                        ++errcount;
                        eprintf("*** %s ***\n",text);
                }
                if(temp[0]){
                        eputs(temp);
                        for(;x;--x)
                                putchar(' ');
                        puts("^");
                }
                if (n == PP_FATERR) errexit();
            }
            break;
        case OP_SYMDEF:     symdef(); break;
        case OP_FATAL:
            a = get2();
            fflush(code);
            symdone();
            _exit(a);

        case OP_NEWLAB:     newlab(); break;
        case OP_LABEL:      label(mapl(get2())); break;
        case OP_JMP:        gen(JMP,mapl(get2()),0); break;
        case OP_JMPEQ:      a = mapl(get2()); gen(JMPEQ,a,get2()); break;
        case OP_GOTO:       gen(GOTO,mapl(get2()),0); break;
        case OP_GLABEL:     gen(LABEL,mapl(get2()),0); break;
        case OP_DLABEL:     label(mapl(get2())); break;

        case OP_LABNEW:
            o = &objs[get2() & 255];
            o->labnum = o->labsp = 0;
#ifdef REGCONTS
            o->labdreg = o->labxreg = NULL;
#endif
            break;
        case OP_SETNUM:     o = &objs[get2() & 255]; o->labnum = mapl(get2());
                            break;
        case OP_LABSP:      objs[get2() & 255].labsp = sp; break;
        case OP_USELABEL:   uselabel(&objs[get2() & 255]); break;
        case OP_JMPLAB:     gen(JMP,setlabel(&objs[get2() & 255]),0); break;
        case OP_JMPLABIF0:
            o = &objs[get2() & 255];
            if (lastst == 0) gen(JMP,setlabel(o),0);
            break;
        case OP_MODNJMP:    modnjmp(&objs[get2() & 255]); break;

#ifdef REGCONTS
        case OP_CLRCONTS:   clrconts(); break;
        case OP_LABNOREGS:
            o = &objs[get2() & 255];
            o->labdreg = o->labxreg = NULL;
            break;
        case OP_REGSTOLAB:
            o = &objs[get2() & 255];
            o->labdreg = dregcont;
            o->labxreg = xregcont;
            break;
        case OP_REGSFROMLAB:
            o = &objs[get2() & 255];
            dregcont = treecopy(o->labdreg);
            xregcont = treecopy(o->labxreg);
            break;
        case OP_REGSNONE:   dregcont = xregcont = NULL; break;
#endif

        case OP_TEST:
            a = get2() & 255;
            b = get2() & 255;
            c = get2();
            t = gettree();
            tranbool(t,&objs[a],&objs[b],c);
            reltree(t);
            break;
        case OP_EXPR:       reltree(tranexp(gettree())); break;
        case OP_SWITCHVAL:  t = gettree(); ldxexp(t); reltree(t); break;
        case OP_LASTST:     lastst = get2(); break;
        case OP_MODSTK:     modstk(get2()); break;
        case OP_RETVAL:     t = gettree(); retval(t); reltree(t); break;
        case OP_RETEND:
            a = get2();
            xmodstk(0,a);
            gen(RETURN,0,0);
            break;

        case OP_FUNCINIT:   callflag = maxpush = sp = 0; break;
        case OP_STLEVSP:    sp = get2(); break;
        case OP_REGPARM:    a = get2(); gen(a,get2()-sp); break;
        case OP_STARTFUNC:
            a = get2();
            b = get2();
#ifdef PROF
            if (pflag) b = mapl(b);     /* else it was never set */
#endif
#ifdef FUNCNAME
            fnline = get2();
#else
            get2();
#endif
            ftype = get2();
            getstr(name);
#ifdef PROF
            startfunc(name,a,b);
#else
            startfunc(name,a);
#endif
            break;
        case OP_ENDFUNC:    endfunc(); break;
#ifdef PROF
        case OP_PROFNAME:   a = mapl(get2()); getstr(name); profname(name,a);
                            break;
#endif
        case OP_FUNCRET:
            if (lastst != RETURN) gen(RETURN,0,0);
            lastst = 0;
            break;
        case OP_BLOCKSTART:
            a = get2();
            if (maxpush > a) maxpush = a;
            sp = modstk(a);
            break;
        case OP_BLOCKEND:
            a = get2();
            sp = (lastst != RETURN) ? modstk(a) : a;
            break;
        case OP_DATAREF:
            a = get2();
            t = gettree();
            datflag = 1;
            deref(NODE,t,a);
            datflag = 0;
            reltree(t);
            break;

        case OP_EPILOGUE:
            endsect();
            if (errcount) ol("fail source errors");
            if (ferror(code)) fatal(M_ERROR_WRITING_ASSEMBLY);
            fflush(code);
            if (errcount) {
                fprintf(stderr,"errors: %d\n",errcount);
                symdone();
                exit(1);
            }
            symdone();
            exit(0);

        default:
            fprintf(stderr,"wcc68: bad intermediate file (request %d)\n",op);
            symdone();
            exit(1);
    }
}


main(argc,argv)
char **argv;
{
    register char *p;
    register int c;
    int tidy();

#ifdef __unix__
    signal(SIGINT,(void (*)(int)) tidy);
#else
    intercept(tidy);
#endif

    in = stdin;
    code = stdout;
    while (--argc > 0) {
        if (*(p = *++argv) == '-') {
            if (p[1] == 'o' && p[2] == '=') {
                if ((code = fopen(p + 3,"w")) == NULL) {
                    fprintf(stderr,"can't open %s\n",p + 3);
                    exit(1);
                }
            } else {
                fprintf(stderr,"unknown flag: %s\n",p);
                exit(1);
            }
        } else if ((in = fopen(p,"r")) == NULL)
            fatal(M_CANT_OPEN_INPUT_FILE);
    }

    while ((c = IRGET()) != EOF) {
        if (c == IR_LREF) {
            c = get2();
            olbl(mapl(c));
        } else if (c == IR_REQ) request(get1());
        else OPUT(c);
    }

    /* pass 1 ended without its last request */
    fflush(code);
    symdone();
    exit(1);
}
