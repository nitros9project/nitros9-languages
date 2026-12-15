/*  ir1.c - pass 1's side of the intermediate file (step 34, D74)

    The IR_ macros (ir.h) call these in pass 1 of the split wcc68: each
    writes a record for pass 2 (ir2.c) to the output, which in pass 1 is
    the intermediate file. Assembly text pass 1 makes itself goes there as
    it is, through the output functions below; a label in it is IR_LREF
    and the label's id, since only pass 2 knows its number.

    Before a request, pass 1 sends what pass 2 needs to report an error
    the way the one-pass wcc68 would: the file name, the current and
    previous lines and the lexer's position (ir_pos). Pass 1's own error
    messages go into the file too (ir_error), so pass 2 prints every
    message in its order and keeps the count.
*/

#include "cj.h"
#include "ir.h"

static direct int nextobj;      /* label object ids, 1..255 */
static direct int lastno = -1, lastsym = -1, lastcol = -1;
direct int irnewfile;           /* get.c: the file name changed */

/* A byte to the file. On the 6809 most go straight into stdio's buffer:
 * a function call per byte was a sixth of pass 1's time on te. irlim is
 * the buffer's end less one once putc has set the file up (as putc.a's
 * own fast path requires), else 0; the text pass 1 writes through stdio
 * itself uses the same buffer, so the order stays */
#ifdef _OS9
static char *irlim;
#define IRPUT(c)    (code->_ptr < irlim ? (*code->_ptr++ = (c)) : irslow(c))
#define FASTMASK    (_INIT|_WRITTEN|_ERR|_SCF|_WRITE|_UNBUF)

static
irslow(c)
{
    putc(c,code);
    irlim = (code->_flag & FASTMASK) == (_INIT|_WRITTEN|_WRITE)
                ? code->_end - 1 : 0;
}

/* the high and low bytes without a shift (on the 6809 a library loop) */
#define HIB(n)      (((unsigned char *) &(n))[0])
#define LOB(n)      (((unsigned char *) &(n))[1])
#else
#define IRPUT(c)    putc(c,code)
#define HIB(n)      (((n) >> 8) & 0xff)
#define LOB(n)      ((n) & 0xff)
#endif

/* numbers are 2 bytes, high first */
static
put2(n)
{
    IRPUT(HIB(n));
    IRPUT(LOB(n));
}

/* a number in a tree or symbol: 1, 2 or 3 bytes (ir.h) */
static
putv(n)
int n;
{
    if (n >= 0 && n < 0x80) IRPUT(n);
    else if (n >= 0 && n < 0x7F00) {
        IRPUT(0x80 + HIB(n));
        IRPUT(LOB(n));
    } else {
        IRPUT(0xff);
        put2(n);
    }
}

static
putstr(s)
register char *s;
{
    while (*s) IRPUT(*s++);
    IRPUT(0);
}

/* the lexer's position and lines, when they have changed */
static
ir_pos()
{
    register int col;

    if (irnewfile) {
        irnewfile = 0;
        IRPUT(IR_REQ);
        IRPUT(OP_FILE);
        putstr(filename);
    }
    if (lineno != lastno) {
        IRPUT(IR_REQ);
        IRPUT(OP_LINE);
        putstr(line);
        /* the line before is the one pass 2 has, unless lines were
         * skipped (no request on them) or a new file began */
        if (lastno >= 0 && lineno == lastno + 1) IRPUT(0);
        else {
            IRPUT(1);
            putstr(lastline);
        }
    }
    col = symptr - line;
    if (lineno != lastno || symline != lastsym || col != lastcol) {
        lastno = lineno;
        lastsym = symline;
        lastcol = col;
        IRPUT(IR_REQ);
        IRPUT(OP_POS);
        put2(lineno);
        put2(symline);
        put2(col);
    }
}

static
req(op)
{
    ir_pos();
    IRPUT(IR_REQ);
    IRPUT(op);
}

ir_op(op)
{
    req(op);
}

ir_op1(op,a)
{
    req(op);
    put2(a);
}

ir_op2(op,a,b)
{
    req(op);
    put2(a);
    put2(b);
}

ir_newlab()
{
    ir_op(OP_NEWLAB);
    return ++curlabel;
}

/* "_N" for label id n, in the text */
ir_flbl(f,n)
FILE *f;
{
    putc(IR_LREF,f);
    putc((n >> 8) & 0xff,f);
    putc(n & 0xff,f);
}

ir_labnew(o)
register labstruc *o;
{
    if (++nextobj > 255) nextobj = 1;
    o->labid = nextobj;
    o->labnum = 0;
    ir_op1(OP_LABNEW,nextobj);
}

ir_setnum(o,v)
register labstruc *o;
{
    o->labnum = v;
    ir_op2(OP_SETNUM,o->labid,v);
    return v;
}

