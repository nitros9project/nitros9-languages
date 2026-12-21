/*
     Modification history for optim.c:
        22-May-83       Install better tree folder.
        25-May-83       Make better use of register variables.
        11-Apr-84       Conversion for UNIX.
        11-Feb-86 LAC   fixed array subscript ordering bug.
*/

#include "cj.h"
#include "ir.h"

extern int ininit;      /* declare.c (D134) */
#define swap(type,x,y)  {type t;t = x;x = y;y = t;}



/* -m (CMOC's convention): a call returning a struct passes the address
 * to put it at as a hidden argument, pushed last: the call site's own
 * static buffer. The callee copies its value there and, as wcc's
 * functions always did, returns that address in D (structret, stats.c),
 * which the call's value is (CMOC's callers reload it; wcc links no
 * CMOC objects). As the long's _flacc (D90) and Microware's static
 * return buffer: used at once, before the call site runs again. */
static
hidret(tree)
register expnode *tree;
{
    register expnode *a, *b;
    register symrec *p;
    SYM buf;
    int lno;
    char *pnt;

    lno = tree->lno;
    pnt = tree->pnt;
    buf = symanon();
    p = SYMP(buf);
    p->type = tree->type;
    p->size = tree->size;
    p->dims = tree->dimptr;
    p->storage = STATIC;
    p->blklev = 1;
    SP_OFFSET(buf,IR_NEWLAB());
    locstat(SG_OFFSET(buf),SG_SIZE(buf),0);
    b = optnode(newnode(NAME,0,0,buf,lno,pnt));
    b = optnode(newnode(AMPER,b,0,0,lno,pnt));
    b = optnode(newnode(ARG,b,0,0,lno,pnt));
    if ((a = tree->right) == 0) tree->right = b;
    else {
        while (a->right) a = a->right;
        a->right = b;
    }
}


/* optim()'s work on one node whose children are done: type it, fold it,
 * and the rewrites after (step 34: also used by strass for the nodes it
 * builds over operands already optimised) */
expnode *
optnode(tree)
register expnode *tree;
{
    register expnode *lhs,*rhs,*tptr;
    int op;

    tree = chtype(tree);
    if (tree->op == CALL && (tree->type == STRUCT || tree->type == UNION)) {
        /* a function returning a struct returns its address (step 34):
         * the call is *(address), so f().x, s = f() and g(f()) work */
        if (mflag) hidret(tree);
        tree->type = incref(tree->type);
        tree = chtype(newnode(STAR,tree,0,0,tree->lno,tree->pnt));
    }

    if (isleaf(tree)) return tree;

    tree = fold(tree);
    lhs = tree->left;
    rhs = tree->right;

    if ((op = tree->op) == QUERY && lhs->op == CONST) {
        if (lhs->val.num) {
            tptr = rhs->left;
            reltree(rhs->right);
        } else {
            tptr = rhs->right;
            reltree(rhs->left);
        }
        release(rhs);
        release(lhs);
        release(tree);
        tree = tptr;
    } else if ((op == STAR && lhs->op == AMPER)
                        || (op == AMPER && lhs->op == STAR)) {
        tptr = lhs->left;
        tptr->type = tree->type;
        tptr->size = tree->size;
        tptr->dimptr = tree->dimptr;    /* devsys (step 34): it kept its
                                         * own, and (*tab[1])(x) lost
                                         * the prototype */
        release(tree);
        release(lhs);
        tree=tptr;
    }
    return tree;
}

expnode *
optim(tree)
register expnode *tree;
{
    register expnode *lhs,*rhs,*tptr;
    int op;

#ifdef DEBUG
/*    fprintf(stderr,"**optim: entry\n");*/
#endif
    if (tree) {
#ifdef PTREE
        if (dflag && tcount++==0) prtree(tree,"optim (before):");
#endif
        tree->left=optim(tree->left);
        if (tree->op == DOT || tree->op == ARROW) memberof(tree);
        tree->right=optim(tree->right);

        tree = optnode(tree);
#ifdef PTREE
        if (dflag && --tcount==0) prtree(tree,"optim (after):");
#endif
    }
#ifdef DEBUG
/*    fprintf(stderr,"**optim: exit\n");*/
#endif
    return tree;
}


static expnode *lfold();

