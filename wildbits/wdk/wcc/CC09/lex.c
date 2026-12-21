/*
     Modification history for lex.c:
        24-May-83       Changed string file to use fopen() update mode.
                        Made stringlen, sfile and datstring be DIRECT.
        25-May-83       Better register variable usage.
        09-Jun-83       Changed "out of space" to "out of memory".
        29-Aug-83       Float constants in the form 1e7 were not recognized.
        24-Apr-84 LAC   Conversion for UNIX.
*/

/*************************************************
 *                                               *
 *      SCANNER OR LEXICAL ANALYZER              *
 *                                               *
 *************************************************/

#include "cj.h"
#include "ir.h"

static normaliz();
static funcname();

#define     isdigit(c)  (chartab[c]==DIGIT)

typedef union {
    INTTYPE *ip;
    LONGTYPE *lp;
#ifdef DOFLOATS
    FLOATYPE *fp;
    DBLETYPE *dp;
#endif
} numptrs;

#ifdef  DOFLOATS
extern DBLETYPE atoftbl[];
#endif
direct int stringlen;

extern char *grab();


int numuns;     /* the number just read had a u suffix (step 34) */

getsym()
{
    register SYM ptr;
    register int numtype;
    register numptrs np;
    register LONGTYPE *longp;
#ifdef  DOFLOATS
    register DBLETYPE *dblp;
    DBLETYPE n;
#else
    LONGTYPE n;
#endif
    char name[NAMESIZE+1];

    /* a declaration's "const" counts from its first token (D90) */
    if (sym == SEMICOL || sym == LBRACE || sym == RBRACE) qconst = qvol = 0;

    blanks();
    if (cc==EOF) {sym=EOF; return; }

    symptr=lptr-1;
    symline=lineno;
    while(!(sym=chartab[cc])) {
        error(M_BAD_CHARACTER);
        getch();
        symptr=lptr;
    }
    symval=valtab[cc];

    switch(sym) {
        case LETTER:
            getword(name);
            if (blklev && name[0] == '_' && strcmp(name,"__func__") == 0) {
                funcname();     /* C99 (step 34) */
                sym = STRING;
                break;
            }
            ptr=lookup(name);
            if((sym=SG_TYPE(ptr))==KEYWORD){
                if((symval=SG_STORAGE(ptr))==QUALK){
                    if (name[0] == 'c') qconst = 1;  /* -m (D90) */
                    else qvol = 1;      /* never kept in a register */
                    getsym();
                    return;
                }
                if(symval==SIZEOF){
                    sym=SIZEOF;
                    symval = LEV_14;    /* high level unary operator */
                }
            } else {
                sym = NAME;
                symval = ptr;
            }
            break;
        case DIGIT:
#ifdef  DOFLOATS
            numtype = number(INT,&n);
#else
            numtype = number(&n);
#endif
donum:
#ifdef DOFLOATS
            np.dp = &n;
#else
            np.lp = &n;
#endif
            switch(numtype) {
                case INT:
                    symval = *np.ip;
                    sym = CONST;
                    break;
                case LONG:
                    longp = lgrab();
                    *longp = *np.lp;
                    symval = (INTP) longp;
#ifdef DEBUG
                    fprintf(stderr,"getsym: symval=%04X, *longp=%08lX\n",
                            symval,*longp);
#endif
                    sym = LCONST;
                    break;
#ifdef  DOFLOATS
                case DOUBLE:
                    dblp = (DBLETYPE *) grab(sizeof(DBLETYPE));
                    *dblp = *np.dp;
                    symval = (INTP) dblp;
                    sym = FCONST;
                    break;
#endif
                default:
                    error(M_CONSTANT_OVERFLOW);
                    symval = 1;
                    sym = CONST;
                    break;
            }
            break;

        case PRIME: pstr(); sym=CONST; numuns=0; break;
        case QUOTE: qstr(); sym=STRING; break;
        default:
            getch();
            switch(sym) {
                case DOT:
#ifdef  DOFLOATS
                    if(isdigit(cc)) {
                        numtype=number(DOUBLE,&n);
                        goto donum;
                    }
#endif
                    if (cc == '.') {    /* ... (step 34, C89) */
                        getch();
                        if (cc == '.') getch();
                        else error(M_ELLIPSIS);
                        sym = ELLIPSIS;
                    }
                    break;
                case AMPER :
                    switch(cc) {
                        case '&':
                            sym=DBLAND;
                            getch();
                            symval = LEV_5; /* boolean "and" level */
                            break;
                        case '=':
                            sym=ASSAND;
                            symval = LEV_2; /* assignment operator level */
                            getch();
                            break;
                    }
                    break;
                case ASSIGN:
                    if (cc=='=') {
                        sym=EQ;
                        symval = LEV_9; /* boolean "equality" level */
                        getch();
                    }
                    break;
                case OR :
                    switch (cc) {
                        case '|':
                            sym=DBLOR;
                            getch();
                            symval = LEV_4; /* boolean "or" level */
                            break;
                        case '=':
                            sym=ASSOR;
                            getch();
                            symval = LEV_2; /* assignment operator level */
                            break;
                    }
                    break;
                case NOT:
                    if(cc=='=') {
                        sym=NEQ;
                        getch();
                        symval = LEV_9; /* boolean "equality" level */
                    }
                    break;
                case STAR:
                    if (cc=='=') {
                        sym=ASSMUL;
                        getch();
                        symval = LEV_2; /* assignment operator level */
                    }
                    break;
                case DIV:
                case MOD:
                case XOR:
                    if(cc=='=') {
                        sym=sym+(ASSPLUS-PLUS);
                        getch();
                        symval = LEV_2; /* assignment operator level */
                    }
                    break;
                case LT:
                    switch (cc) {
                        case '<':
                            sym=SHL;
                            symval = LEV_11;    /* shift operator level */
                            getch();
                            if (cc=='='){
                                sym=ASSSHL;
                                symval = LEV_2; /* assignment operator level */
                                getch();
                            }
                            break;
                        case '=':
                            sym=LEQ;
                            symval = LEV_10;    /* boolean "relational" level */
                            getch();
                            break;
                    }
                    break;
                case GT:
                    switch (cc) {
                        case '>':
                            sym=SHR;
                            symval = LEV_11;    /* shift operator level */
                            getch();
                            if (cc=='=') {
                                sym=ASSSHR;
                                symval = LEV_2; /* assignment operator level */
                                getch();
                            }
                            break;
                        case '=':
                            sym=GEQ;
                            symval = LEV_10;    /* boolean "relational" level */
                            getch();
                            break;
                    }
                    break;
                case PLUS :
                    switch(cc){
                        case '+':
                            sym=INCBEF;
                            symval = LEV_14;    /* high level unary operator */
                            getch();
                            break;
                        case '=':
                            sym=ASSPLUS;
                            symval = LEV_2;     /* assignment operator level */
                            getch();
                            break;
                    }
                    break;
                case NEG:
                    switch(cc){
                        case '-':
                            sym=DECBEF;
                            symval = LEV_14;    /* high level unary operator */
                            getch();
                            break;
                        case '=':
                            sym=ASSMIN;
                            symval = LEV_2;     /* assignment operator level */
                            getch();
                            break;
                        case '>':
                            sym=ARROW;
                            symval = LEV_15;    /* top level binding */
                            getch();
                            break;
                    }
                    break;
            }
    }
    return;
}