ir_lab(op,o)
labstruc *o;
{
    ir_op1(op,o->labid);
}

/* Symbols pass 2 has been sent, by handle: the fields it has, in banked
 * records (h, type, storage, offset, next), chained from symsent[] */
#define SS_H        0
#define SS_TYPE     1
#define SS_STORAGE  2
#define SS_OFFSET   3
#define SS_NEXT     4
static SYM symsent[128];

static FIELD *
sentrec(r)
{
    return (FIELD *) bank_ptr(r);
}

/* the symbols a tree names, sent where pass 2 doesn't have their fields */
static
symdefs(p)
register expnode *p;
{
    register FIELD *f;
    SYM s, r;
    int type, storage, offset, vol;

    for ( ; p; p = p->right) {
        symdefs(p->left);
        if (p->op != NAME || (s = p->val.sp) == 0) continue;
        {
            register symrec *q = SYMP(s);

            type = q->type;
            storage = q->storage;
            offset = q->offset;
        }
        vol = isvol(s);         /* with the storage class in the record */
        for (r = symsent[s & 127]; r; r = f[SS_NEXT])
            if ((f = sentrec(r))[SS_H] == s) break;
        if (r && f[SS_TYPE] == type && f[SS_STORAGE] == (storage | vol << 8)
              && f[SS_OFFSET] == offset)
            continue;
        if (r == 0) {
            r = bank_alloc(5 * sizeof(FIELD));
            f = sentrec(r);
            f[SS_H] = s;
            f[SS_NEXT] = symsent[s & 127];
            symsent[s & 127] = r;
        }
        f[SS_TYPE] = type;
        f[SS_STORAGE] = storage | vol << 8;
        f[SS_OFFSET] = offset;
        req(OP_SYMDEF);
        put2(s);
        putv(type);
        putv(storage);
        putv(offset);
        putv(vol);
        putstr(symname(s));
    }
}

/* a symbol is freed (symdb.c): its handle may come back as another */
ir_symgone(s)
SYM s;
{
    register FIELD *f;
    register SYM r;

    for (r = symsent[s & 127]; r; r = f[SS_NEXT])
        if ((f = sentrec(r))[SS_H] == s) {
            f[SS_H] = 0;
            return;
        }
}

/* an expression tree, depth first: each node's flags, op, type, the
 * fields that aren't 0 (or the current line), its value as its op
 * needs it, then its left and right subtrees */
static
puttree(p)
register expnode *p;
{
    register int flags;

    if (p == NULL) {
        IRPUT(0);
        return;
    }
    flags = TF_NODE;
    if (p->size) flags |= TF_SIZE;
    if (p->lno != lineno) flags |= TF_LNO;
    if (p->pnt) flags |= TF_COL;
    if (p->sux) flags |= TF_SUX;
    if (p->modifier) flags |= TF_MOD;
    switch (p->op) {
        case NAME:
        case LCONST:
#ifdef DOFLOATS
        case FCONST:
#endif
            flags |= TF_VAL;
            break;
        default:
            if (p->val.num) flags |= TF_VAL;
    }
    IRPUT(flags);
    IRPUT(p->op);
    putv(p->type);
    if (flags & TF_SIZE) putv(p->size);
    if (flags & TF_LNO) putv(p->lno);
    if (flags & TF_COL) putv(p->pnt - line);
    if (flags & TF_SUX) putv(p->sux);
    if (flags & TF_MOD) putv(p->modifier);
    switch (p->op) {
        case NAME:
            put2(p->val.sp);
            break;
        case LCONST:
            put2((int) (*p->val.lp >> 16));
            put2((int) *p->val.lp);
            break;
#ifdef DOFLOATS
        case FCONST:
            {
                register unsigned char *b = (unsigned char *) p->val.dp;
                register int n;

                n = p->type == FLOAT ? sizeof(FLOATYPE) : sizeof(DBLETYPE);
                IRPUT(n);
                while (n--) IRPUT(*b++);
            }
            break;
#endif
        default:
            if (flags & TF_VAL) putv(p->val.num);
    }
    puttree(p->left);
    puttree(p->right);
}

expnode *
ir_tree(op,t)
expnode *t;
{
    symdefs(t);
    req(op);
    puttree(t);
    return t;
}

ir_test(t,tl,fl,nj)
expnode *t;
labstruc *tl, *fl;
{
    if (t) {
        symdefs(t);
        req(OP_TEST);
        put2(tl->labid);
        put2(fl->labid);
        put2(nj);
        puttree(t);
        reltree(t);
    }
}

ir_dataref(t,off)
expnode *t;
{
    symdefs(t);
    req(OP_DATAREF);
    put2(off);
    puttree(t);
}

