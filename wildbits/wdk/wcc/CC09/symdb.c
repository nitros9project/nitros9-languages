/*
    symdb.c - dcc68's symbols and lists, kept by handle (devsys, step 20)

    Every symbol and every list cell lives in banked storage (bank.c)
    and is named by a handle, a 16-bit number, never by a pointer:

        sget(s,f) / sput(s,f,v)   read / write field f of symbol s (in
                                  the code: cj.h's SG_F(s) / SP_F(s,v))
        symname(s)                its name (a copy, good until the next call)
        lookup(name)              find a name, or make a new symbol for it
        symanon()                 a symbol in no table (the dummy)
        pushdown(s) / pullup(s)   hide an outer declaration / bring it back
        symfree(s)                drop a symbol at its block's end
        symdone()                 give all the storage back (every exit)

        cons(a,d)                 a new cell holding a, followed by d
        car(c) / cdr(c)           a cell's value / the next cell (cj.h:
        setcar(c,a) / setcdr(c,d) a cell's two fields are a symbol's first)

    A symbol is S_NFIELDS ints and then its name. Lists are cells of two
    ints: dimensions (car = the size) and struct members (car = the SYM).
    No pointer into storage survives a call here: another block may be
    mapped by then.
*/

#include "cj.h"
#include "ir.h"
#include "bank.h"

#define FIELDS(s)   ((FIELD *) bank_ptr(s))

direct SYM freesym;             /* free symbols (short names only) */
direct SYM freedown;            /* free push-down records */

#ifndef _OS9
sget(s,f)
SYM s;
{
    return FIELDS(s)[f];
}

sput(s,f,v)
SYM s;
{
    FIELDS(s)[f] = v;
}
#else
direct SYM symh;                /* the handle for sgN/spN/symp (cj.h) */
direct int symv;                /* and the value for spN */

/* sgN(): field N of symbol symh; spN(): set it to symv; symp(): symh's
 * record (cj.h's SG_, SP_, SYMP). A field is 2 bytes, at offset 2N.
 * "fcb $8C" is cmpx #, which skips the next entry's ldb. No sg6, sp6
 * or sp7: nothing uses them (a use would fail to link) */
#asm
_sg9: ldb #18
 fcb $8C
_sg8: ldb #16
 fcb $8C
_sg7: ldb #14
 fcb $8C
_sg5: ldb #10
 fcb $8C
_sg4: ldb #8
 fcb $8C
_sg3: ldb #6
 fcb $8C
_sg2: ldb #4
 fcb $8C
_sg1: ldb #2
 fcb $8C
_sg0: ldb #0
 bsr symf
 ldd ,x
 rts

_sp9: ldb #18
 fcb $8C
_sp8: ldb #16
 fcb $8C
_sp5: ldb #10
 fcb $8C
_sp4: ldb #8
 fcb $8C
_sp3: ldb #6
 fcb $8C
_sp2: ldb #4
 fcb $8C
_sp1: ldb #2
 fcb $8C
_sp0: ldb #0
 bsr symf
 ldd <_symv
 std ,x
 rts

_symp: clrb
 bsr symf
 tfr x,d
 rts

* X = the address of the field at offset B of symbol symh
symf pshs b
 ldd <_symh
 pshs d
 lbsr _bank_ptr
 leas 2,s
 tfr d,x
 puls b
 abx
 rts
#endasm
#endif

char *
symname(s)
SYM s;
{
    static char name[NAMESIZE+1];

    return strcpy(name,SYMP(s)->name);
}

#ifndef WPASS2	/* pass 2 of the split wcc68 keeps its own (ir2.c) */
SYM
lookup(name)
char name[];
{
    /* the symbol for 'name'; if there is none, make one */
    register symrec *p;
    register SYM s;
    SYM *tptr;
    int b, len;

    /* which symbol table is it in, which chain? */
    b = hash(name);
    tptr = (mosflg ? mostab : hashtab) + b;

    for (s = *tptr; s; s = p->hlink) {
        p = SYMP(s);
        if (p->name[0] == name[0] && strncmp(name,p->name,NAMESIZE) == 0)
            return s;
    }

    /* Entries have room for SHORTNAME characters, so short names cost
     * what they always did; a longer name gets a longer entry. Freed
     * entries are only reused for short names. */
    len = strlen(name);
    if (len <= SHORTNAME && (s = freesym)) freesym = SG_HLINK(s);
    else s = bank_alloc(S_NFIELDS * sizeof(FIELD)
                        + (len > SHORTNAME ? len : SHORTNAME) + 1);

    p = SYMP(s);
    strcpy(p->name,name);
    p->type = UNDECL;
    p->storage = 0;

    /* put the new entry on the front of the list;  the chance  */
    /* that a lookup is for a recently declared variable is     */
    /* high - this should therefore speed things up             */
    p->hlink = *tptr;
    *tptr = s;

    /* where symfree() unlinks it from: 1..128 hashtab, 129..256 mostab */
    p->down = (mosflg ? 128 : 0) + b + 1;

    return s;
}
#endif