char chartab[] = {
    0,      0,      0,      0,      0,      0,      0,      0,      /* 00-07 */
    0,      0,      0,      0,      0,      0,      0,      0,      /* 08-0f */
    0,      0,      0,      0,      0,      0,      0,      0,      /* 10-17 */
    0,      0,      0,      0,      0,      0,      0,      0,      /* 18-1f */
    SPACE,  NOT,    QUOTE,  0,      0,      MOD,    AMPER,  PRIME,  /* 20-27 */
    LPAREN, RPAREN, STAR,   PLUS,   COMMA,  NEG,    DOT,    DIV,    /* 28-2f */
    DIGIT,  DIGIT,  DIGIT,  DIGIT,  DIGIT,  DIGIT,  DIGIT,  DIGIT,  /* 30-37 */
    DIGIT,  DIGIT,  COLON,  SEMICOL,LT,     ASSIGN, GT,     QUERY,  /* 38-3f */
    0,      LETTER, LETTER, LETTER, LETTER, LETTER, LETTER, LETTER, /* 40-47 */
    LETTER, LETTER, LETTER, LETTER, LETTER, LETTER, LETTER, LETTER, /* 48-4f */
    LETTER, LETTER, LETTER, LETTER, LETTER, LETTER, LETTER, LETTER, /* 50-57 */
    LETTER, LETTER, LETTER, LBRACK, BSLASH, RBRACK, XOR,    LETTER, /* 58-5f */
    0,      LETTER, LETTER, LETTER, LETTER, LETTER, LETTER, LETTER, /* 60-67 */
    LETTER, LETTER, LETTER, LETTER, LETTER, LETTER, LETTER, LETTER, /* 68-6f */
    LETTER, LETTER, LETTER, LETTER, LETTER, LETTER, LETTER, LETTER, /* 70-77 */
    LETTER, LETTER, LETTER, LBRACE, OR,     RBRACE, COMPL,  0,      /* 78-7f */
};

