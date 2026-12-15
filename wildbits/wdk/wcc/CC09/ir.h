/*  ir.h - what pass 1 asks of pass 2 (step 34, DESIGN.md D74)

    wcc68 is becoming two passes: pass 1 reads, declares and builds trees,
    pass 2 makes the code. Pass 2 owns every label number, the label
    objects (labstruc), the register contents (REGCONTS) and the stack
    state (sp, stlev, maxpush, lastst), so pass 1 touches them only through
    these macros. In the one-pass wcc68 each expands to exactly the code it
    replaced, so its output and the F256 module stay byte-identical. In
    pass 1 of the split build (WPASS1) each writes a record for pass 2
    (ir1.c), which pass 2 reads and carries out (ir2.c).

    wcpp doesn't expand a macro inside an argument of the same macro
    (IR_SETNUM(a,IR_SETNUM(b,0)) fails on the 6809), hence the 2 and 3
    forms.

    Label objects are named, not pointed to: IR_USELABEL(brk), not
    uselabel(&brk). A label id is what getlabel() returns; in the one-pass
    build it is the label number itself, in pass 1 a number of its own that
    pass 2 turns into the real one, in the same order as the one-pass
    wcc68 would have taken it.
*/

/* The intermediate file: assembly text, copied by pass 2, with two kinds
 * of escape. IR_LREF and a 2-byte label id stand for "_N", the label's
 * number; IR_REQ and an operation code start a request. Numbers are 2
 * bytes, high byte first, on every host. In a tree (ir1.c puttree) a
 * number is 1 byte if 0..127, 2 if 128..32,511 ($80 + high, low), else
 * 3 ($FF, high, low); a node is a byte of flags (TF_ below: which fields
 * follow), its op, type and the fields; a name is its symbol's handle,
 * whose fields went before in an OP_SYMDEF. */
#define TF_NODE         1       /* a node, not NULL */
#define TF_SIZE         2       /* size follows (else 0) */
#define TF_LNO          4       /* lno follows (else the current line) */
#define TF_COL          8       /* column follows (else no position) */
#define TF_SUX          16
#define TF_MOD          32      /* modifier */
#define TF_VAL          64      /* value follows (else 0) */
#define IR_LREF         1
#define IR_REQ          2

#define OP_LABEL        1       /* id: label(n) */
#define OP_JMP          2       /* id */
#define OP_JMPEQ        3       /* id, value */
#define OP_GOTO         4       /* id */
#define OP_GLABEL       5       /* id */
#define OP_NEWLAB       6       /* a label id is taken: pass 2 numbers it */
#define OP_LABNEW       7       /* obj: a label object, zeroed */
#define OP_SETNUM       8       /* obj, id */
#define OP_LABSP        9       /* obj */
#define OP_USELABEL     10      /* obj */
#define OP_JMPLAB       11      /* obj */
#define OP_JMPLABIF0    12      /* obj */
#define OP_MODNJMP      13      /* obj */
#define OP_CLRCONTS     14
#define OP_LABNOREGS    15      /* obj */
#define OP_REGSTOLAB    16      /* obj */
#define OP_REGSFROMLAB  17      /* obj */
#define OP_REGSNONE     18
#define OP_TEST         19      /* true obj, false obj, nj, tree */
#define OP_EXPR         20      /* tree */
#define OP_SWITCHVAL    21      /* tree */
#define OP_LASTST       22      /* value */
#define OP_MODSTK       23      /* value */
#define OP_RETVAL       24      /* ftype, tree */
#define OP_RETEND       25      /* ftype */
#define OP_FUNCINIT     26
#define OP_STLEVSP      27      /* value */
#define OP_REGPARM      28      /* register, offset */
#define OP_STARTFUNC    29      /* flag, profile label id, line, name */
#define OP_ENDFUNC      30
#define OP_PROFNAME     31      /* id, name */
#define OP_FUNCRET      32
#define OP_BLOCKSTART   33      /* stlev */
#define OP_BLOCKEND     34      /* level */
#define OP_DLABEL       35      /* id */
#define OP_DATAREF      36      /* offset, tree */
#define OP_EPILOGUE     37
#define OP_ERROR        38      /* lno, column, line kind, line, message */
#define OP_POS          39      /* lineno, symline, column */
#define OP_LINE         40      /* line, then 0 (lastline is pass 2's
                                   line before) or 1 and lastline */
