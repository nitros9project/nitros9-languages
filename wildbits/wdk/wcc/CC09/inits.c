/*
    Modification history for inits.c:
        24-May-83       Added direct page initializers.
                        Make stringlen and datstring be DIRECT.
        14-Jun-83       Spelled initialise with a z.
        14-Apr-84 LAC   Conversion for UNIX.
*/

#include "cj.h"
#include "ir.h"
static ilist();
static defobject();
static datdef();
static iskip();
extern direct int stringlen;
direct int datstring;

/* C99 (D93): an automatic array or struct may be initialised with values
 * known only at run time (getopttest's char *argv[] = { arg0, ... }).
 * While blkdef reads its static copy (autoinit), an element that isn't a
 * constant puts zeros there and is kept, with its byte offset (ioff
 * counts every byte the copy gets), in autoelts: a node with the offset
 * in val, the element's type, the expression as read (left) and the next
 * (right); block() assigns them after copying the object in */
int autoinit;
expnode *autoelts;
static unsigned ioff;

/* the bytes of a scalar of type t */
tsize(t)
{
    switch (t) {
        case CHAR:
        case UCHAR:
            return 1;
        case LONG:
        case ULONG:
#ifdef  DOFLOATS
        case FLOAT:
#endif
            return 4;
#ifdef  DOFLOATS
        case DOUBLE:
            return 8;
#endif
    }
    return 2;
}

/* a parsed expression's copy, node for node */
static expnode *
tcopy(p)
register expnode *p;
{
    register expnode *q;

    if (!p) return NULL;
    q = newnode(0,0,0,0,0,0);
    *q = *p;
    /* a constant's own cell (D120): optim folds in place (-5L, -1.5,
     * and lfold's result in an operand's cell), and the copy is the
     * run-time tree of a C99 element, so sharing changed its value */
    if (p->op == LCONST && p->val.lp) {
        q->val.lp = lgrab();
        *q->val.lp = *p->val.lp;
    }
#ifdef  DOFLOATS
    else if (p->op == FCONST && p->val.dp) {
        q->val.dp = (DBLETYPE *) grab(sizeof(DBLETYPE));
        *q->val.dp = *p->val.dp;
    }
#endif
    q->left = tcopy(p->left);
    q->right = tcopy(p->right);
    return q;
}

/* the start of an automatic object's static copy (blkdef) */
autostart()
{
    autoinit = 1;
    autoelts = NULL;
    ioff = 0;
}


/* step 34: set when the caller has read the = already (blkdef, an
 * automatic array or struct initialised from a static copy) */
int initeq;

initialise(ptr,tsc,type)
register SYM ptr;
{
    register char *p;
    register CELL dimp;
    register int count;
    int incode = 0;     /* -m: in the code, no vsect (D90) */

    switch (tsc) {
        case TYPEDEF:
        case EXTERN:
        case EXTERND:
            return initerr();   /* can't initialize these dudes! */
        case DIRECT:
        case STATICD:
            vsect(DDP);     /* dp variable section */
            break;
        default:
            if (incode = (blklev == 0 && SG_OFFSET(ptr) == INCODE
                          && tsc == EXTDEF)) break;  /* -m: rodata (D90) */
            vsect(NDP);     /* non-dp variable section */
            break;
    }

    if (blklev == 0) {      /* outside a function */
        p = symname(ptr);
        if (tsc != STATIC && tsc != STATICD) nlabel(p,1);
        else {
            SP_STORAGE(ptr,EXTDEF);
            nlabel(p,0);        /* local to file */
        }
    } else {
        IR_DOLBL(SG_OFFSET(ptr));  /* function local */
        nl();
    }

    if (type == (CHAR | ARRAY) || type == (UCHAR | ARRAY)) {
        datstring = 1;
        if (initeq) initeq = 0;     /* the caller read the = (step 34) */
        else getsym();
        if (sym == STRING) {
            dimp = SG_DIMS(ptr);
            if ((count = car(dimp)) == 0) setcar(dimp,stringlen);
            else if ((count -= stringlen) >= 0) oz(count);
            else error(M_TOO_LONG);

            getsym();
            goto out;
        }
        datstring = POINTSIZE;
    } else {
        datstring = POINTSIZE;
        if (initeq) initeq = 0;
        else getsym();
    }

    if (type == STRUCT || isary(type))
        ilist(type,ptr,type == STRUCT ? SG_X(ptr) : SG_DIMS(ptr),0);
    else if (!ilist(type,ptr,SG_DIMS(ptr),1)) iskip();
out:
    if (!incode) endsect();
    datstring = 0;
}

#define INFINITY (-1)