expnode *
fold(tree)
register expnode *tree;
{
    register expnode *lhs,*rhs,*ptr;
    register int op,opl,opr;

    if (!tree) return NULL;

    lhs = tree->left;
    rhs = tree->right;

    if (isbin(op = tree->op) || op == DBLAND || op == DBLOR) {
        if ((opl = (lhs->op == CONST)) & (opr = (rhs->op == CONST)))
            goto doop;
        /* a long constant on either side and a constant on the other
         * (C89's constant expressions: "int a = 65536L > 0;") */
        if ((opl || lhs->op == LCONST) && (opr || rhs->op == LCONST))
            return lfold(tree);
        /* here, either lhs or rhs (or both) is not a constant */
        if (opl)
            switch (op) {
                /* comutative operators */
                case PLUS:
                case TIMES:
                case AND:
                case OR:
                case XOR:
                    /* the right node is not a constant - see above
                     * we are free to swap left and right
                     * to make life easier below.
                     */
                    ptr = lhs;
                    tree->left = lhs = rhs;
                    tree->right = rhs = ptr;
                    opr = 1;
                    /* now the left node is not a constant but the
                     * right node is.
                     */
            }

        switch (op) {
            case OR:
            case XOR:
                if (opr && rhs->val.num == 0) goto justleft;
                break;
            case PLUS:
                if (opr) {
                    /* right node constant - three cases can be collapsed */
                    if (rhs->val.num) {
                        switch (lhs->op) {
                            /* two cases here */
                            case AMPER:
                                lhs->left->modifier += rhs->val.num;
justleft:                       /* delete tree and rhs */
                                ptr=lhs;
                                release(tree);
                                release(rhs);
                                tree=ptr;
                                break;
                            case PLUS:
                                /* the constant subtractions lower
                                 * in the tree have gone
                                 */
                                if (lhs->right->op == CONST) {
                                    lhs->right->val.num += rhs->val.num;
                                    goto justleft;
                                }
                        }
                    } else
                        /* adding zero */
                        goto justleft;
                        /* no other cases can be collapsed */
                }
                break;
            case MINUS:
                if (opr) {
                    rhs->val.num = -rhs->val.num;
                    tree->op = PLUS;
                    return fold(tree);
                } else if (opl && lhs->val.num == 0) {
                    tree->op=NEG;
                    tree->left=rhs;
                    tree->right=NULL;
                    release(lhs);
                }
                break;
            case AND:
                if (opr && rhs->val.num == 0) goto makezero;
                break;
            case TIMES:
                if (opr)
                    switch (rhs->val.num) {
                        case 0:   goto makezero;
                        case 1:   goto justleft;
                        default:
                            if (lhs->op == TIMES
                                        && lhs->right->op == CONST) {
                                lhs->right->val.num *= rhs->val.num;
                                goto justleft;
                            }
                    }
                break;
            case DIV:
                if (opr && rhs->val.num == 1) goto justleft;
                else if (opl && lhs->val.num == 0) {
makezero:           tree->op=CONST;
                    tree->val.num=0;
                    tree->left=tree->right=NULL;
                    release(lhs);
                    release(rhs);
                }
                break;
        }
    } else
        switch (op) {
            case NOT:
            case COMPL:
            case NEG:
                if(lhs->op==CONST) {
doop:               tree->op=CONST;
                    tree->sux = 0;
#ifdef _OS9
                    tree->val.num=constop(op,lhs->val.num,rhs ? rhs->val.num : 0);
#else
                    /* the 6809's 16-bit int (D91): with Linux's 32 bits,
                     * 0x1234 * 16 stayed 74560, written as 9024 but not
                     * the same constant to the register tracking */
                    tree->val.num=(int) (short) constop(op,lhs->val.num,
                                                        rhs ? rhs->val.num : 0);
#endif
                    tree->left=tree->right=NULL;
                    release(lhs);
                    release(rhs);
                } else if(lhs->op == LCONST) {
                    long *p;

                    if (op == NOT)  /* an int: !5L is 0, not 5L */
                        return lfold(tree);
                    if ((p = lhs->val.lp) == NULL)
                        p = lgrab();
                    switch (op) {
                        case NEG:      *p = -*p; break;
                        case COMPL:    *p = ~*p; break;
                    }
#ifndef _OS9
                    *p = (int) *p;  /* the 6809's 32 bits */
#endif
                    lhs->val.lp = p;
                    release(tree);
                    tree = lhs;
                }
#ifdef DOFLOATS
                else if (lhs->op == FCONST) {
                    DBLETYPE *p;

                    if (p = lhs->val.dp)  /* don't bother if zero */
                        D_NEG(p);      /* can only be NEG */
                    release(tree);
                    tree = lhs;
                }
#endif
        }
    return tree;
}


/* step 34 (C89): an operator on constants of which one is a long
 * (fold): the value at 32 bits on both machines (a host long may be 64);
 * a long result an LCONST, a comparison's or a logical one an int */
#ifdef _OS9
#define U32 unsigned long
#else
#define U32 unsigned
#endif

static long
lval(e)
register expnode *e;
{
    if (e == NULL || e->op != LCONST) return e ? (long) e->val.num : 0;
    return e->val.lp ? *e->val.lp : 0;
}

/* an LCONST operand's cell, or NULL */
static long *
lcell(e)
register expnode *e;
{
    return (e && e->op == LCONST) ? e->val.lp : NULL;
}

static expnode *
lfold(tree)
register expnode *tree;
{
    long l, r, v, *a, *b;
    int uns, op;

    l = lval(tree->left);
    r = lval(tree->right);
    uns = (tree->left->type == ULONG
           || (tree->right && tree->right->type == ULONG));
    op = tree->op;
    if (op >= EQ && op <= UGT) {
        /* <, = and > as bits 2, 1 and 0 for EQ NEQ LEQ LT GEQ GT; the
         * unsigned four as the signed with the sign bits flipped */
        static char rel[] = { 2, 5, 6, 4, 3, 1 };

        if (op >= ULEQ) {
            uns = 1;
            op -= ULEQ - LEQ;
        }
        if (uns) {
            l ^= 0x80000000L;
            r ^= 0x80000000L;
#ifndef _OS9
            l = (int) l;        /* the 6809's 32 bits */
            r = (int) r;
#endif
        }
        v = (rel[op - EQ] >> (l < r ? 2 : l == r)) & 1;
    } else switch (op) {
        case PLUS:  v = l + r; break;
        case MINUS: v = l - r; break;
        case TIMES: v = l * r; break;
        case UDIV:
        case DIV:
        case UMOD:
        case MOD:
            if (r == 0) {
                diverr();
                v = 0;
                break;
            }
            v = (uns || op == UDIV || op == UMOD) ? (U32) l / (U32) r : l / r;
            if (op == MOD || op == UMOD) v = l - v * r;
            break;
        case AND:   v = l & r; break;
        case OR:    v = l | r; break;
        case XOR:   v = l ^ r; break;
        case SHL:   v = l << (int) r; break;
        case USHR:
        case SHR:
            v = (uns || op == USHR) ? (long) ((U32) l >> (int) r)
                                    : l >> (int) r;
            break;
        case DBLAND: v = (l && r); break;
        case DBLOR: v = (l || r); break;
        case NOT:   v = !l; break;
        default:
            return tree;        /* left to the code */
    }
#ifndef _OS9
    v = (int) v;                /* the 6809's 32 bits */
#endif
    a = lcell(tree->left);      /* read before the nodes go back */
    b = lcell(tree->right);
    reltree(tree->left);
    reltree(tree->right);
    tree->left = tree->right = NULL;
    tree->sux = 0;
    if (tree->type == LONG || tree->type == ULONG) {
        long *p;

        /* an operand's cell for the result, the other back to lgrab's
         * list: in pass 1 a cell has one owner (tcopy copies, D120) */
        if ((p = a) == NULL && (p = b) == NULL) p = lgrab();
        else if (p == a) lfree(b);
        *p = v;
        tree->val.lp = p;
        tree->op = LCONST;
        tree->size = LONGSIZE;
    } else {
        lfree(a);
        lfree(b);
        tree->op = CONST;
        tree->val.num = (int) v;
    }
    return tree;
}