char valtab[] = {
    0,      0,      0,      0,      0,      0,      0,      0,
    0,      0,      0,      0,      0,      0,      0,      0,
    0,      0,      0,      0,      0,      0,      0,      0,
    0,      0,      0,      0,      0,      0,      0,      0,
    0,      LEV_9,  0,      0,      0,      LEV_13, LEV_14, 0,
/*          NOT                             MOD     AMPER */
    0,      0,      LEV_14, LEV_12, LEV_1,  LEV_14, LEV_15, LEV_13,
    /*              STAR    PLUS    COMMA   NEG     DOT     DIV */
    0,      0,      0,      0,      0,      0,      0,      0,
    0,      0,      LEV_3,  0,      LEV_10, LEV_2,  LEV_10, LEV_3,
/*                  COLON           LT      ASSIGN  GT      QUERY */
    0,      0,      0,      0,      0,      0,      0,      0,
    0,      0,      0,      0,      0,      0,      0,      0,
    0,      0,      0,      0,      0,      0,      0,      0,
    0,      0,      0,      0,      0,      0,      LEV_7,  0,
/*                                                  XOR */
    0,      0,      0,      0,      0,      0,      0,      0,
    0,      0,      0,      0,      0,      0,      0,      0,
    0,      0,      0,      0,      0,      0,      0,      0,
    0,      0,      0,      0,      LEV_6,  0,      LEV_14, 0
/*                                  OR              COMPL */
};

/* the keywords' types, in the order they were once installed one call
 * each, so the symbol table is unchanged; lexinit() has their names.
 * Entries KWMOS to KWMOS+6 also go where struct members are looked up
 * (mosflg). The names are a literal, so they stay in the code: only the
 * types take data room */
static char kwtypes[] = {
    DOUBLE, FLOAT, TYPEDEF, STATIC, SIZEOF, INT, CHAR, SHORT, LONG, INT,
    CHAR, SHORT, LONG, SIGN, UNSIGN, FLOAT, AUTO, EXTERN, DIRECT, REG,
    GOTO, RETURN, IF, WHILE, ELSE, SWITCH, CASE, BREAK, CONTIN, DO,
    DEFAULT, FOR, STRUCT, UNION, SIGN, UNSIGN, VOIDK, QUALK, QUALK, ENUMK,
    ASMK, NORTSK
};
#define KWMOS   9

lexinit()
{
    register char *p;
    register int i;

    p = "double\0float\0typedef\0static\0sizeof\0int\0char\0short\0long\0int\0"
        "char\0short\0long\0signed\0unsigned\0float\0auto\0extern\0direct\0"
        "register\0goto\0return\0if\0while\0else\0switch\0case\0break\0"
        "continue\0do\0default\0for\0struct\0union\0signed\0unsigned\0"
        "void\0const\0volatile\0enum\0asm\0__norts__";
    for (i = 0; i < sizeof kwtypes; ++i) {
        mosflg = (i >= KWMOS && i < KWMOS + 7);
        install(p,kwtypes[i]);
        while (*p++) ;
    }
}