/* A member of one struct only (step 34, C89): a record with its name,
 * in no hash chain, so lookup() never finds it; the struct's member list
 * does (memberof, optim.c). Never freed. */
SYM
symmember(name)
char name[];
{
    register SYM s;
    int len;

    len = strlen(name);
    s = bank_alloc(S_NFIELDS * sizeof(FIELD)
                   + (len > SHORTNAME ? len : SHORTNAME) + 1);
    strcpy(SYMP(s)->name,name);
    return s;
}

SYM
symanon()
{
    return bank_alloc(S_NFIELDS * sizeof(FIELD) + SHORTNAME + 1);
}

/* copy the fields pushdown() saves from one record to another */
static
copydown(from,to)
SYM from, to;
{
    FIELD save[S_NSAVED];

    move(FIELDS(from),save,sizeof save);
    move(save,FIELDS(to),sizeof save);
}

/* volatile objects (phase A): register tracking (regscont.c) must read
 * them again each time, never take a value D or X already holds. A short
 * table of handles, not a field: the type word has no bit to spare and
 * the storage class is read in too many places. Pass 1 marks a symbol
 * when its declaration says "volatile", pass 2 when OP_SYMDEF says so.
 * When the table is full, volall makes every symbol count as volatile:
 * no register reuse for the rest of the file, larger code but right */
#define VOLMAX 32
static SYM voltab[VOLMAX];
static int nvol;
static char volall;

volset(s,on)
SYM s;
{
    register int i;

    for (i = 0; i < nvol; ++i)
        if (voltab[i] == s) {
            if (!on) voltab[i] = voltab[--nvol];
            return;
        }
    if (on) {
        if (nvol < VOLMAX) voltab[nvol++] = s;
        else volall = 1;
    }
}

isvol(s)
SYM s;
{
    register int i;

    if (volall) return 1;
    for (i = 0; i < nvol; ++i)
        if (voltab[i] == s) return 1;
    return 0;
}

/* to push down an outer block declaration */
pushdown(s)
SYM s;
{
    register FIELD *p;
    SYM d;

    if (d = freedown) freedown = SG_NEXT(d);
    else d = bank_alloc(S_NSAVED * sizeof(FIELD));

    copydown(s,d);
    if (isvol(s)) {             /* the mark goes with the fields */
        volset(s,0);
        volset(d,1);
    }
    p = FIELDS(s);
    memset(p,0,S_NSAVED * sizeof(FIELD));
    p[S_DOWN] = d;
}

/* to recover outer block declaration */
pullup(s)
SYM s;
{
    register SYM d;

    copydown(d = SG_DOWN(s),s);
    volset(s,isvol(d));
    volset(d,0);
    SP_NEXT(d,freedown);
    freedown = d;
}

/* a symbol's block has ended: unlink it, or bring back what it hid */
symfree(s)
SYM s;
{
    register SYM *tab, p, n;
    int d;

#ifdef WPASS1
    ir_symgone(s);      /* pass 2 has its fields: forget them (ir1.c) */
#endif

    d = SG_DOWN(s);
    if (d > 0 && d <= 256) {
        tab = d > 128 ? &mostab[d - 129] : &hashtab[d - 1];
        if ((p = *tab) == s) *tab = SG_HLINK(s);
        else {
            while ((n = SG_HLINK(p)) != s) p = n;
            n = SG_HLINK(s);
            SP_HLINK(p,n);
        }
        SP_HLINK(s,freesym);
        freesym = s;
        volset(s,0);
    } else pullup(s);
}

/* give the storage back: on OS-9 every exit must */
symdone()
{
#ifdef SYMSTATS
    bank_stats();
#endif
    bank_done();
}

CELL
cons(a,d)
CELL d;
{
    register CELL c;

    c = bank_alloc(2 * sizeof(FIELD));
    setcar(c,a);
    setcdr(c,d);
    return c;
}
