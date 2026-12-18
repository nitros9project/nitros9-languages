#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

/*	Canonicalize our system definitions: __unix__, _OS9, _OSK, _OS9000
 */
#if defined(unix) || defined(__linux__) || defined(__MACH__)
# ifndef __unix__
#  define __unix__	1
# endif
#endif

#ifdef OS9
# ifndef _OS9
#  define _OS9	1
# endif
#endif

#ifdef OSK
# ifndef _OSK
#  define _OSK	1
# endif
#endif

/*	In some cases, we just want to know if we're running on a Microware-style
 *	operating system, because that means we've got paths like /dd/foo.
 */
#if defined(_OS9) || defined(_OSK) || defined(_OS9000)
# define MWOS	1
#endif

#ifdef MAIN
# define global
#else
# define global	extern
#endif

/*	Floating-point format
 *
 *	The native compiler uses a variant of PDP-11 D_floating format for
 *	'double'. devsys: the cross-compiler keeps a float or double constant
 *	in that format too, its bytes in the 6809's order, and does what the
 *	compiler does with constants (build a literal, negate, convert) the
 *	way the 6809's cfloats.a does it (fp6809.c). So both compilers write
 *	the same bytes; the host's IEEE doubles lost 3 bits and made HUGE_VAL
 *	0. A struct, so that host arithmetic on a constant doesn't compile.
 *	D110: the 6809's wcc68 too. Built in CMOC's convention, its own
 *	'double' is CMOC's 4-byte single, not cfloats.a's 8 bytes, so it
 *	keeps its constants as Linux's does and fp6809.c does the work.
 */
# define FP6809
typedef struct { unsigned char b[8]; } dbl6809;
typedef struct { unsigned char b[4]; } flt6809;
# define D_NEG(p)	fp_neg (p)
# define D_FROMI(p, i)	fp_ltod (p, (long) (i))
# define D_FROML(p, l)	fp_ltod (p, l)
# define D_TOI(p)	((int) (short) fp_dtol (p))
# define D_TOL(p)	fp_dtol (p)
# define D_TOF(f, d)	fp_dtof (f, d)
long fp_dtol ();

/*	Endianness definitions.
 *
 *	We want the UNIX-style BYTE_ORDER/foo_ENDIAN definitions as well as the
 *	simple flag-based ones OSK/OS-9000 use today.
 */
#ifdef __unix__
# include <unistd.h>
/* the compiler's own byte order (gcc, clang): macOS has no <endian.h> */
# if defined __BYTE_ORDER__ && __BYTE_ORDER__ == __ORDER_BIG_ENDIAN__
#  define _BIG_END 1
# elif defined __BYTE_ORDER__ && __BYTE_ORDER__ == __ORDER_LITTLE_ENDIAN__
#  define _LIL_END 1
# elif defined __BYTE_ORDER__ && __BYTE_ORDER__ == __ORDER_PDP_ENDIAN__
#  define _PDP_END 1
# else
#  error "unknown endianness, can't continue"
# endif
#else /* not UNIX */
# define LITTLE_ENDIAN	1234
# define BIG_ENDIAN	4321
# define PDP_ENDIAN	3412
# if defined(MWOS)
#  if defined(_OS9) || defined(_OSK) || defined(_BIG_END) /* predefined bigendian */
#   define BYTE_ORDER	BIG_ENDIAN
#   ifndef _BIG_END
#    define _BIG_END 1
#   endif
#  elif defined(_LIL_END)
#   define BYTE_ORDER	LITTLE_ENDIAN
#  endif /* done with MWOS */
# elif defined(_WIN32)
#  define BYTE_ORDER	LITTLE_ENDIAN
#  define _LIL_END 1 /* done with Win32 */
# else
#  warning "unknown system, arbitrarily assuming big-endian"
#  define BYTE_ORDER	BIG_ENDIAN
#  define _BIG_END 1
# endif
#endif /* not UNIX */

/*  Machine/Operating System dependent definitions.
 *
 *  see also 'local.c'.
 */

#ifdef _OS9
# define INTTYPE	int
# define LONGTYPE	long
# define FLOATYPE	flt6809		/* fp6809.c (D110) */
# define DBLETYPE	dbl6809
# define ALLOCATE	sbrk	/* was ibrk: on the F256, F$Fork won't start a
				 * 6-block module with more than 8K of data, but
				 * sbrk can grow it later (devsys phase 7) */