#define OP_FILE         41      /* filename */
#define OP_HEADER       42      /* sflag, pflag */
#define OP_FATAL        43      /* exit status */
#define OP_PPMSG        44      /* wcpp's message: kind, lno, column,
                                   line, message (get.c) */
#define OP_SYMDEF       45      /* handle, type, storage, offset, volatile,
                                   name:
                                   a symbol's fields, before a tree that
                                   uses them, when they changed */
#define PP_FATERR       '1'     /* get.c's kinds of wcpp message */
#define PP_WARNLEV      'W'

#ifndef WPASS1

/* label numbers */
#define IR_NEWLAB()             getlabel()
#define IR_LABEL(n)             label(n)
#define IR_JMP(n)               gen(JMP,n,0)
#define IR_JMPEQ(n,v)           gen(JMPEQ,n,v)
#define IR_GOTO(n)              gen(GOTO,n,0)
#define IR_GLABEL(n)            gen(LABEL,n,0)
#define IR_STRLAB(f)            fprintf(f,"%c%d",UNIQUE,symval = IR_NEWLAB())

/* label objects */
#define LABREF(o)               (&(o))
#define IR_LABNEW(o)
#define IR_SETNUM(o,v)          ((o).labnum = (v))
#define IR_SETNUM2(a,b,v)       ((a).labnum = (b).labnum = (v))
#define IR_SETNUM3(a,b,c,v)     ((a).labnum = (b).labnum = (c).labnum = (v))
#define IR_LABSP(o)             ((o).labsp = sp)
#define IR_LABSP2(a,b)          ((a).labsp = (b).labsp = sp)
#define IR_USELABEL(o)          uselabel(&(o))
#define IR_USELABP(p)           uselabel(p)
#define IR_JMPLAB(o)            gen(JMP,setlabel(&(o)),0)
#define IR_JMPLABIF0(o)         if (lastst == 0) gen(JMP,setlabel(&(o)),0)
#define IR_MODNJMP(p)           modnjmp(p)

/* register contents */
#define IR_CLRCONTS()           clrconts()
#define IR_LABNOREGS(o)         ((o).labdreg = (o).labxreg = NULL)
#define IR_LABNOREGS2(a,b)      ((a).labdreg = (a).labxreg = (b).labdreg = \
                                 (b).labxreg = NULL)
#define IR_LABNOREGS3(a,b,c)    ((a).labdreg = (a).labxreg = (b).labdreg = \
                                 (b).labxreg = (c).labdreg = (c).labxreg = NULL)
#define IR_REGSTOLAB(o)         (o).labdreg = dregcont; (o).labxreg = xregcont
#define IR_REGSFROMLAB(o)       dregcont = treecopy((o).labdreg); \
                                xregcont = treecopy((o).labxreg)
#define IR_REGSNONE()           (dregcont = xregcont = NULL)

/* statements */
#define IR_TEST(t,tl,fl,nj)     dotest(t,&(tl),&(fl),nj)
#define IR_TESTP(t,tl,fl,nj)    dotest(t,tl,fl,nj)
#define IR_EXPR(t)              tranexp(t)
#define IR_SWITCHVAL(t)         ldxexp(t)
#define IR_LASTST(v)            (lastst = (v))
#define IR_MODSTK(n)            modstk(n)
#define IR_RETEND()             xmodstk(0,ftype); gen(RETURN,0,0)

/* functions and blocks (declare.c); stlev, the locals' layout, is pass 1's */
#define IR_FUNCINIT(r,l)        (callflag = (r) = (l) = maxpush = sp = 0)
#define IR_STLEVSP(l,v)         ((l) = sp = (v))
#define IR_REGPARM(r,off)       gen(r,(off)-sp)
#define IR_STARTFUNC            startfunc
#define IR_ENDFUNC              endfunc
#define IR_PROFNAME             profname
#define IR_FUNCRET()            if (lastst != RETURN) gen(RETURN,0,0); \
                                lastst = 0
#define IR_BLOCKSTART(l)        if (maxpush > (l)) maxpush = (l); \
                                sp = modstk(l)
#define IR_BLOCKEND(l)          (sp = (lastst != RETURN) ? modstk(l) : (l))

/* data (inits.c, local.c, lex.c): text, except where a label id or code
 * generation is involved. label() also clears lastst, so a data label
 * is a request, not text */
#define IR_DOLBL(n)             olbl(n)
#define IR_DLABEL(n)            label(n)
#define IR_DATAREF(t,off)       datflag = 1; deref(NODE,t,off); datflag = 0

/* the end of the file: strings, the closing endsect */
#define IR_EPILOGUE             epilogue