getword (name)
char *name;
{
    char            str[NAMESIZE+1];  /* was NAMESIZE: the '\0' overflowed */
    int             count;
    register char   *p = str;

    for (count = 1; an (cc) && count <= NAMESIZE; ++count) {
        *p++ = cc;
        getch ();
    }
    *p = '\0';

    if (!str[1] && !mflag) {    /* name is 1 char (-m: '_' added anyway) */
        *name++ = UNIQUE;   /* prepend __ if it could be a register name */
        *name++ = UNIQUE;
    }
    strcpy (name, str);

    while (an (cc)) getch ();
}


an(c)
int c;
{
    /* '$' inside a name (F$Link: OS-9's headers, gcc); a name still
     * starts with a letter or '_' (chartab), so $ alone is no name */
    return (chartab[c]==LETTER || chartab[c]==DIGIT || c=='$');
}

install(word,typ)
char *word;
int typ;
{
        /* put a keyword in the symbol table */
        register SYM cptr;
        char neword[NAMESIZE+1];

        /* cut the word down to size */
        strncpy(neword,word,NAMESIZE);

        neword[NAMESIZE] = '\0';
        cptr=lookup(neword);

        SP_TYPE(cptr,KEYWORD);
        SP_STORAGE(cptr,typ);
}


hash(word)
register char *word;
{
    register int n = 0, c;

    while (c = *word++) n += c;

    return (n & 127);
}


/* A long constant's 4-byte cell (an expnode's val holds only a pointer
 * on the 6809). grab's memory is never given back, so a cell whose
 * owner is done goes on a free list (lfree) for the next one: without
 * it native wcc68p1 ran out of memory at about 500 long constants in a
 * file, a table's included (D120). Only a cell nothing else points to
 * may be freed: copied trees (tcopy, register tracking) share cells. */
static long *lcells;

long *
lgrab()
{
    register long *p;

    if ((p = lcells) != NULL) {
        lcells = *(long **) p;
        return p;
    }
    return (long *) grab(sizeof(long));
}