#endif

#ifdef _OSK
# define INTTYPE	short
# define LONGTYPE	long
# define FLOATYPE	float
# define DBLETYPE	double
# define ALLOCATE	ebrk
#endif

#ifdef __unix__
# include <string.h>
# include <fcntl.h>

# define direct
# define register
# define INTTYPE	short
# define LONGTYPE	long
# define FLOATYPE	flt6809
# define DBLETYPE	dbl6809
# define ALLOCATE	sbrk
#endif

#define MICRO               /* suppresses word boundary forcing */
#define DOFLOATS            /*  include floating point code */
#define FNAMESIZE   128     /* file name size (was 30: error messages cut paths) */

#define LINESIZE    256
#define MODNAMSIZE  15      /* module name */

#define NAMESIZE    31      /* significant characters in an identifier
                             * (devsys: was 8; las and llink take 63) */
#define SHORTNAME   8       /* name room in every symbol entry; a longer
                             * name gets a longer entry (lex.c lookup) */
#define UNIQUE      '_'     /* for local labels etc. */
#define NEWLINE     13

/* Symbols and lists are kept by handle, in banked storage (symdb.c) */
typedef unsigned SYM;       /* a symbol; 0 is none */

/* INTP: an int that can also carry a pointer (step 33, D72). wcc68 passes
 * either through some parameters (gen's arg, deref's val): on the 6809 and
 * in a 32-bit Linux build an int holds a pointer, in a 64-bit one it can't.
 * wcpp defines _OS9 (and no Linux compiler does), so on the 6809 INTP is
 * int, as before. */
#ifndef _OS9
#include <stdint.h>
typedef intptr_t INTP;
#else
typedef int INTP;
#endif
typedef unsigned CELL;      /* a list cell; 0 ends a list */

/* a symbol's fields, for sget()/sput() */
#define S_TYPE      0       /* type of entry */
#define S_SIZE      1       /* size of entry */
#define S_DIMS      2       /* CELL: list of dimensions (car = size) */
#define S_OFFSET    3       /* general purpose */
#define S_STORAGE   4       /* storage class */
#define S_X         5       /* CELL: struct members (car = SYM), or
                             * a label's flags */
#define S_BLKLEV    6       /* block level of declaration */
#define S_DOWN      7       /* SYM: the 'hidden' outer declaration, or
                             * 1..256: the hash chain it hangs from */
#define S_NEXT      8       /* SYM: next entry in various lists */
#define S_HLINK     9       /* SYM: next symbol in its hash chain */
#define S_NSAVED    9       /* fields pushdown() saves */
#define S_NFIELDS   10      /* then the name */

/* SG_F(s) reads field F of symbol s, SP_F(s,v) writes it. On the 6809
 * each is a call to an assembly entry point for that field (symdb.c),
 * with the handle (and the value) in direct-page variables: 2 bytes
 * shorter at each of some 200 calls than pushing them. The value is
 * taken before the handle, so a field read inside v can't change it */