static 
ilist(type,ptr,list,level)
register SYM ptr;
register CELL list;     /* dimensions, or for a struct its members */
{
    register CELL newlist;
    int flag,t,i;
    unsigned n;
    CELL e;

    if(level == 0) need(LBRACE);
    else if(sym == LBRACE) {
        flag = 1;
        getsym();
    } else flag = 0;

    if (isary(type)) {
        if ((n = car(list)) == 0) n = INFINITY;
        if ((t = decref(type)) == STRUCT)
            newlist = SG_X(ptr);
        else newlist = cdr(list);
        for (i = 0; sym != RBRACE; ) {
            if (ilist(t,ptr,newlist,level+1) == 0) return 0;
            if (++i < n && sym == COMMA) getsym();
            else break;
        }
        if (n == INFINITY) setcar(list,i);
        else if (i < n) zero(getsize(t,SG_SIZE(ptr),cdr(list))*(n-i));
out:
        if (level == 0 || flag) {
            if(sym == COMMA) getsym();
            if(sym == RBRACE) getsym();
            else {
                error(M_TOO_MANY_ELEMENTS);
                iskip();
            }
        }
        return 1;
    } else if (type == STRUCT) {
        if ((e = list) == 0) {
            error(M_UNIONS_NOT_ALLOWED);
            iskip();
            return 0;
        }
        while (sym != RBRACE) {
            register symrec *p = SYMP(ptr = car(e));

            list = (t = p->type) == STRUCT ? p->x : p->dims;
            if (ilist(t,ptr,list,level+1) == 0) return 0;
            if ((e = cdr(e)) && sym == COMMA) getsym();
            else break;
        }
        while (e) {
            register symrec *p = SYMP(car(e));

            zero(getsize(p->type,p->size,p->dims));
            e = cdr(e);
        }
        goto out;
    } else if (defobject(type)) {
        if (flag) need(RBRACE);
        return 1;
    }
    error(M_CONSTANT_EXPRESSION_REQUIRED);
    iskip();
    return 0;
}


zero(n)
{
    ioff += n;
    ot("rzb ");
    od(n);
    nl();
}

static defobject(type)
register int type;
{
    register expnode *p, *p2;
    int addon, done, t;
    expnode *raw = NULL;
    extern direct int datflag;

    if ((p = parsexp(LEV_2)) == NULL) return 0;
    if (autoinit) raw = tcopy(p);
    p = optim(p);

    addon = 0;
    done = 1;
    t = p->type;
    if (isptr(type))
        switch(t) {
            case LONG:
                cvt(p,INT);
                break;
            case ULONG:
                cvt(p,UNSIGN);
            case INT:
            case UNSIGN:
                break;
            default:
                if (!isptr(t)) goto err;
        }
    else if(isptr(t)) {
        if (!isint(type)) goto err;
    }
#ifdef  DOFLOATS
    else cvt(p,type == FLOAT ? DOUBLE : type);
#else
    else cvt(p,type);
#endif

    if (p->op == PLUS || p->op == MINUS) {
        if((p2 = p->right)->op != CONST) {
err:
            done = 0;
            goto finish;
        } else addon = (p->op == MINUS) ? -p2->val.num : p2->val.num;
        reltree(p2);
        p2 = p;
        p = p->left;
        release(p2);
    }

    if (p->op == AMPER)
        switch (SG_STORAGE((p2 = p->left)->val.sp)) {
            default:
                done = 0;
                break;
            case STATIC:
            case EXTERN:
            case EXTDEF:
            case DIRECT:
            case EXTERND:
                defword();
                IR_DATAREF(p2,addon);
                nl();
        }
    else switch (p->op) {
#ifdef  DOFLOATS
            case FCONST:
                if (type == FLOAT) D_TOF(p->val.fp, p->val.dp);
#ifndef _OS9
                datdef(p->val.dp,type); /* a pointer, not an int (step 33) */
                break;
#endif
#endif
            case CONST:
                datdef(p->val.num,type);
                break;
            case LCONST:
                datdef(p->val.lp,type);
                lfree(p->val.lp);   /* this node's alone (tcopy copies */
                p->val.lp = NULL;   /* cells): reused (D120) */
                break;
            case STRING:
                defword();
                IR_DLABEL(p->val.num);
                break;
            default:
                done = 0;
                break;
        }
finish:
    reltree(p);
    if (autoinit) {
        if (done) {
            ioff += tsize(type);
            reltree(raw);
        } else {            /* C99: zeros now, the value at run time */
            p = newnode(0,0,0,ioff,0,0);
            p->type = type;
            p->left = raw;
            p->right = autoelts;
            autoelts = p;
            zero(tsize(type));
            done = 1;
        }
    }
    return done;
}


static 
datdef(p,type)
register int *p;
{
    register int size;
	int flt = 0;

    switch (type) {
        case CHAR:
        case UCHAR:
            defbyte();
            od((int) (INTP) p & 0xff);
            nl();
            return;
        case INT:
        case UNSIGN:    size = (INTSIZE/2);     break;
        default:        size = (POINTSIZE/2);   break;
        case LONG:
        case ULONG:     size = (LONGSIZE/2);    break;
#ifdef DOFLOATS
        case FLOAT:     size = (FLOATSIZE/2);   flt = 1; break;
        case DOUBLE:    size = (DOUBLESIZE/2);  flt = 1; break;   /* -m: defcon
                                                 * writes 2 words (D94) */
#endif
    }
    defcon(p,size,flt);
}


initerr()
{
    error(M_CANNOT_INITIALIZE);
    iskip();
}


static
iskip()
{
    for (;;)
        switch (sym) {
            case COMMA :
            case SEMICOL:
            case EOF:
                return;
            default:
                getsym();
        }
}