isleaf(node)
register expnode *node;
{
    if (node)
        switch (node->op) {
#ifdef USE_YREG
            case YREG:
#endif
            case UREG:
            case CONST:
            case LCONST:
#ifdef  DOFLOATS
            case FCONST:
#endif
            case NAME:
            case STRING:
                return 1;
        }
    return 0;
}


diverr()
{
    error(M_DIVIDE_BY_ZERO);
}


/* D143: "(char) e", "(unsigned char) e" for an e of a wider arithmetic
 * type tl (not a pointer: "(char)&c+1" is old OS-9 code's "(char *)&c
 * + 1", which C leaves to the compiler). DCC kept e as it was (cvt's
 * "case CHAR: t=INT"), so (char) 1000 was 1000 and (unsigned char) -1
 * was -1. Now e & 255 (ldd e, clra: andb #$ff is never written) and,
 * for char, a CTOI around it (sex): the operand is in D before the
 * widening, as a char function's result is. A constant is folded */
narrow(node,t,tl)
register expnode *node;
{
    register expnode *p;

    /* tl INT, LONG, UNSIGN, ULONG, FLOAT or DOUBLE */
    if ((t != CHAR && t != UCHAR) || tl == CHAR || tl == UCHAR
                    || tl == UNDECL || tl >= STRUCT)
        return;
    if (node->op == CONST) {
        node->val.num = t == CHAR ? (char) node->val.num
                                  : node->val.num & 255;
        return;
    }
    wrapop(node,AND);                   /* node: e & 255 */
    node->right = p = newnode(CONST,0,0,255,0,0);
    p->type = INT;
    p->size = node->size = INTSIZE;
    p->sux = 0;
    p->dimptr = 0;
    node->val.num = 0;
    if (t == CHAR) wrapop(node,CTOI);
}


/* node becomes op over a copy of itself (cvt, narrow) */
wrapop(node,op)
register expnode *node;
{
    register expnode *p;

    p = newnode(0,0,0,0,0,0);
    nodecopy(node,p);
    node->op = op;
    node->left = p;
    node->right = NULL;
}


/* mammoth tree type checker.
 * checks for correct descendant nodes,
 * rewrites tree and converts types where neccessary,
 * fills in various node fields according to types and operators.
 * tree should not present any problems to the translator after this.
 */