#ifdef _OS9
extern direct SYM symh;     /* symdb.c */
extern direct int symv;
#define SG_TYPE(s)        (symh = (s), sg0())
#define SG_SIZE(s)        (symh = (s), sg1())
#define SG_DIMS(s)        (symh = (s), sg2())
#define SG_OFFSET(s)      (symh = (s), sg3())
#define SG_STORAGE(s)     (symh = (s), sg4())
#define SG_X(s)           (symh = (s), sg5())
#define SG_BLKLEV(s)      (symh = (s), sg6())
#define SG_DOWN(s)        (symh = (s), sg7())
#define SG_NEXT(s)        (symh = (s), sg8())
#define SG_HLINK(s)       (symh = (s), sg9())
#define SP_TYPE(s,v)      (symv = (v), symh = (s), sp0())
#define SP_SIZE(s,v)      (symv = (v), symh = (s), sp1())
#define SP_DIMS(s,v)      (symv = (v), symh = (s), sp2())
#define SP_OFFSET(s,v)    (symv = (v), symh = (s), sp3())
#define SP_STORAGE(s,v)   (symv = (v), symh = (s), sp4())
#define SP_X(s,v)         (symv = (v), symh = (s), sp5())
#define SP_BLKLEV(s,v)    (symv = (v), symh = (s), sp6())
#define SP_DOWN(s,v)      (symv = (v), symh = (s), sp7())
#define SP_NEXT(s,v)      (symv = (v), symh = (s), sp8())
#define SP_HLINK(s,v)     (symv = (v), symh = (s), sp9())
#else
#define SG_TYPE(s)        sget(s,S_TYPE)
#define SG_SIZE(s)        sget(s,S_SIZE)
#define SG_DIMS(s)        sget(s,S_DIMS)
#define SG_OFFSET(s)      sget(s,S_OFFSET)
#define SG_STORAGE(s)     sget(s,S_STORAGE)
#define SG_X(s)           sget(s,S_X)
#define SG_BLKLEV(s)      sget(s,S_BLKLEV)
#define SG_DOWN(s)        sget(s,S_DOWN)
#define SG_NEXT(s)        sget(s,S_NEXT)
#define SG_HLINK(s)       sget(s,S_HLINK)
#define SP_TYPE(s,v)      sput(s,S_TYPE,v)
#define SP_SIZE(s,v)      sput(s,S_SIZE,v)
#define SP_DIMS(s,v)      sput(s,S_DIMS,v)
#define SP_OFFSET(s,v)    sput(s,S_OFFSET,v)
#define SP_STORAGE(s,v)   sput(s,S_STORAGE,v)
#define SP_X(s,v)         sput(s,S_X,v)
#define SP_BLKLEV(s,v)    sput(s,S_BLKLEV,v)
#define SP_DOWN(s,v)      sput(s,S_DOWN,v)
#define SP_NEXT(s,v)      sput(s,S_NEXT,v)
#define SP_HLINK(s,v)     sput(s,S_HLINK,v)
#endif

/* A list cell is two fields, read and written like a symbol's first two */
#define car(c)            SG_TYPE(c)
#define cdr(c)            SG_SIZE(c)
#define setcar(c,a)       SP_TYPE(c,a)
#define setcdr(c,d)       SP_SIZE(c,d)

/* Where a function uses several fields of one symbol in a row, it maps
 * the record once: p = SYMP(s), then p->type... Such a pointer is good
 * only until the next access to any other symbol or cell (another block
 * may be mapped then: the CC09-bankwin build checks it) */
#ifdef FIELD16
typedef short FIELD;        /* CC09-bank16: 2-byte fields, as on the 6809 */
#else
typedef int FIELD;
#endif
typedef struct symrec {
    FIELD type, size, dims, offset, storage, x, blklev, down, next, hlink;
    char name[1];
} symrec;
#ifdef _OS9
#define SYMP(s)           ((symrec *) (symh = (s), symp()))
symrec *symp();
#else
#define SYMP(s)           ((symrec *) bank_ptr(s))
#endif
char *bank_ptr();
int bank_ok();

SYM lookup(), symanon(), symmember();
CELL cons(), withcell();
char *symname();

typedef struct expstr {
    short type;             /* type of node */
    int size;               /* size of basic type */
    CELL dimptr;            /* list of dimensions */
    short op;               /* operator */
    union {
        int num;            /* numeric value */
#ifndef _OS9
        INTP ip;            /* newnode's value, int or pointer (step 33) */
#endif
        SYM sp;             /* symbol */
        long *lp;           /* long constant ptr */
#ifdef DOFLOATS
        FLOATYPE *fp;       /* float constant ptr */
        DBLETYPE *dp;       /* double constant ptr */
#endif
    } val;                  /* value or symbol ptr */
    struct expstr *left,    /* left node ptr */
                  *right;   /* right node ptr */
    short lno;              /* line # of token causing this node */
    char *pnt;              /* ptr to line position of token */
    short sux;              /* pseudo Sethi-Ullman number */
    short modifier;         /* added to NAME references */
} expnode;

#define NODESIZE sizeof(expnode)

expnode *strass(), *strcopy(), *optnode();  /* optim.c, step 34 */
long *lgrab();                  /* lex.c, D120 */

