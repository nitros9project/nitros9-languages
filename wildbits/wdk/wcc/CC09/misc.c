/*
     Modification history for misc.c:
          25-May-83      Make better use of register variables.
          01-Sep-83      Write errors to stderr.
          17-Apr-84 LAC  Conversion for UNIX.
*/

/* miscellaneous routines for the c compiler */

#include "cj.h"
#include "ir.h"


/* byte move by count
 */
#ifndef _OS9
move(p1,p2,count)
register char *p1, *p2;
int count;
{
    while (count--) *p2++ = *p1++;
}
#else
/* devsys (step 28): on the 6809 two bytes a turn, about 3 instructions
 * a byte instead of 11 (nodecopy calls it for every tree node copied:
 * 1M instructions on te). An odd count's first byte goes alone; the
 * count of words is kept in count's own place on the stack (Y would
 * do, but dco68 -2 rewrites operands ending in ",y") */
#asm
_move: pshs u
 ldx 4,s p1
 ldu 6,s p2
 ldd 8,s count
 beq mv9
 lsra
 rorb
 bcc mv1
 pshs d
 lda ,x+
 sta ,u+
 puls d
mv1 std 8,s words
 beq mv9
mv2 ldd ,x++
 std ,u++
 ldd 8,s
 subd #1
 std 8,s
 bne mv2
mv9 puls u,pc
#endasm
#endif


fatal(errstr)
char *errstr;
{
    error(errstr);
    fflush(stderr); /* because 'tidy()' uses '_exit()' i.e. no flush */
    tidy();         /* get rid of temp files and exit */
}


multidef()
{
    error(M_MULTIPLE_DEFINITION);
}


/* devsys: one copy of the message for its three uses, as multidef():
 * room in dcc68 for xmodstk (codgen.c) */

storerr()
{
    error(M_STORAGE_ERROR);
}


ptrmis(node)
expnode *node;
{
    terror(node,M_POINTER_MISMATCH);
}


indir(node)
expnode *node;
{
    comperr(node,M_INDIRECTION);
}


error(s)
char s[];
{
    doerr(symptr-line,s,symline);
}


comperr(node,errstr)
register expnode *node;
char *errstr;
{
    char newstr[50];

    strcpy(newstr,msg(M_COMPILER_ERROR));
    strcat(newstr,msg(errstr));
    terror(node,newstr);
}


terror(node,errstr)
register expnode *node;
char *errstr;
{
    doerr(node->pnt - line,errstr,node->lno);
}


doerr(n,errstr,lno)
register int n;
char errstr[];
{
#ifdef WPASS1
    ir_error(n,errstr,lno);    /* pass 2 prints it, in order (ir1.c) */
#else
    eprintf("%s:%d: *** %s ***\n", filename, lno, msg(errstr));
    if (lno == lineno) {
        eputs(line);
        goto dopoint;
    } else if (lno == lineno - 1) {
        eputs(lastline);
dopoint:
        for ( ; n > 0; --n) eputchar(' ');
        eputs("^");
    }
    if(++errcount>30) {
        fflush(stderr);
        eputs("too many errors");
        tidy();
    }
#endif
}


#ifdef _OS9	/* Linux: a macro in cj.h (step 33) */
eprintf(fmt,s1,s2,s3,s4)
char *fmt;
{
    fprintf(stderr,fmt,s1,s2,s3,s4);
}
#endif


/* A message's text: s itself, or for a message from msgs.h ("\2NN") line
 * NN of MSGFILE. Read a byte at a time with no stdio buffer, so it works
 * when memory has run out; without the file, "message NN". */
char *
msg(s)
char *s;
{
    static char text[60];
    register char *p;
    register int n;
    int fd;
    char c;

    if (!(*s & 0x80)) return s;
    n = *s & 0x7f;
    p = text;
    if ((fd = open(MSGFILE,0)) != -1) {
        while (read(fd,&c,1) == 1) {
            if (c == '\n' || c == '\r') {
                if (--n == 0) break;
            } else if (n == 1 && p < text + sizeof text - 1) *p++ = c;
        }
        close(fd);
        if (n == 1 && p > text) n = 0;     /* the last line, unended */
    }
    if (n) {
        strcpy(text,"message ");
        p = text + 8;
        n = *s & 0x7f;
        if (n >= 100) *p++ = '0' + n / 100;
        if (n >= 10) *p++ = '0' + n / 10 % 10;
        *p++ = '0' + n % 10;
    }
    *p = '\0';
    return text;
}


eputs(s)
char *s;
{
    fputs(s,stderr);
    eputchar('\n');
}


eputchar(c)
char c;
{
    putc(c,stderr);
}


reltree(tree)
register expnode *tree;
{
    if (tree) {
#ifdef DEBUG
        if (dflag) {
            printf("reltree: releasing %x\n",&tree);
            pnode(tree);
            fflush(stdout);
        }
#endif
        reltree(tree->left);
        reltree(tree->right);
        release(tree);
    }
}


release(node)
register expnode *node;
{
    if(node) {
        node->left=freenode;
        freenode=node;
    }
}


nodecopy(n1,n2)
char *n1,*n2;
{
    move(n1,n2,NODESIZE);
}