lfree(p)
long *p;
{
    if (p) {
        *(long **) p = lcells;
        lcells = p;
    }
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


/* step 34, C89: a number's suffix, u or U and l or L in either order
 * (once each). Returns 1 for l; numuns is 1 for u, and primary() makes
 * the constant unsigned. An unsigned decimal up to 65535 is an int. */

static
suffix()
{
    int l = 0;

    for (;;) {
        if ((cc == 'u' || cc == 'U') && !numuns) numuns = 1;
        else if ((cc == 'l' || cc == 'L') && !l) l = 1;
        else return l;
        getch();
    }
}

#ifdef  DOFLOATS
number(type,np)
register numptrs np;
{
    long i;
    DBLETYPE n;
    int exp, esign, digcount = 0, big;
    register char *cp;

    i = 0;
    numuns = 0;
    cp = (char *) &n;
    for (exp = 0; exp < 8; ++exp)  /* n = 0 (a struct, fp6809.c) */
        cp[exp] = 0;

    if (type == DOUBLE) goto fraction;

    if (cc == '0') {
        getch();
        if (cc == '.') {
            getch();
            goto fraction;
        }
        if (cc == 'x' || cc == 'X') {
            int c;
            getch();
            while (c = ishex(cc)) {
                i = (i << 4) + (c - (c >= 'A' ? 'A' - 10 : '0'));
                getch();
            }
        } else
            while (isoct(cc)) {
                i = (i << 3) + (cc - '0');
                getch();
            }

        /* C89 (step 34): a hex or octal constant is the first of int,
         * unsigned int, long, unsigned long that holds it, so 0xFFFF is
         * 65535 and 0x80000000 positive; K&R (-k): 0xFFFF is the int -1 */
        if (suffix()) goto retlong;     /* explicit long */

        if ((i & 0xFFFF0000) == 0) {    /* number is <= 16 bits */
            if (!kflag && (i & 0x8000L)) numuns = 1;
            *np.ip = i;
            return INT;
        }

retlong:
        if (!kflag && (i & 0x80000000L)) numuns = 1;
        *np.lp = i;
        return LONG;
    }

    /* here all types still possible; collect in 8 byte integer */
    while (isdigit(cc)) {
        if (addin(&n,cc)) { /* overflow */
            getch();
            return 0;
        }
        getch();
    }

    /* if no previous dp,
     * there must be either a '.' or 'e'
     * here if it is to be double
     */
    if (cc=='.' || cc=='e' || cc=='E') { /* double */
        if (cc == '.') {
            getch();
fraction:
            while (isdigit(cc)) {
                if (addin(&n,cc)) { /* overflow */
                    getch();
                    return 0;
                }
                getch();
                ++digcount;
            }
        }

        normaliz(&n);

        if (cc=='E' || cc=='e') {
            esign=1;
            getch();
            if (cc=='+') getch();
            else if(cc=='-') {
                getch();
                esign=0;
            }
            exp=0;
            while(isdigit(cc)) {
                if (exp < 1000) exp=exp*10 + (cc - '0');  /* no int wrap */
                getch();
            }

            /* e40 and up overflow; e-40 and below underflow to 0, which
             * scale() gives for any count past its table (D121; until
             * then e-40 was "constant overflow" too) */
            if (exp>=40) {
                if (esign) return 0;
                exp = 99;
            }

            digcount += esign ? -exp : exp;
        }
        if (digcount<0) {
            digcount= -digcount;
            esign=1;
        } else esign=0;
        if (scale(&n, digcount, esign)) return 0;  /* fp6809.c: overflow */
        *np.dp = n;
        if (cc=='f' || cc=='F' || cc=='l' || cc=='L') getch();  /* C89: a
                                         * float or long double: a double */
        return DOUBLE;
    }

    /* C89 (step 34): a decimal constant is the first of int, long,
     * unsigned long that holds it: 2147483648 to 4294967295 are unsigned
     * longs, bigger ones an overflow. K&R (-k): a long with those bits,
     * as the 6809's wcc68 always took them (Linux's said overflow) */
#ifdef _LIL_END
    if (*(int64_t *)&n > 0xFFFFFFFFLL) return 0;
    big = (*(int64_t *)&n > __INT32_MAX__) && !kflag;
    *np.lp = *((long*)&n);
    if (suffix() | big) {           /* explicitly long, or too big */
        numuns |= big;
longint:
# ifdef DEBUG
        fprintf(stderr,"number: n=%08lX\n",*((long*)&n));
# endif
        return LONG;
    } else if (*np.lp > (numuns ? 0xFFFF : __INT16_MAX__)) {   /* implicitly long */
        goto longint;
    } else {    /*  int  */
        return INT;
    }
#else /* big endian */
    if (*((long*)&n)) return 0;     /*  overflow  */
    big = *((long*)&n+1) < 0 && !kflag;     /* 2^31 and up */
    if (suffix() | big) {       /* explicitly long, or too big */
        numuns |= big;
longint:
# ifdef DEBUG
#  ifdef MWOS
        pflinit();
#  endif
        fprintf(stderr,"number: n=%08lX%08lX\n",*((long*)&n),*((long*)&n+1));
# endif	/* DEBUG */
        *np.lp = *((long*)&n+1);
        return LONG;
    } else if (*((short*)&n+2) || (!numuns && *((short*)&n+3) < 0)) {
        /* devsys: and 32768..65535, as on Linux (K&R: a decimal constant
         * too big for an int is long; 65535 was the int -1) */
        goto longint;   /* too big for int */
    } else {
        *np.ip = *((short*)&n+3);
        return INT;
    }
#endif	/* ! _LIL_END */
}

#else   /* !DOFLOATS */
number(np)
register long *np;
{
       long n;
       register char *cp;

       n=0;
       cp= &n;

       if (cc=='0') {
               long n1;
               int *ip;

               getch();

               n1=0;
               if (cc=='x' || cc=='X'){
                       int c;
                       getch();
                       while(c=ishex(cc)) {
                               n1=(n1<<4)+ (c- (c>='A' ? 'A'-10 : '0'));
                               getch();
                       }
               }
               else while(isoct(cc)) {
                       n1=(n1<<3)+(cc-'0');
                       getch();
               }

               ip= &n1;
               if(cc=='L' || cc=='l') {
                       getch();
                       goto retlong;
               }

               if(*ip==0) {
                       *(int *)np=n1;
                       return INT;
               }

       retlong:
               *np = n1;
               return LONG;
       }

       /* here all types still possible; collect in 4 byte integer */
       while(isdigit(cc)) {
                n = (n * 10) + (cc - '0');
                getch();
       }

       if(cc=='l' || cc=='L') { /* explicitly long */
               getch();
       longint:
               *np = n;
               return LONG;
       }
       else if(cp[0] || cp[1]) goto longint; /* implicitly long */

       else { /* int */
               *(int *)np = (int)n;
               return INT;
       }
}
#endif  /* !DOFLOATS */


pstr()
{
        getch();

        if (cc=='\\')
                symval=dobslash();

        else {
                symval=cc;
                getch();
        }

        /* D144: a character constant is its char's value as an int,
         * and char is signed: '\x82' is -126, as gcc (and Linux was)
         * read it; DCC made it 130, so "c == '\x82'" was never true
         * (wco68's cmpb rule hid it until D142) */
        symval = ((symval & 255) ^ 128) - 128;

        if (cc!='\'')
                error(M_UNTERMINATED_CHARACTER_CONSTA);
        else
                getch();
}

static direct FILE *sfile;
extern direct int datstring;

/* a string constant's start: its file and label (qstr, funcname) */
static
qbegin()
{
        switch(datstring) {
                case 0:
                case 2:
                        if(strfile == NULL) {
#if defined(OS9) || defined(_OSK)
                                if(!(strfile = fopen(mktemp(strname),"w+")))
#else
                                if(!(strfile = fdopen(mkstemp(strname),"w+")))
#endif
                                        fatal(M_CANT_OPEN_STRINGS_FILE);
                        }
                        sfile = strfile;
                        break;
                case 1:
                        sfile = code;
        }

        stringlen = 0;
        if(datstring != 1) {
#ifdef  SPLIT
                putc('l',sfile);
                putw(symval = getlabel(),sfile);
#else
                IR_STRLAB(sfile);
#endif
        }
#ifdef  SPLIT
        putc('s',sfile);
#endif
}

/* its end */
static
qend()
{
#ifdef  SPLIT
        putc('\0',sfile);
        ++stringlen;
#else
        oc('\0');
        putc('\n',sfile);
        scount = 0;
#endif
}

/* C99's __func__ (step 34, nitros9-c-libs' tests): in a function, a
 * string constant holding its name */
static
funcname()
{
        extern SYM curfunc;
        register char *p = symname(curfunc);

        if (p[0] == UNIQUE && p[1] == UNIQUE && p[2] && !p[3])
                p += 2;         /* a 1-character name (getword) */
        qbegin();
        while (*p) oc(*p++);
        qend();
}

qstr()
{
        qbegin();
        getch();

fillstr:
        while(cc!='"') {
                if ((lptr-line)==0) {
                        error(M_UNTERMINATED_STRING);
                        break;
                }

                if (cc=='\\')
                        oc(dobslash());
                else {
                        oc(cc);
                        getch();
                }
        }

        getch();

        /* catch strings bumping against each other by concatenating */
        blanks();
        if (cc == '"') { /* got another string, keep grabbing */
                getch();
                goto fillstr;
        }

        qend();
}


oc(c)
int c;
{
#ifdef  SPLIT
        if(c == '\0' || c == '\\')
                putc('\\',sfile);
        putc(c,sfile);
#else
/*
        fprintf(sfile,"%s%d",scount ? "," : " fcb ",c);
        if(scount++ == 16) {
                putc('\n',sfile);
                scount = 0;
        }
*/
     if(!scount)
          fprintf(sfile," fcc \"");
     if(c < 0x20 || c == '"') {    /* speedy (c is not printable || c is " */
          fprintf(sfile,"\"\n fcb $%x\n",c);
          scount=0;
     }
     else {
          putc(c,sfile);
          if(scount++ >= 75) {
               fprintf(sfile,"\"\n");
               scount=0;
          }
     }
#endif
        ++stringlen;
}


oz(n)
{
#ifdef SPLIT
     passthru();
#endif
     fprintf(sfile," rzb %d\n",n);
}


dobslash()
{
        register int c,n;

        getch();
        c=cc;
        getch();

        switch(c) {
                case 'a': return 7;     /* BEL (C89) */
                case 'n': return NEWLINE;
                case 'l': return LINEFEED;
                case 't': return TAB_CHAR;
                case 'b': return BACKSPACE;
                case 'v': return VTAB_CHAR;
                case 'r': return RET_CHAR;
                case 'f': return FORMFEED;
                case '\n':return ' ';
        }

        if (c=='x') {
                int c1;

                c = n = 0;
                while((c1 = ishex(cc)) && n++ < 2) {
                        c =(c<<4)+ (c1 < 'A' ? c1-'0' : c1-'A'+10);
                        getch();
                }
        }
        else if (c=='d') {
                c=n=0;
                while(isdigit(cc) && n++<3) {
                        c= c*10 + cc - '0';
                        getch();
                }
        }

        else if (isoct(c)) {
                /* D136: C's octal escape is at most three digits, c the
                 * first ("\0110" is a tab and '0', not 'H') */
                c -= '0';
                n=0;
                while(isoct(cc) && n++<2) {
                        c = (c << 3) + (cc - '0');
                        getch();
                }
        }

        return c;
}


isoct(c)
char c;
{
        return (c<='7' && c>='0');
}


ishex(c)
char c;
{
        return ( isdigit(c) ||  ((c &=0x5f) >='A' && c<='F')) ? c : 0;
}


/* the digit sum in n (an integer, 56 bits) becomes the double it is, in
 * n itself, as the 6809's own arithmetic made it (fp6809.c; on the 6809
 * too since D110: wcc68 built in CMOC's convention has 4-byte doubles) */
static
normaliz(n)
DBLETYPE *n;
{
#ifdef _LIL_END
    /* Linux: addin keeps n as a host int64_t; fp_normaliz wants the
     * 6809's byte order */
    uint64_t v = *(uint64_t *) n;
    unsigned char b[8];
    int k;

    for (k = 7; k >= 0; --k, v >>= 8)
        b[k] = v;
    fp_normaliz(n, b);
#else /* big endian: addin's bytes as they are */
    fp_normaliz(n, (unsigned char *) n);
#endif
}

#if defined(MWOS) && defined(_BIG_END)
/* addin (n, c): n = n * 10 + (c - '0') in bytes 1-7 of n (big-endian;
 * byte 0 is left alone); non-zero if that passes 56 bits. Callers only
 * test it, and drop n then. devsys (step 28): in assembly with mul, a
 * byte at a time from the low end. It was three 7-byte shifts and a
 * 7-byte add in C, each byte's carry a "x >>= 8" (a library loop of 8
 * shifts): 1.8M instructions on te. The result is the same: n * 10 + d
 * passes 56 bits exactly when one of the old steps did */
#asm
_addin: pshs u
 ldu 4,s n
 ldb 7,s c
 subb #$30 the value of the digit
 clra
 pshs d the carry, at first the digit
 leau 8,u
 ldx #7
adn1 lda ,-u
 ldb #10
 mul
 addd ,s
 stb ,u
 tfr a,b
 clra
 std ,s
 leax -1,x
 bne adn1
 puls d
 puls u,pc
#endasm

#else   /* portable but needs long long integers */

addin(n,c)
int64_t *n;
char c;
{
    int64_t val = *n;

    val = val * 10 + (c - '0');

    *n = val;
    if (val >> 56)  /* devsys: 7 bytes, as the 6809's addin */
        return 1;

    return 0; /* assume we didn't wrap around */
}

#endif