typedef struct initstruct {
    struct initstruct *initnext;    /* next initializer */
    expnode *initp;                 /* ptr to initializer expression */
    SYM initname;                   /* dude being initialized */
    expnode *initelts;              /* C99: its elements that aren't
                                     * constants (inits.c, D93) */
} initnode;

/* object sizes - char is by definition 1 */
#define INTSIZE     2
#define LONGSIZE    4

#ifdef  DOFLOATS
#define FLOATSIZE   4
#define DOUBLESIZE  8
#define DSIZE       (mflag ? 4 : DOUBLESIZE)    /* -m: CMOC's double is an
                                 * IEEE single, as its float (D94) */
#endif

#define POINTSIZE   2

/* operator precedence levels & associativity */
#define LEV_15  15  /* post-inc/dec, calls, array [], struct ./-> (ltr) */
#define LEV_14  14  /* pre-inc/dec, !/~, unary +/-, casts, ptr &* sizeof (rtl) */
#define LEV_13  13  /* multiply/divide/modulus (ltr) */
#define LEV_12  12  /* addition/subtraction (ltr) */
#define LEV_11  11  /* bitwise shifts (ltr) */
#define LEV_10  10  /* relational tests, < > <= >= (ltr) */
#define LEV_9   9   /* Test for (in)equality (ltr) */
#define LEV_8   8   /* bitwise AND (ltr) */
#define LEV_7   7   /* bitwise XOR (ltr) */
#define LEV_6   6   /* bitwise OR (ltr) */
#define LEV_5   5   /* logical AND (ltr) */
#define LEV_4   4   /* logical OR (ltr) */
#define LEV_3   3   /* ternary conditional (rtl) */
#define LEV_2   2   /* assignments (rtl) */
#define LEV_1   1   /* comma (ltr) */
#define LEV_0   0

/*  symbols  */
#define POINTER     0x10    /* type is "pointer to [basic type]" */
#define ARRAY       0x20    /* type is "array of [basic type]" */
#define FUNCTION    0x30    /* type is "function returning [basic type]" */

#define XTYPE       0x30    /* bit mask for type modifiers */
#define BASICT      0x0F    /* bit mask for just the basic type */

/* basic types */
#define UNDECL      0   /* type hasn't been declared */
#define INT         1   /* most convenient integer type */
#define CHAR        2   /* smallest unit of memory */
#define LONG        3   /* long int (and type modifier token) */
#define UNSIGN      4   /* unsigned int (and unsigned modifier token) */
#define UCHAR       5   /* unsigned char */
#define ULONG       6   /* unsigned long int */
#ifdef  DOFLOATS
#define FLOAT       7   /* 32-bit floating point */
#define DOUBLE      8   /* 64-bit floating point */
#endif
#define STRUCT      9
#define UNION       10
#define LABEL       11
#define USTRUCT     12  /* incomplete struct or union type */
#define VOID        13  /* C89's void (step 34); with -k, void is an int */
/* 14, 15 free */

/* storage classes */
#define ARG         16  /* function arguments */
#define AUTO        17  /* "auto" storage (on stack) */
#define STRTAG      18  /* struct tag */
#define EXTERN      19  /* stored somewhere else */
#define STATIC      20  /* global but "hidden" */
#define REG         21  /* register storage */
#define MOS         22  /* member of struct or union */
#define DIRECT      23  /* on direct page */
#define EXTERND     24  /* extern direct */
#define STATICD     25  /* static direct */
#define EXTDEF      26
#define VOIDK       27  /* the keyword void (step 34, C89: an int for now);
                         * under 128: lex.c's kwtypes[] is a char */
#define QUALK       28  /* const and volatile (step 34, C89): dropped by
                         * the lexer, so allowed wherever a qualifier is */