#else   /* WPASS1: each becomes a record (ir1.c) */

int ir_newlab(), ir_setnum(), ir_op(), ir_op1(), ir_op2(), ir_flbl(),
    ir_labnew(), ir_lab(), ir_test(), ir_dataref(), ir_startfunc(),
    ir_endfunc(), ir_profname(), ir_header(), ir_epilogue(), ir_error(),
    ir_fatal(), ir_ppmsg(), ir_symgone();
expnode *ir_tree();

#define IR_NEWLAB()             ir_newlab()
#define IR_LABEL(n)             ir_op1(OP_LABEL,n)
#define IR_JMP(n)               ir_op1(OP_JMP,n)
#define IR_JMPEQ(n,v)           ir_op2(OP_JMPEQ,n,v)
#define IR_GOTO(n)              ir_op1(OP_GOTO,n)
#define IR_GLABEL(n)            ir_op1(OP_GLABEL,n)
#define IR_STRLAB(f)            ir_flbl(f,symval = ir_newlab())

#define LABREF(o)               (&(o))
#define IR_LABNEW(o)            ir_labnew(&(o))
#define IR_SETNUM(o,v)          ir_setnum(&(o),v)
#define IR_SETNUM2(a,b,v)       ir_setnum(&(a),ir_setnum(&(b),v))
#define IR_SETNUM3(a,b,c,v)     ir_setnum(&(a),ir_setnum(&(b),ir_setnum(&(c),v)))
#define IR_LABSP(o)             ir_lab(OP_LABSP,&(o))
#define IR_LABSP2(a,b)          (ir_lab(OP_LABSP,&(b)), ir_lab(OP_LABSP,&(a)))
#define IR_USELABEL(o)          ir_lab(OP_USELABEL,&(o))
#define IR_USELABP(p)           ir_lab(OP_USELABEL,p)
#define IR_JMPLAB(o)            ir_lab(OP_JMPLAB,&(o))
#define IR_JMPLABIF0(o)         ir_lab(OP_JMPLABIF0,&(o))
#define IR_MODNJMP(p)           ir_lab(OP_MODNJMP,p)

#define IR_CLRCONTS()           ir_op(OP_CLRCONTS)
#define IR_LABNOREGS(o)         ir_lab(OP_LABNOREGS,&(o))
#define IR_LABNOREGS2(a,b)      (IR_LABNOREGS(a), IR_LABNOREGS(b))
#define IR_LABNOREGS3(a,b,c)    (IR_LABNOREGS(a), IR_LABNOREGS(b), \
                                 IR_LABNOREGS(c))
#define IR_REGSTOLAB(o)         ir_lab(OP_REGSTOLAB,&(o))
#define IR_REGSFROMLAB(o)       ir_lab(OP_REGSFROMLAB,&(o))
#define IR_REGSNONE()           ir_op(OP_REGSNONE)

#define IR_TEST(t,tl,fl,nj)     ir_test(t,&(tl),&(fl),nj)
#define IR_TESTP(t,tl,fl,nj)    ir_test(t,tl,fl,nj)
#define IR_EXPR(t)              ir_tree(OP_EXPR,t)
#define IR_SWITCHVAL(t)         ir_tree(OP_SWITCHVAL,t)
#define IR_LASTST(v)            ir_op1(OP_LASTST,v)
#define IR_MODSTK(n)            ir_op1(OP_MODSTK,n)
#define IR_RETEND()             ir_op1(OP_RETEND,ftype)

#define IR_FUNCINIT(r,l)        ((r) = (l) = 0, ir_op(OP_FUNCINIT))
#define IR_STLEVSP(l,v)         ((l) = (v), ir_op1(OP_STLEVSP,l))
#define IR_REGPARM(r,off)       ir_op2(OP_REGPARM,r,off)
#define IR_STARTFUNC            ir_startfunc
#define IR_ENDFUNC              ir_endfunc
#define IR_PROFNAME             ir_profname
#define IR_FUNCRET()            ir_op(OP_FUNCRET)
#define IR_BLOCKSTART(l)        ir_op1(OP_BLOCKSTART,l)
#define IR_BLOCKEND(l)          ir_op1(OP_BLOCKEND,l)

#define IR_DOLBL(n)             ir_flbl(code,n)
#define IR_DLABEL(n)            ir_op1(OP_DLABEL,n)
#define IR_DATAREF(t,off)       ir_dataref(t,off)

#define IR_EPILOGUE             ir_epilogue

#endif