#ifdef PROF
ir_startfunc(name,flag,lab)
#else
ir_startfunc(name,flag)
#endif
char *name;
{
#ifdef FUNCNAME
    extern direct int fnline;
#endif

    req(OP_STARTFUNC);
    put2(flag);
#ifdef PROF
    put2(lab);
#else
    put2(0);
#endif
#ifdef FUNCNAME
    put2(fnline);
#else
    put2(0);
#endif
    put2(ftype);
    putstr(name);
}

ir_endfunc()
{
    req(OP_ENDFUNC);
}

ir_profname(name,lab)
char *name;
{
    req(OP_PROFNAME);
    put2(lab);
    putstr(name);
}

ir_header()
{
    IRPUT(IR_REQ);
    IRPUT(OP_HEADER);
    put2(sflag | (mflag << 1));     /* -m in bit 1 (D90) */
#ifdef PROF
    put2(pflag);
#else
    put2(0);
#endif
}

/* the end: the strings, with their label ids, then the request */
ir_epilogue()
{
    register int c;

    if (strfile) {
        fclose(strfile);
        if ((strfile = fopen(strname,"r")) == NULL)
            fatal(M_CANT_READ_STRINGS_FILE);
        while ((c = getc(strfile)) != EOF) IRPUT(c);
        if (ferror(strfile)) fatal(M_DUMPSTRINGS);
        rmstrings();
    }
    req(OP_EPILOGUE);
}

/* doerr()'s message, for pass 2 to print (misc.c) */
ir_error(n,errstr,lno)
char *errstr;
{
    ir_pos();
    IRPUT(IR_REQ);
    IRPUT(OP_ERROR);
    put2(lno);
    put2(n);
    if (lno == lineno) {
        IRPUT(1);
        putstr(line);
    } else if (lno == lineno - 1) {
        IRPUT(1);
        putstr(lastline);
    } else IRPUT(0);
    putstr(msg(errstr));
    fflush(code);       /* kept if pass 1 then crashes */
    if (++errcount > 30) {
        fflush(code);
        tidy();
    }
}

/* wcpp's message from the .i file (get.c), for pass 2 to print */
ir_ppmsg(n,temp,lno,x,text)
char *temp, *text;
{
    ir_pos();
    IRPUT(IR_REQ);
    IRPUT(OP_PPMSG);
    put2(n);
    put2(lno);
    put2(x);
    putstr(temp);
    putstr(text);
    fflush(code);
    if (n != PP_WARNLEV) ++errcount;
}

/* pass 1 stops: pass 2 stops there too, with the same status */
ir_fatal(status)
{
    IRPUT(IR_REQ);
    IRPUT(OP_FATAL);
    put2(status);
    fflush(code);
}


/* Pass 1's assembly text (codgen.c has pass 2's): no olbl() or label()
 * here, since a label number is pass 2's (IR_DOLBL, IR_DLABEL) */

ot(s)
char *s;
{
    putc(' ',code);
    os(s);
}

ol(s)
char *s;
{
    ot(s);
    nl();
}

nl()
{
    putc('\n',code);
}

ob(b)
{
    putc(b,code);
}

os(s)
char *s;
{
    fputs(s,code);
}

od(n)
{
#ifdef _OS9
    fprintf(code,"%d",n & 0xFFFF);
#else
    fprintf(code,"%hd",n & 0xFFFF);
#endif
}

on(s)
char *s;
{
    if (mflag) putc('_',code);  /* CMOC's names (D90) */
    fprintf(code,"%s",s);
}

nlabel(ptr,scope)
char *ptr;
{
    on(ptr);
    if (scope) ob(':');
    nl();
}

/* a constant's words (inits.c's datdef), as codgen.c's defcon */
defcon(p,n,f)
register int16_t *p;
int n, f;
{
    register int i;

    if (f == 1 && mflag) {     /* -m: CMOC's float, an IEEE single (D94) */
        unsigned char b[4];

        defword();
        if (p) ieee32((unsigned char *) p,b);
        else b[0] = b[1] = b[2] = b[3] = 0;
        od((short) ((b[0] << 8) | b[1]));
        ob(',');
        od((int16_t) ((b[2] << 8) | b[3]));
        nl();
        return;
    }
    defword();
    if (n == 1) od((int) (INTP) p);
    else if (p == NULL) {
        for (i = 1; i++ < n; ) os("0,");
        ob('0');
#ifdef FP6809
    } else if (f == 1) {
        register unsigned char *b = (unsigned char *) p;

        for (i = 0; i < n; ++i, b += 2) {
            od((short) ((b[0] << 8) | b[1]));
            if (i != n - 1) ob(',');
        }
#endif
    } else {
# ifdef _LIL_END
        p += (n - 1);
        for (i = n; i > 0; --i){
            od(*p--);
            if (i > 1) ob(',');
        }
#else
        for (i = 0; i < n; ++i){
            od(*p++);
            if (i != n - 1) ob(',');
        }
#endif
    }
    nl();
}