#define ENUMK       29  /* the keyword enum (step 34, C89) */
#define ASMK        49  /* CMOC's asm: "asm { text }" a statement, before
                         * a function definition no prologue or epilogue
                         * (step 34, nitros9-c-libs' printf.c) */
#define NORTSK      50  /* CMOC's __norts__: no rts after an asm function */
#define QVOL        1   /* symdb.c qualset() bits: volatile (phase A) */
#define QCONST      2   /* and const (D134) */
#define INCODE      1   /* -m: a global's offset (else unused) when it is a
                         * const object in the code, read ,pcr as CMOC
                         * puts it in rodata (D90) */
#define ENUMC       30  /* storage of an enumeration constant: offset is
                         * its value */
#define ENUMTAG     31  /* storage of an enum's tag */
#define RETURN      32
#define IF          33
#define WHILE       34
#define ELSE        35
#define SWITCH      36
#define CASE        37
#define BREAK       38
#define CONTIN      39
#define DO          40
#define DEFAULT     41
#define FOR         42
#define GOTO        43
#define TYPEDEF     44
#define DEFTYPE     45
#define CAST        46

#define SIGN        47  /* mostly ignored */
#define SHORT       48  /* short type modifier */

/* 49..63 reserved to avoid conflicting with functions returning types */

#define SEMICOL     64  /* ; expression terminator */
#define LBRACE      65  /* { block start */
#define RBRACE      66  /* } block end */
#define LBRACK      67  /* [ array index start */
#define RBRACK      68  /* ] array index end */
#define LPAREN      69  /* ( left parenthesis */
#define RPAREN      70  /* ) right paren */
#define COLON       71  /* : lots of uses */
#define COMMA       72  /* , comma operator */
#define KEYWORD     73
#define NAME        74
#define CONST       75  /* int constant */
#define STRING      76  /* string constant */
#define SIZEOF      77
#define INCBEF      78  /* ++x */
#define DECBEF      79  /* --x */
#define INCAFT      80  /* x++ */
#define DECAFT      81  /* x-- */
#define NOT         82  /* ! logical NOT */
#define AMPER       83  /* & address-of operator */
#define STAR        84  /* * pointer dereference, multiply */
#define NEG         85  /* - minus/negative */
#define COMPL       86  /* ~ complement */
#define DOT         87  /* . struct member access */
#define ARROW       88  /* -> struct member pointer access */
#define DBLAND      89  /* && logical AND */
#define DBLOR       90  /* || logical OR */
#define LCONST      91  /* long constant */
#ifdef DOFLOATS
#define FCONST      92  /* float constant */
#endif
/* HACK ALERT
    These token numbers must be in the same order as the DIV/MOD/SHR numbers.
    When processing division and shifts, the compiler sometimes subtracts the
    relation DIV-UDIV to get the unsigned operation.
*/
#define UDIV        93  /* unsigned integer division */
#define UMOD        94  /* % modulus (unsigned) */
#define USHR        95  /* >> (unsigned) */
#define RSUB        96
/* HACK ALERT
    These token numbers must be in the same order as the ASSPLUS numbers, or
    stuff *will* break. When processing assignment operators, the compiler
    generates the math operation by subtracting the difference between ASSPLUS
    and PLUS.
*/
#define PLUS        97  /* + add/positive */
#define MINUS       98
#define TIMES       99
#define DIV         100  /* / division character */
#define MOD         101  /* % modulus character */
#define SHR         102
#define SHL         103
#define AND         104
#define OR          105
#define XOR         106  /* ^ caret character */

/* conditional branch types */
#define EQ          107
#define NEQ         108
/* HACK ALERT
    The fact that these numbers are in exactly this order is used by the code.
    Don't change these numbers in relation to one another!
*/
#define LEQ         109
#define LT          110  /* < less than character */
#define GEQ         111
#define GT          112  /* > greater than character */
#define ULEQ        113
#define ULT         114
#define UGEQ        115
#define UGT         116

#define QUERY       117 /* ? conditional operator */
#define CALL        118
#define BSLASH      119 /* \ backslash character */
#define SHARP       120 /* # pound char (unused) */
#define PRIME       121 /* ' char constant start/end */
#define QUOTE       122 /* " quote mark */
#define LETTER      123
#define DIGIT       124
#define NEWLN       125 /* newline character (unused) */
#define SPACE       126 /* ' ' -- space character */

#define ASSIGN      127 /* = equals character */

/* code generator symbols */
#define STACK       128
#define DREG        129 /* in register D */
#define UREG        130 /* in register U */
#define XREG        131 /* in register X */
#define YREG        132 /* in register Y */
#define EXG         133 /* exchange two registers */
#define LEA         134
#define LOAD        135 /* load data into register */
#define NODE        136
#define STORE       137
#define PUSH        138
#define LEAX        139
#define JMP         140
#define JMPEQ       141
#define JMPNE       142
#define LOADIM      143 /* load immediate value into register */
#define FREG        144

#define COMPARE     145
#define CNDJMP      146 /* conditional jump */
#define ITOL        147 /* int to long */
#define LTOI        148 /* long to int */
#define CTOI        149 /* char to int */
#define UTOI        150 /* unsigned char to int */
#define UTOL        151 /* unsigned to long */
#define DBLOP       152 /* double operation (any) */
#define LONGOP      153 /* long operation (any) */
#define MOVE        154
#define STOI        155 /* short to int? (unused) */
#define TEST        156
#ifdef DOFLOATS
#define FTOD        157 /* float to double */
#define DTOF        158 /* double to float */
#define ITOD        159 /* int to double */
#define DTOI        160 /* double to int or unsigned */
#define LTOD        161 /* long to double */
#define DTOL        162 /* double to long */
#define UTOD        163 /* unsigned to double */
#endif
#define XIND        164 /* x indexed */
#define YIND        165 /* y indexed */
#define UIND        166 /* u indexed */

#define HALVE       167 /* division by two */
#define UHALVE      168 /* same (unsigned) */
#define IDOUBLE     169 /* multiplication by two */
#define CHALVE      170 /* char division by two */
#define UCHALVE     171 /* uchar division by two */

#define ELLIPSIS    172 /* ... in a prototype (step 34, C89) */

/* 173..189 reserved for expansion */

#define ASSPLUS     190 /* += */
#define ASSMIN      191 /* -= */
#define ASSMUL      192 /* *= */
#define ASSDIV      193 /* /= */
#define ASSMOD      194 /* %= */
#define ASSSHR      195 /* >>= */
#define ASSSHL      196 /* <<= */
#define ASSAND      197 /* &= */
#define ASSOR       198 /* |= */
#define ASSXOR      199 /* ^= -- rarely seen */
/*
 * THIS IS THE END.
 * Do not add tokens higher than 199 without also changing the size of the kw[]
 * array below and in misc.c!
 */

/* indirection masks */
#define INDIRECT    0x8000
#define NOTIND      0x7FFF

/* label tests */
#define DEFINED     1
#define GONETO      2

/* dp indicators */
#define DDP         1  /* on dp */
#define NDP         0  /* not on dp */

#define UNKN        0

#ifdef TRUE
#undef TRUE
#undef FALSE
#endif

#define TRUE        1
#define FALSE       0
#define ERR         0xFFFF

#define TAB_CHAR    9
#define LINEFEED    10
#define FORMFEED    12
#define RET_CHAR    13
#define VTAB_CHAR   11
#define BACKSPACE   8

#define btype(t)    ((t) & BASICT)
#define isptr(t)    (((t) & XTYPE) == POINTER)
#define isary(t)    (((t) & XTYPE) == ARRAY)
#define isftn(t)    (((t) & XTYPE) == FUNCTION)
#define modtype(t,b) (((t) & (~BASICT)) + b)

#define getlabel(a) (++curlabel)

#define islong(t)   ((t)->type == LONG || (t)->type == ULONG)
#define isuint(t)   ((t)->type == UNSIGN || (t)->type == UCHAR || (t)->type == ULONG)
#ifdef DOFLOATS
#define isfloat(t)  ((t)->type == FLOAT || (t)->type == DOUBLE)
#endif

global direct FILE  *in,    /* input file pointer */
                    *code;  /* code file pointer */

global direct int   lineno,     /* current line number */
                    errcount,
                    curlabel,   /* next internal label no. */
                    sp,         /* current stack pointer offset */
                    stlev,      /* stack reservation level */
                    callflag,   /* function call flag */
                    sflag,      /* suppress stack checking code */
                    kflag,      /* -k: K&R, void is an int (step 34) */
                    qconst,     /* the lexer dropped a "const" (D90) */
                    qvol,       /* and a "volatile" (phase A) */
                    mflag,      /* -m: CMOC's calling convention: C names
                                 * get a '_', a long result goes through a
                                 * hidden pointer (step 34, D90) */
#ifdef PROF
                    pflag,      /* if set generate profile calls */
#endif
                    ftype,      /* type of current function */
                    lastst,     /* last statement type */
                    blklev,     /* current block level */
                    breaklab,   /* break label */
                    cntlab,     /* continue label */
                    swflag,     /* current switch level */
                    mosflg,     /* member of structure flag */
                    sym;        /* current lexical token */
global direct INTP  symval;     /* and its associated value (a pointer
                                   for LCONST, FCONST: step 33) */
global direct int   scount,     /* chars on current line of string */
                    symline,    /* lineno of current symbol */
                    maxpush;    /* maximum push level */

global char filename[FNAMESIZE];    /* current filename buffer */

global direct SYM   arglist,    /* list of arguments */
                    labelist,   /* list of labels    */
                    vlist;      /* list of declared variables */

global direct char  *symptr,    /* start of current symbol */
                    cc,         /* current character */
                    *lobrk,     /* lower store bound */
                    *hibrk,     /* upper store bound */
                    *lptr;      /* input line pointer */

global direct FILE  *strfile;   /* strings output file */


extern char     chartab[128],   /* character translater table */
                valtab[128];    /* operator precedence table */

global SYM      hashtab[128],   /* main hash table */
                mostab[128];    /* structure hash table */

#ifdef PTREE
global char *kw[200];           /* pointers to symbol names */
# ifndef CKEYSFILE
#  ifdef MWOS
#   define CKEYSFILE "/dd/lib/ckeys"
#  else
#   define CKEYSFILE "/usr/local/share/wcc/ckeys"
#  endif
# endif
#endif

global direct int   dflag,  /* debug flag; if set causes tree prints */
                    lflag,  /* if set, source lines copied to code file */
                    tcount;

global direct SYM sdummy;       /* dummy expression node */

global expnode  *freenode;      /* free expression node list */

global char line[LINESIZE],     /* input line buffer */
            lastline[LINESIZE]; /* saved last line */

extern  char    strname[];      /* string file name */

/*  label state structure  */
#ifdef WPASS1
/* pass 1 of the split wcc68: the object lives in pass 2 (ir.h); pass 1
 * keeps its id, and the label id it last gave it, which it reads back */
typedef struct {
    int     labid,
            labnum;
} labstruc;
#else
typedef struct {
    int     labnum,
            labsp;
#ifdef REGCONTS
    expnode *labdreg,
            *labxreg;
#endif
} labstruc;
#endif


#include "msgs.h"

#ifndef MSGFILE
# define MSGFILE "/dd/SYS/wcc68.msg"
#endif

/*  function type definitions  */
char *grab(), *msg();

extern  expnode *parsexp(), *primary(), *explist(), *getcast(),
                *newnode(), *optim(), *fold(), *chtype(), *fixup(),
                *tranexp(), *tranbool(), *treecopy();

extern  CELL dimwalk();

#include "decls.h"

/* Step 33 (D72): on Linux the functions that pass an int or a pointer
 * through one parameter get prototypes, so an int argument is widened.
 * gen() is called with 1 to 4 arguments, K&R style, and doref/deref's
 * callers pass either kind: on Linux they are macros that cast each
 * argument (and give gen's missing ones 0), calling gen_, doref_ and
 * deref_; codgen.c defines them as GENFN, DOREFFN, DEREFFN. On the 6809
 * nothing changes. NODEVAL is newnode's store into a node's value. */
#ifndef _OS9
expnode *newnode(int op, expnode *left, expnode *right, INTP value, int lno, char *errpnt);
int gen_(int op, int rtype, INTP arg, expnode *val);
int doref_(int reg, int arg, INTP val, int offset);
int deref_(int arg, INTP val, int offset);
#define GEN4(a, b, c, d, ...) gen_((a), (b), (INTP) (c), (expnode *) (INTP) (d))
#define gen(...)            GEN4(__VA_ARGS__, 0, 0, 0, 0)
#define doref(r, a, v, o)   doref_((r), (a), (INTP) (v), (o))
#define deref(a, v, o)      deref_((a), (INTP) (v), (o))
#define GENFN               gen_
#define DOREFFN             doref_
#define DEREFFN             deref_
#define NODEVAL(n)          ((n)->val.ip)
#define eprintf(...)        fprintf(stderr, __VA_ARGS__)   /* ints and pointers */
#else
#define GENFN               gen
#define DOREFFN             doref
#define DEREFFN             deref
#define NODEVAL(n)          ((n)->val.num)
#endif