expnode *
chtype(node)
expnode *node;
{
    register expnode *lhs,*rhs,*eptr;
    register SYM sptr;
    register CELL dptr;
    register int op,size,xtype;
    int t,tl,tr,mosar;
    symrec *rp;

    lhs = node->left;
    rhs = node->right;

    /* defaults */
    xtype = size = INTSIZE;
    dptr = 0;
    t = INT;

#ifdef PTREE
    if (dflag) {
        putchar('\n');
        pnode(node);
    }
#endif
    /* C89: a void expression's value can't be used (step 34). It may be
     * either side of a comma, an arm of ?: (both arms, checked there),
     * the operand of a cast (to void only, checked there) */
    switch (node->op) {
        case COMMA: case COLON: case CAST: case CALL: case QUERY:
            break;
        default:
            novoid(lhs);
            novoid(rhs);
    }
    if (node->op == QUERY) novoid(lhs);

    switch (op = node->op) {
        case NAME:
            rp = SYMP(sptr = node->val.sp);
            if (rp->storage == ENUMC) {     /* an enum's name (step 34) */
                node->op = CONST;
                node->val.num = rp->offset;
                xtype = 0;
                break;
            }
            if (rp->storage == TYPEDEF) {
                terror(node,M_TYPEDEF_NOT_A_VARIABLE);
                makedummy(node);
                break;
            }
            t = rp->type;
            dptr = rp->dims;
            if (btype(t) == USTRUCT) {
                /* an incomplete struct's size field holds its tag; after
                 * an error with its size (reported) it may hold anything,
                 * and reading that crashed the Linux wcc68 (devsys,
                 * step 34) */
                register SYM p = SG_SIZE(sptr);
                if (bank_ok(p) && SG_STORAGE(p) == STRTAG) {
                    t = modtype(t,SG_TYPE(p));
                    SP_TYPE(sptr,t);
                    /* the struct's member list cell after the type's
                     * own cells (step 34): copied, the list is shared */
                    dptr = withcell(dptr,SG_DIMS(p));
                    sizeup(sptr,dptr,SG_SIZE(p));
                }
            }
            size = SG_SIZE(sptr);
            if (isary(t) || isftn(t)) {
                lhs = node;
                lhs->size = size;
                node = newnode(AMPER,lhs,0,0,node->lno,node->pnt);
                if (isary(t)) {
                    dptr = dimwalk(dptr);
                    t = incref(lhs->type = decref(t));
                } else t = incref(lhs->type = t);
                lhs->sux = 1;
            } else
                switch (tl = SG_STORAGE(sptr)) {
#ifdef USE_YREG
                    case YREG:
#endif
                    case UREG:
                        node->op = tl;
                        node->val.num = 0;
                }
            xtype = 1;
            break;
        case CONST:
            xtype = 0;
            break;
        case LCONST:
            t = LONG;
            xtype = 1;
            size = LONGSIZE;
            break;
#ifdef DOFLOATS
        case FCONST:
            t = DOUBLE;
            xtype = 1;
            size = DSIZE;
            break;
#endif
        case STRING:
            t = POINTER | CHAR;
            size = 1;
            break;
        case CAST:
            chkdecl(lhs);
            if (node->type != VOID) novoid(lhs);
            if (isftn(t = node->type) || isary(t)) {
                terror(node,M_CANNOT_CAST);
                t = incref(t);
            }
            if (isptr(t)) cvt(lhs,INT);
            else {
                tl = lhs->type;
                t = cvt(lhs,t);
                narrow(lhs,node->type,tl);
            }
            dptr = node->dimptr;
            size = node->size;
            release(node);
            node = lhs;
            break;

        case AMPER:
            needlval(lhs,1);
#ifdef USE_YREG
            if (lhs->op == YREG || lhs->op == UREG) {
#else
            if (lhs->op == UREG) {
#endif
                terror(node,M_CANT_TAKE_ADDRESS);
                makedummy(lhs);
            }
            xtype = lhs->sux;
            size = lhs->size;
            t = incref(lhs->type);
            dptr = lhs->dimptr;
            node->val.num = 0;
            break;
        case STAR:
            dptr = lhs->dimptr;
            if (isptr(t = lhs->type)) {
                t = decref(t);
                if (isary(t)) {
                    t = incref(decref(t));
                    release(node);
                    node = lhs;
                    dptr = dptr ? cdr(dptr) : 0;
                } else node->val.num = 0;
            } else {
                terror(lhs,M_POINTER_REQUIRED);
                makedummy(lhs);
                lhs->type = POINTER | INT;
                t = INT;
                dptr = 0;
            }
            xtype = lhs->sux;
            size = lhs->size;
            break;
        case DOT:
            size = needmos(rhs,&t,&mosar);
            dptr = rhs->dimptr;
            needlval(lhs,1);
            if (rhs->val.num == 0 && !mosar) {
                release(rhs);
                release(node);
                node = lhs;
                xtype = node->sux;
            } else {
                xtype = lhs->sux;
                if (lhs->op == STAR) {
                    eptr = lhs->left;
                    release(lhs);
                    node->left = lhs = eptr;
                } else {
                    tl = lhs->type;
                    lhs = node->left =
                            newnode(AMPER,lhs,0,0,lhs->lno,lhs->pnt);
                    lhs->type = incref(tl);
                }
                lhs->sux = xtype;
                goto strcommon;
            }
            break;
        case ARROW:
            size = needmos(rhs,&t,&mosar);
            dptr = rhs->dimptr;
            if ((tl = lhs->type) != INT && isptr(tl) == 0) {
                terror(lhs,M_POINTER_OR_INTEGER_REQUIRED);
                lhs->op = CONST;
                lhs->val.num = 0;
                lhs->sux = 0;
            }
            xtype = lhs->sux;
strcommon:
            node->op = PLUS;
            node = fold(node);
            if (!mosar) {
                node->type = incref(t);
                node->sux = xtype;
                node->size = size;
                node=newnode(STAR,node,0,0,node->lno,node->pnt);
            }
            break;
        case CALL:
            t = lhs->type;
            if (lhs->op == AMPER && isftn(decref(t))){
                eptr = node->left = lhs->left;
                release (lhs);
                t = decref(eptr->type);
            } else if (isftn(t)) t = decref(t);
            else if (isptr(t) && isftn(decref(t))) {
                /* fp(x) for (*fp)(x) (step 34, C89): the same tree */
                node->left = lhs = chtype(newnode(STAR,lhs,0,0,lhs->lno,lhs->pnt));
                t = decref(lhs->type);
            } else if (t == UNDECL) {
                rp = SYMP(sptr = lhs->val.sp);
                rp->type = INT | FUNCTION;
                rp->size = INTSIZE;
                rp->dims = 0;
                rp->storage = EXTERN;
                rp->blklev = 0;
                lhs->type = INT | FUNCTION;
                lhs->size = INTSIZE;
                lhs->dimptr = 0;
                t = INT;
            } else {
                terror(lhs,M_NOT_A_FUNCTION);
                t = btype(t);
            }
            if (lhs->dimptr && car(lhs->dimptr))
                protoargs(node,car(lhs->dimptr));
            dptr = dimwalk(lhs->dimptr);   /* the function level's cell */
            size = lhs->size;
        case ARG:
            chkdecl(lhs);
            if (op == ARG && !kflag
                    && (lhs->type == STRUCT || lhs->type == UNION)) {
                /* a struct argument (C89, step 34): its address, and
                 * its size in the ARG node, for docall (tranexp.c) to
                 * copy it onto the stack */
                node->val.num = lhs->size;
                node->left = lhs = optnode(newnode(AMPER,lhs,0,0,
                                                   lhs->lno,lhs->pnt));
                t = lhs->type;
                break;
            }
            chkstrct(lhs);
            switch (lhs->type) {
                case CHAR: cvt(lhs,INT); break;
                case UCHAR: cvt(lhs,kflag ? UNSIGN : INT); break;
#ifdef  DOFLOATS
                case FLOAT: cvt(lhs,DOUBLE); break;
#endif
            }
            break;
        case COMMA:
            size = rhs->size;
            t = rhs->type;
            dptr = rhs->dimptr;
            break;
        case NOT:
            if (!isptr(lhs->type)) usual(lhs);
            t = INT;
            break;
        case NEG:
            t = usual(lhs);
            break;
        case COMPL:
#ifdef  DOFLOATS
            if ((t = usual(lhs)) == DOUBLE) {
                integerr(lhs);
                makedummy(lhs);
            }
#else
            t = usual(lhs);
#endif
            break;
        case INCBEF:
        case INCAFT:
        case DECBEF:
        case DECAFT:
            needlval(lhs,0);
            size = lhs->size;
            if (isptr(lhs->type) && decref(lhs->type) == VOID)
                terror(node,M_VOID_ARITH);              /* C89 */
            node->val.num = (t = lhs->type) & XTYPE ?
                    getsize(decref(t),lhs->size,lhs->dimptr) : 1;
            xtype = lhs->sux;
            if (lhs->op == STAR) ++xtype;
            break;
        case DBLAND:
        case DBLOR:
            if (!isptr(lhs->type)) usual(lhs);
            if (!isptr(rhs->type)) usual(rhs);
            break;
        case DIV:
        case TIMES:
            t = tymatch(lhs,rhs);
            node->val.num = 0;
            break;
        case AND:
        case OR:
        case XOR:
        case MOD:
#ifdef  DOFLOATS
            if ((t = tymatch(lhs,rhs)) == DOUBLE) goto dblerr;
#else
            t = tymatch(lhs,rhs);
#endif
            node->val.num = 0;
            break;
        case SHL:
        case SHR:
#ifdef  DOFLOATS
            if ((t = usual(lhs)) == DOUBLE || usual(rhs) == DOUBLE) {
dblerr:         terror(node,M_BOTH_MUST_BE_INTEGRAL);
                makedummy(node);
                break;
            }
#else
            t = usual(lhs);
            usual(rhs);
#endif
            cvt(rhs,INT);
            break;
        case LT:
        case GT:
        case LEQ:
        case GEQ:
            if ((isptr(lhs->type) && isptr(rhs->type))
                || tymatch(lhs,rhs) == UNSIGN || tymatch(lhs,rhs) == ULONG)
                node->op = op + (ULEQ-LEQ);
            break;
        case EQ:
        case NEQ:
            if (isptr(lhs->type)) {
                if (isptr(rhs->type) == 0) {
                    usual(rhs);
                    cvt(rhs,INT);
                }
            } else tymatch(lhs,rhs);
            break;
        case PLUS:
            if (isptr(rhs->type)) {
                swap(expnode *,lhs,rhs);
                node->left = lhs;
            }
            size = lhs->size;
            if (isptr(t = lhs->type)) {
                dptr = lhs->dimptr;
                goto dofix;
            } else t = tymatch(lhs,rhs);
            xtype = lhs->sux + rhs->sux;
            node->val.num = 0;
            break;
        case MINUS:
            xtype = lhs->sux + rhs->sux;
            if (isptr(t = lhs->type)) {
                size = lhs->size;
                dptr = lhs->dimptr;
                if (isptr(rhs->type)) {
                    node->sux = xtype;
                    if (t != rhs->type || size != rhs->size)
                        ptrmis(node);
                    else {
                        if ((t = decref(t)) == VOID) terror(node,M_VOID_ARITH);
                        size = getsize(t,size,dptr);
                        if (size != 1) {
                            xtype = 2;
                            /* devsys (step 34): the byte difference is an
                             * int; its type and size were never set, so
                             * tranexp read a recycled node's, and a stale
                             * size 1 halved only B (asrb) */
                            node->type = INT;
                            node->size = INTSIZE;
                            eptr = newnode(CONST,0,0,size,0,0);
                            node = newnode(DIV,node,eptr,0,
                                                        node->lno,node->pnt);
                        }
                    }
                    size = POINTSIZE;
                    dptr = 0;
                    t = INT;
                } else {
dofix:
                    usual(rhs);
                    if (!isint(rhs->type)) {
                        integerr(rhs);
                        makedummy(rhs);
                    }
                    cvt(rhs,INT);
                    node->right = fixup(size,t,dptr,rhs);
                    xtype = lhs->sux + rhs->sux;
                }
            } else t = tymatch(lhs,rhs);
            break;
        case ASSIGN:
            if (lhs->type == STRUCT || lhs->type == UNION) {
                noconst(lhs);
                release(node);      /* a = b: _strass(&a, &b, size) */
                return strass(lhs,rhs);
            }
            needlval(lhs,0);
            chkdecl(rhs);
            tr = chkstrct(rhs);
            if ((isptr(t = lhs->type) && !isptr(tr) && !isint(tr))
                            || (isptr(tr) && !isptr(t) && !isint(t)))
                goto asserr;
            cvt(rhs,t);
            goto asscommon;
chass:
            needlval(lhs,0);
            usual(rhs);
            tr = chkstrct(rhs);
            if (isptr(t = lhs->type))
                switch(op) {
                    case ASSMIN:
                    case ASSPLUS:
                        cvt(rhs,INT);
                        goto do_cht;
                    default:
                        goto asserr;
                }
            else switch (op) {
                    default:
#ifdef  DOFLOATS
                        if (t == FLOAT) cvt(rhs,DOUBLE);
                        else
#endif
                            cvt(rhs, t);
                    case ASSSHL:
                    case ASSSHR:
do_cht:
                        node->op = op + (PLUS - ASSPLUS);
                        node = chtype(node);
                        if (t == CHAR || t == UCHAR) {
                            node->left = lhs->left;
                            release(lhs);
                            lhs = node->left;
                            if (t == UCHAR && kflag) t = UNSIGN;
                            else t = INT;   /* C89: as usual() */
                        }
                        if (node->op == op + (PLUS - ASSPLUS)) node->op = op;
                }
asscommon:
            size = lhs->size;
            xtype = lhs->sux + rhs->sux;
            dptr = lhs->dimptr;
            break;
asserr:
            terror(node,M_TYPE_MISMATCH);
            break;
        case COLON:
            if (lhs->type == VOID || rhs->type == VOID) {   /* C89 */
                if (lhs->type != rhs->type) {
                    terror(node,M_VOID_VALUE);
                    t = INT;            /* reported once */
                } else t = VOID;
                break;
            }
            if (isptr(t = lhs->type)) {
                size = lhs->size;
                xtype = lhs->sux;
                dptr = lhs->dimptr;
                if (isptr(rhs->type)) {
                    if (decref(t) == VOID || decref(rhs->type) == VOID) {
                        t = incref(VOID);   /* C89: void * with any pointer */
                        size = 0;
                        dptr = 0;
                    } else if (t != rhs->type || lhs->size != rhs->size)
                        ptrmis(node);
                    else dptr = 0;
                } else chknull(rhs);
            } else if (isptr(t = rhs->type)) {
                size = rhs->size;
                xtype = rhs->sux;
                dptr = rhs->dimptr;
                chknull(lhs);
            } else t = tymatch(lhs,rhs);
            break;
        case QUERY:
            t = rhs->type;
            size = rhs->size;
            dptr = rhs->dimptr;
            break;
        default:
            if (op >= ASSPLUS) goto chass;
            comperr(node,M_TYPE_CHECK);
    }
    node->type = t;
    node->size = size;
    node->sux = xtype;
    node->dimptr = dptr;

#ifdef PTREE
    if (dflag) pnode(node);
#endif

    return node;
}


chknull(node)
register expnode *node;
{
    if (node->op != CONST || node->val.num != 0) {
        terror(node,M_SHOULD_BE_NULL);
        node->op = CONST;
        node->val.num = 0;
    }
}


usual(node)
register expnode *node;
{
    register int t;

    chkdecl(node);
    switch (t = node->type) {
        case CHAR:  cvt(node,t = INT); break;
        /* C89 (step 34, stage 4): an unsigned char becomes an int, which
         * holds all its values ("value preserving"); K&R (-k) kept it
         * unsigned ("unsigned preserving"). The bits are the same, the
         * type decides signed or unsigned compares, divisions, shifts */
        case UCHAR: cvt(node,t = kflag ? UNSIGN : INT); break;
#ifdef  DOFLOATS
        case FLOAT: cvt(node,t = DOUBLE); break;
        case DOUBLE:
#endif
        case LONG:
        case ULONG:
        case INT:
        case UNSIGN: break;
        default: terror(node,M_TYPE_ERROR);
            t = INT;
   }
   return (node->type = t);
}


cvt(node,t)
register expnode *node;
{
    DBLETYPE *dblptr;
    int op;

    op=0;
#ifdef DEBUG
/*    fprintf(stderr,"**cvt: entry type=%d\n",node->type);*/
#endif
    switch (node->type) {
        case UCHAR:
        case CHAR:
            switch (t) {
                case INT:
                case UNSIGN:
                    if (node->type == CHAR) op=CTOI;
                    else if (node->type == UCHAR) op=UTOI;
                    break;
                case LONG:
                    cvt(node,INT);
                    op=ITOL;
                    break;
                case ULONG:
                    cvt(node,UNSIGN);
                    op=UTOL;
#ifdef  DOFLOATS
                    break;
                case DOUBLE:
                case FLOAT:
                    cvt(node,INT);
                    cvt(node,t);
#endif
            }
            break;
        default:
            if (!isptr(node->type)) break;
        case INT:
            switch(t) {
                case LONG:
                case ULONG:
                    if (node->op == CONST) {
                        register long *ptr = lgrab(); /* a host long, not LONGSIZE (step 33) */
                        *ptr = node->val.num;
                        node->val.lp = ptr;
fixl:
                        node->op = LCONST;
                        node->size = LONGSIZE;
                    } else op = ITOL;
                    break;
                case CHAR:
                    t=INT;
                    break;
                case UCHAR:
                    t=UNSIGN;
                    break;
#ifdef  DOFLOATS
                case FLOAT:
                    cvt(node,DOUBLE);
                    op = DTOF;
                    break;
                case DOUBLE:
                    if (node->op == CONST) {
                        dblptr = (DBLETYPE *) grab(DOUBLESIZE);
                        D_FROMI(dblptr, node->val.num);
fixf:
                        node->val.dp = dblptr;
                        node->op = FCONST;
                        node->size = DSIZE;
                        break;
                    }
                    op = ITOD;
                    break;
#endif
            }
            break;
        case UNSIGN:
            switch (t) {
                case LONG:
                case ULONG:
                    /* a constant too (step 34): "long a = 0xFFFF;" (an
                     * unsigned int in C89, D87) or "= 40000U" was not
                     * constant enough for a static initialiser */
                    if (node->op == CONST) {
                        register long *ptr = lgrab();
                        *ptr = (long) (unsigned short) node->val.num;
                        node->val.lp = ptr;
                        goto fixl;
                    }
                    op=UTOL;
                    break;
#ifdef  DOFLOATS
                case FLOAT:
                    cvt(node,DOUBLE);
                    op=DTOF;
                    break;
                case DOUBLE:
                    op=UTOD;
                    break;
#endif
                case CHAR:
                case UCHAR:
                    t = INT;
                    break;
            }
            break;
        case LONG:
        case ULONG:
            switch (t) {
                default:
                    if (!isptr(t)) break;
                case INT:
                case UNSIGN:
                case CHAR:
                case UCHAR:
                    if (node->op==LCONST) {
                        /* the 6809's 16 bits on Linux too (devsys,
                         * D125): (int) 65536L is 0 there, and Linux
                         * kept 65536, so it loaded "ldd #0" where the
                         * 6809 wrote "clra / clrb" */
#ifdef _OS9
                        node->val.num = *node->val.lp;
#else
                        node->val.num = (int) (short) *node->val.lp;
#endif
fixint:
                        node->op=CONST;
                        node->size = INTSIZE;
                    } else op=LTOI;
                    break;
#ifdef  DOFLOATS
                case FLOAT:
                    cvt(node,DOUBLE);
                    op=DTOF;
                    break;
                case DOUBLE:
                    if (node->op == LCONST) {
                        dblptr = (DBLETYPE *) grab(DOUBLESIZE);
                        D_FROML(dblptr, *node->val.lp);
                        goto fixf;
                    }
                    op=LTOD;
                    break;
#endif
            }
            break;
#ifdef  DOFLOATS
        case FLOAT:
            switch (t) {
                case LONG:
                case ULONG:
                case UNSIGN:
                case CHAR:
                case UCHAR:
                case INT:
                    cvt(node,DOUBLE);
                    cvt(node,t);
                    break;
                case DOUBLE:
                    op=FTOD;
                    break;
            }
            break;
        case DOUBLE:
            switch (t) {
                case CHAR:
                case UCHAR:
                case UNSIGN:
                case INT:
                    if (node->op==FCONST) {
                        node->val.num = D_TOI(node->val.dp);
                        goto fixint;
                    }
                    op=DTOI;
                    break;
                case LONG:
                case ULONG:
                    if (node->op == FCONST) {
#ifdef DEBUG
/*                        fprintf(stderr,"**cvt: dtol start\n");*/
#endif
                        *node->val.lp = D_TOL(node->val.dp);
#ifdef DEBUG
/*                        fprintf(stderr,"**cvt: dtol end\n");*/
#endif
                        goto fixl;
                    } else op=DTOL;
                    break;
                case FLOAT:
                    op=DTOF;
                    break;
            }
            break;
#endif
    }
    if (op) wrapop(node,op);
#ifdef DEBUG
/*    fprintf(stderr,"**cvt: exit type=%d\n",t);*/
#endif
    return node->type = t;
}


tymatch(lhs,rhs)
register expnode *lhs,*rhs;
{
    register int tl,tr;

    tl = usual(lhs);
    tr = usual(rhs);
#ifdef  DOFLOATS
    if(tl == DOUBLE) return cvt(rhs,DOUBLE);
    else if (tr == DOUBLE) return cvt(lhs,DOUBLE);
    else
#endif
        if (tl == LONG) return cvt(rhs,LONG);
    else if (tr == LONG) return cvt(lhs,LONG);
    else if (tl == ULONG) return cvt(rhs,ULONG);
    else if (tr == ULONG) return cvt(lhs,ULONG);
    else if (tl == UNSIGN || tr == UNSIGN)
        return (lhs->type = rhs->type = UNSIGN);
    else return INT;
}


expnode *
fixup(size,t,dptr,rhs)
CELL dptr;
register expnode *rhs;
{
    register expnode *ptr;

    if (decref(t) == VOID) terror(rhs,M_VOID_ARITH);    /* C89 */
    if ((size = getsize(decref(t),size,dptr)) == 1) return rhs;

    ptr = newnode(CONST,0,0,size,rhs->lno,rhs->pnt);
    ptr->type = INT;
    ptr = fold(newnode(TIMES,rhs,ptr,0,rhs->lno,rhs->pnt));
    ptr->sux = (ptr->op == CONST) ? 0 : 2;
    ptr->type = INT;
    ptr->size = INTSIZE;

    return ptr;
}


/* D134: a write (=, op=, ++, --) whose target is a const object, one of
 * its elements or members, is refused: the object is found down the
 * address side of the target (k; a[i] is *(a + i); s.m is *(&s + m) or
 * s with an offset). A pointer is never a const object (declare.c
 * conmark), so *p = 0 through "const char *p" is not checked */
noconst(node)
register expnode *node;
{
    if (ininit) return;
    for (;;) {
        switch (node->op) {
            case STAR:
            case AMPER:
                node = node->left;
                continue;
            case PLUS:
            case MINUS:
                if (!isptr(node->left->type) && !isary(node->left->type))
                    node = node->right;
                else node = node->left;
                continue;
            case NAME:
                if (node->val.sp && (qualget(node->val.sp) & QCONST))
                    terror(node,M_CONST_ASSIGN);
        }
        return;
    }
}


needlval(node,flag)
register expnode *node;
{
    int op;

    if (!flag) noconst(node);

    switch (op=node->op) {
#ifdef USE_YREG
        case YREG:
#endif
        case UREG:
        case STAR:
            return;
    }

    if (op == NAME) {
        chkdecl(node);
        if (flag || (isary(node->type)==0 && node->type!=STRUCT))
            return;
    }
    terror(node,M_LVALUE_REQUIRED);
    makedummy(node);
}


chkdecl(node)
register expnode *node;
{
    if (node->op == NAME && node->type == UNDECL) {
        terror(node,M_UNDECLARED_VARIABLE);
        makedummy(node);
    }
}


/* A call to a function with a prototype (step 34, C89): h is the header
 * cell (car the parameter types, cdr 1 for "..."). The arguments, on
 * node->right as ARG nodes in reverse order, are already typed and
 * promoted as in K&R; each one with a parameter is converted to the
 * parameter's type promoted the same way (a char is passed as an int, a
 * float as a double), so f(1) passes a long to a long parameter. */
protoargs(node,h)
expnode *node;
CELL h;
{
    register expnode *a, *e;
    register CELL pl;
    int nargs, nparms, i, k, pt;

    nargs = nparms = 0;
    for (a = node->right; a; a = a->right) ++nargs;
    for (pl = car(h); pl; pl = cdr(pl)) ++nparms;
    if (nargs < nparms || (nargs > nparms && !cdr(h))) {
        terror(node,M_ARGUMENT_COUNT);
        return;
    }
    for (a = node->right, k = nargs - 1; a; a = a->right, --k) {
        if (k >= nparms) continue;
        for (pl = car(h), i = 0; i < k; ++i) pl = cdr(pl);
        pl = car(pl);   /* not SG_TYPE(car(pl)): wcpp doesn't expand a
                         * macro in an argument of the same macro */
        switch (pt = SG_TYPE(pl)) {
            case CHAR:  pt = INT; break;
            case UCHAR: pt = UNSIGN; break;
#ifdef DOFLOATS
            case FLOAT: pt = DOUBLE; break;
#endif
        }
        /* as an assignment to the parameter: a pointer and a number
         * other than an integer don't mix; otherwise converted, a long
         * to a pointer by its low word, as "p = l" does. A struct
         * parameter takes a struct argument (its address, a->val.num
         * its size) of the same type */
        e = a->left;
        if (pt == STRUCT || pt == UNION || a->val.num) {
            if (decref(e->type) != pt || a->val.num != SG_SIZE(pl))
                terror(e,M_TYPE_MISMATCH);
            continue;
        }
        if ((isptr(pt) && !isptr(e->type) && !isint(e->type))
                || (isptr(e->type) && !isptr(pt) && !isint(pt)))
            terror(e,M_TYPE_MISMATCH);
        else if (pt != e->type) cvt(e,pt);
    }
}


/* C89 (step 34): an expression of type void has no value to use */
novoid(node)
register expnode *node;
{
    if (node && node->type == VOID) {
        terror(node,M_VOID_VALUE);
        node->type = INT;
    }
}


/* C89 (step 34): each struct has its own members. The left side of a
 * . or -> is typed; its dimension list ends in the struct's cell, whose
 * car is the struct's member list (settype). The member named on the
 * right is looked up there by name, and the NAME node made that record
 * (a member of this struct only, or the table's); not found, the
 * table's stays, as in K&R (any member name on any pointer). */
memberof(node)
expnode *node;
{
    register expnode *l, *r;
    register CELL c;
    SYM m;
    char name[NAMESIZE+1];
    int t;

    l = node->left;
    r = node->right;
    if (!l || !r || r->op != NAME) return;
    t = l->type;
    if (node->op == ARROW) {
        if (!isptr(t)) return;
        t = decref(t);
    }
    if (t != STRUCT && t != UNION) return;
    if ((c = l->dimptr) == 0) return;
    strncpy(name,symname(r->val.sp),NAMESIZE);
    name[NAMESIZE] = '\0';
    for (c = car(c); c; c = cdr(c)) {
        m = car(c);
        if (strcmp(symname(m),name) == 0) {
            r->val.sp = m;
            return;
        }
    }
}


/* a copy of the dimension list d with cell e after it (step 34) */
CELL
withcell(d,e)
CELL d, e;
{
    if (d == 0) return e;
    return cons(car(d),withcell(cdr(d),e));
}


/* C89 (step 34): struct assignment. "a = b" becomes the library's
 * _strass(&a, &b, size) (Microware's own helper, clib/klibc), its nodes
 * typed here, so pass 2 sees an ordinary call. Its value is void:
 * _strass doesn't return its destination (so "a = b = c" is an error,
 * not wrong code). */
expnode *
strass(lhs,rhs)
register expnode *lhs, *rhs;
{
    int lno, size;
    char *pnt;

    lno = lhs->lno;
    pnt = lhs->pnt;
    size = lhs->size;   /* now: &*p gives p, and the * node is released */
    if (rhs->type != lhs->type || rhs->size != lhs->size) {
        terror(rhs,M_TYPE_MISMATCH);
        reltree(rhs);
        reltree(lhs);
        return optnode(newnode(CONST,0,0,0,lno,pnt));
    }
    return strcopy(optnode(newnode(AMPER,lhs,0,0,lno,pnt)),rhs,size);
}


/* _strass(a, &rhs, size): a struct copied to address a (strass; and
 * under -m a struct result to the hidden pointer, structret) */
expnode *
strcopy(a,rhs,size)
register expnode *a, *rhs;
int size;
{
    register expnode *c;
    int lno, savmos;
    char *pnt;

    lno = a->lno;
    pnt = a->pnt;
    a = optnode(newnode(ARG,a,0,0,lno,pnt));
    c = optnode(newnode(AMPER,rhs,0,0,lno,pnt));
    a = optnode(newnode(ARG,c,a,0,lno,pnt));
    c = optnode(newnode(CONST,0,0,size,lno,pnt));
    a = optnode(newnode(ARG,c,a,0,lno,pnt));
    savmos = mosflg;
    mosflg = 0;
    c = newnode(NAME,0,0,lookup("_strass"),lno,pnt);
    mosflg = savmos;
    c = optnode(c);
    c = optnode(newnode(CALL,c,a,0,lno,pnt));
    c->type = VOID;
    return c;
}


needmos(node,t,mosar)
register expnode *node;
int *t,*mosar;
{
    register expnode *eptr;
    register SYM sptr;

    *t = node->type;
    if (node->op == AMPER) {
        *mosar = 1;
        eptr = node->left;
        eptr->dimptr = node->dimptr;
        nodecopy(eptr,node);
        release(eptr);
    } else *mosar = 0;
    chkdecl(node);
    if (node->op == NAME) {
        register symrec *rp = SYMP(node->val.sp);

        if (rp->storage != MOS) goto err;
        node->op = CONST;
        node->val.num = rp->offset;
        node->sux = 0;
        node->type = INT;
        return rp->size;
    }
err:
    terror(node,M_STRUCT_MEMBER_REQUIRED);
    makedummy(node);
    node->op = CONST;
    node->val.num = 0;
    node->sux = 0;
    *t = INT;
    return INTSIZE;
}


chkstrct(node)
register expnode *node;
{
    if ((node->type) == STRUCT || node->type == UNION) {
        terror(node,M_STRUCTURE_OR_UNION_INAPPROPRI);
        makedummy(node);
    }
    return node->type;
}


makedummy(node)
register expnode *node;
{
    register symrec *rp = SYMP(sdummy);

    node->type = rp->type;
    node->size = rp->size;
    node->dimptr = rp->dims;
    node->sux = 1;
    reltree(node->left);
    reltree(node->right);
    node->left = node->right = 0;
    node->op = NAME;
    node->val.sp = sdummy;
}


isint(t)
{
    switch(t){
        case INT:
        case CHAR:
        case UCHAR:
        case UNSIGN:
        case LONG:
        case ULONG:
            return 1;
    }
    return 0;
}


integerr(node)
expnode *node;
{
    terror(node,M_MUST_BE_INTEGRAL);
}