istype()
{
    if (sym == KEYWORD)
        switch (symval) {
            case INT:
            case CHAR:
            case UNSIGN:
            case SIGN:
            case SHORT:
            case LONG:
            case STRUCT:
            case UNION:
            case VOIDK:
            case ENUMK:
#ifdef  DOFLOATS
            case DOUBLE:
            case FLOAT:
#endif
                return 1;
        }
    else if (sym == NAME) {
        if (SG_STORAGE(symval) == TYPEDEF) return 1;
    }
    return 0;
}


issclass()
{
    if(sym==KEYWORD) switch(symval) {
        case EXTERN:
        case AUTO:
        case TYPEDEF:
        case REG:
        case STATIC:
        case DIRECT:
            return 1;
    }
    return 0;
}


decref(t)
{
    return ((t >> 2) & (~BASICT)) + btype(t) ;
}


incref(t)
{
    return ((t & (~BASICT)) << 2 ) + POINTER + btype(t) ;
}


isbin(op)
register int op;
{
    return (op>=UMOD && op<=UGT);
}


CELL
dimwalk(dptr)
CELL dptr;
{
    return dptr ? cdr(dptr) : 0;
}


#ifndef WPASS2	/* the parser's: not in pass 2 of the split wcc68 */
need(key)
{
    static char ptr[] = "x expected";
    register int i;

    if(sym==key) {
        getsym();
        return 0;
    }
    for (i = 0; i < 128; ++i) if (chartab[i] == key) break;
    *ptr=i;
    error(ptr);
/*
    for ( ; ; ) {
        if(sym==key)
            getsym();
        else switch(sym) {
            case SEMICOL: case RBRACE: case EOF:
                break;
            default:
                getsym();
                continue;
        }
        break;
    }
*/
    return 1;
}


junk()
{
    while (sym != SEMICOL && sym != RBRACE && sym != EOF) getsym();
}
#endif


#if defined(PTREE) && !defined(WPASS2)
getkeys()
{
    char kname[20];
    register char *p;
    FILE *in1;
    int c;
    int i;

    for (i=0;i<200; kw[i++]="UNKN") ;

    if((in1=fopen(CKEYSFILE,"r")) == NULL) {
        fprintf(stderr,"keys file '%s' not found\n", CKEYSFILE);
        errexit();
    }
    for(i=c=0; ++i<200 && c!=EOF ;){
        for (p=kname; (c=getc(in1))!='\n' && c!=EOF ; *p++=c) ;
        *p='\0';
//      fprintf (stderr, "read string: %d[%s]\n", i, kname);
        if(*kname)
            kw[i] = strcpy(grab(strlen(kname)+1),kname);
    }
    fclose(in1);
}

prtree(node,title)
expnode *node;
char *title;
{
    if (dflag) {
        fflush(stdout);
        printf("%s\naddress  op        value           type     size sux left     right\n",title);
        ptree(node);
    }
}


ptree(node)
register expnode *node;
{
    if (node) {
        pnode(node);
        ptree(node->left);
        ptree(node->right);
    }
}


pnode(node)
register expnode *node;
{
    int op,val,i;

    op=node->op;
    printf("%08x ",node);
    if (op == NAME)
        printf("%-10.8s$%-8x",symname(node->val.sp),node->modifier);
    else printf("%-10s$%-8x",op>0?kw[op]:"EVIL",node->val.num);
    val=node->type;
    for (i=14; i>=4 ; i-=2) {
        switch ((val>>i)  & 3) {
            case 1: putchar('P');break;
            case 2: putchar('A'); break;
            case 3: putchar('F'); break;
            case 0: putchar(' ');
        }
    }
    printf(" %-8s %-4d %2d  %-8x %-8x\n",kw[val & BASICT],node->size,
                                      node->sux, node->left,node->right);
}
#endif


/* -m (D94): a double in the 6809's format (8 bytes: the sign and 55
 * mantissa bits, its leading 1 implied, then the exponent, bias 128: the
 * value is 0.1mmm... * 2^(e-128), e = 0 zero) as an IEEE single, CMOC's
 * float and double: 1.mmm * 2^(e-129), biased by 127, the 24 bits rounded
 * to nearest even. Bytes only, so the 6809 and Linux agree */
ieee32(d,f)
register unsigned char *d, *f;
{
    unsigned char m0, m1, m2;
    int e, sign, round, sticky;

    sign = d[0] & 0x80;
    if ((e = d[7]) == 0) {
        f[0] = f[1] = f[2] = f[3] = 0;
        return;
    }
    m0 = d[0] | 0x80;           /* 1 and the first 23 bits */
    m1 = d[1];
    m2 = d[2];
    round = d[3] & 0x80;
    sticky = (d[3] & 0x7f) | d[4] | d[5] | d[6];
    if (round && (sticky || (m2 & 1))) {
        if (++m2 == 0 && ++m1 == 0 && ++m0 == 0) {
            m0 = 0x80;          /* 1.111... rounded up to 10.000... */
            ++e;
        }
    }
    e -= 2;
    if (e >= 255) {             /* too big: infinity */
        f[0] = sign | 0x7f;
        f[1] = 0x80;
        f[2] = f[3] = 0;
        return;
    }
    while (e <= 0) {            /* too small for a normal single:
                                 * denormal, truncated */
        m2 = (m2 >> 1) | (m1 << 7);
        m1 = (m1 >> 1) | (m0 << 7);
        m0 >>= 1;
        if (++e == 1) {
            e = 0;
            break;
        }
    }
    f[0] = sign | (e >> 1);
    f[1] = ((e & 1) << 7) | (m0 & 0x7f);
    f[2] = m1;
    f[3] = m2;
}
