/* **************************************************************** *
 * bank.c - storage for symbols and references in 8K blocks         *
 *                                                                  *
 * A Level 2 process sees 64K, and las's code takes 5 of its eight  *
 * 8K slots, which leaves too little room for the symbols of a      *
 * NitrOS9 source (DESIGN.md §6). So symbols and reference records  *
 * live in extra RAM blocks (F$AllRAM) that are mapped one at a     *
 * time into a free slot, the window (F$MapBlk / F$ClrBlk).         *
 *                                                                  *
 *      bank_alloc (size)   new zeroed storage: returns its handle  *
 *      bank_ptr (handle)   a pointer to it, good until bank_ptr is *
 *                          called for a handle in another block    *
 *      bank_done ()        give the blocks back (call before exit) *
 *                                                                  *
 * A handle is 16 bits: block number + 1 in the top 4, the offset   *
 * in the block / 2 in the low 12 (storage is 2-byte aligned). So   *
 * there are at most 15 blocks (120K), and a handle is never 0.     *
 *                                                                  *
 * The top slot (D69): on the F256 $FD00-$FFFF stay the same        *
 * whatever block is in slot 7 (the kernel's constant page, I/O,    *
 * vectors), so a window at $E000 holds only $E000-$FCFF. F$MapBlk  *
 * gives the highest free slot, so if slot 7 is free the first      *
 * window is there, before the first block has much in it; from     *
 * then on every block is filled only to 7,424 bytes (BlkLim).      *
 *                                                                  *
 * Three builds:                                                    *
 *   COCO     the real thing: one window, mapped by system calls    *
 *   BANKWIN  Linux, test build (build/bankwin): the same single    *
 *            window, emulated by copying a block in and out, so a  *
 *            pointer kept across a switch sees the wrong block's   *
 *            bytes, as it would on the 6809                        *
 *   other    Linux: every block stays where it is                  *
 *   SHORTWIN (Linux, with either) blocks filled only to 7,424      *
 *            bytes, as with a window at $E000                      *
 * **************************************************************** */

#include "rma.h"
#ifndef COCO
#  include <stdlib.h>
#endif

#define BLKSIZE 8192
#define MAXBLK  15
#define TOPWIN  0xE000          /* a window in the top slot... */
#define TOPLIM  (0xFD00 - TOPWIN)       /* ...holds 7,424 bytes */

#define HANDLE(b, o) ((((unsigned) (b) + 1) << 12) | ((unsigned) (o) >> 1))
#define HBLK(h) ((int) ((h) >> 12) - 1)
#define HOFF(h) (((h) & 0x0fff) << 1)

static int NBlk;                /* blocks allocated */
static int Used;                /* bytes used in the last one */
#ifdef SHORTWIN
static int BlkLim = TOPLIM;     /* bytes a block may hold */
#else
static int BlkLim = BLKSIZE;
#endif
static int BlkUsed[MAXBLK];     /* bytes used in each full one */
int BankCur = -1;               /* block in the window (symtab.c's search reads it) */
#if defined(COCO) || defined(BANKWIN)
static long Switches;           /* window changes (bank_stats) */
#endif

#ifdef COCO
static unsigned BlkNum[MAXBLK]; /* physical block numbers */
char *BankWin;                  /* where the window is, once mapped (and search) */

static int allram ();
static char *mapblk ();
static int clrblk ();
static int delram ();
#else
static char *Blk[MAXBLK];
#  ifdef BANKWIN
static char BankWin[BLKSIZE];
#  endif
#endif

/* ******************************************************************** *
 * newblock() - Add a block. Out of handles or out of RAM is the same   *
 *              error RMA always gave for a full table.                 *
 * ******************************************************************** */

static void
newblock (ZILCH)
{
    if (NBlk == MAXBLK)
    {
        symfull ();
    }

#ifdef COCO
    {
        int b = allram ();

        if (b == -1)
        {
            symfull ();
        }

        BlkNum[NBlk] = b;
    }
#else
    if ( ! (Blk[NBlk] = (char *) calloc (BLKSIZE, 1)))
    {
        symfull ();
    }
#endif

    if (NBlk)
    {
        BlkUsed[NBlk - 1] = Used;
    }

    ++NBlk;
    Used = 0;
}

#if defined(COCO) || defined(BANKWIN)

/* ******************************************************************** *
 * map() - Put block b in the window.                                   *
 * ******************************************************************** */

static void
#ifndef _OS9
map (int b)
#else
map (b)
     int b;
#endif
{
    ++Switches;
#ifdef COCO
    if (BankWin)
    {
        clrblk (BankWin);
    }

    if ( ! (BankWin = mapblk (BlkNum[b])))
    {
        errexit ("can't map symbol block");
    }

    if (((unsigned) BankWin == TOPWIN) && (BlkLim != TOPLIM))
    {
        /* the first window, as F$MapBlk gives the highest free slot */
        if ((NBlk > 1) || (Used > TOPLIM))
        {
            errexit ("symbol window in the top slot too late");
        }

        BlkLim = TOPLIM;
    }
#else
    if (BankCur >= 0)
    {
        memcpy (Blk[BankCur], BankWin, BLKSIZE);
    }

    memcpy (BankWin, Blk[b], BLKSIZE);
#endif
    BankCur = b;
}

#endif

#ifndef COCO
char *
#ifndef _OS9
bank_ptr (unsigned h)
#else
bank_ptr (h)
     unsigned h;
#endif
{
    register int b = HBLK (h);

#ifdef BANKWIN
    if (b != BankCur)
    {
        map (b);
    }

    return BankWin + HOFF (h);
#else
    return Blk[b] + HOFF (h);
#endif
}
#else
/* bank_ptr(h) on the 6809: the block is the high byte / 16 - 1, the
 * offset the low 12 bits * 2 (HBLK, HOFF). In assembly because DCC's
 * h >> 12 is a library loop a bit at a time (cclsr took 18% of each
 * pass), and every symbol, macro line and image record comes here.
 * BankCur is -1..14, so its low byte is enough to compare */
#asm
_bank_ptr: lda 2,s
 lsra
 lsra
 lsra
 lsra
 deca
 cmpa _BankCur+1,y
 bne bnkp2
bnkp1 ldd 2,s
 anda #15
 lslb
 rola
 addd _BankWin,y
 rts
bnkp2 tfr a,b
 clra
 pshs d
 lbsr _map
 leas 2,s
 bra bnkp1
#endasm
#endif

unsigned
#ifndef _OS9
bank_alloc (int size)
#else
bank_alloc (size)
     int size;
#endif
{
    unsigned h;

    size = (size + 1) & ~1;

    if ((NBlk == 0) || (Used + size > BlkLim))
    {
        newblock ();
    }

    h = HANDLE (NBlk - 1, Used);
    Used += size;
    memset (bank_ptr (h), 0, size);
    return h;
}

/* ******************************************************************** *
 * bank_mark() - A handle below every later allocation's (handles grow  *
 *               with each allocation).                                 *
 * bank_after() - The handle allocated after h, whose size was size.    *
 * (defsimg.c walks the symbols the defs created with them.)            *
 * ******************************************************************** */

unsigned
bank_mark (ZILCH)
{
    return NBlk ? HANDLE (NBlk - 1, Used) : HANDLE (0, 0);
}

unsigned
#ifndef _OS9
bank_after (unsigned h, int size)
#else
bank_after (h, size)
     unsigned h;
     int size;
#endif
{
    int b = HBLK (h);
    int o = HOFF (h) + ((size + 1) & ~1);

    if ((b < NBlk - 1) && (o >= BlkUsed[b]))
    {
        return HANDLE (b + 1, 0);
    }

    return HANDLE (b, o);
}

/* ******************************************************************** *
 * bank_done() - Unmap the window and free the blocks. On OS-9 a block  *
 *               from F$AllRAM stays allocated after the process ends   *
 *               unless it is given back, so every exit must call this. *
 * ******************************************************************** */

void
bank_done (ZILCH)
{
#ifdef COCO
    int b;

    if (BankWin)
    {
        clrblk (BankWin);
        BankWin = 0;
    }

    for (b = 0; b < NBlk; ++b)
    {
        delram (BlkNum[b]);
    }
#endif
    NBlk = 0;
    BankCur = -1;
}

#ifdef SYMSTATS
/* Measurement build: blocks used and window changes, to stderr */

void
bank_stats (ZILCH)
{
#if defined(COCO) || defined(BANKWIN)
    fprintf (stderr, "bankstats: blocks %d lastused %d switches %ld\n",
             NBlk, Used, Switches);
#else
    fprintf (stderr, "bankstats: blocks %d lastused %d\n", NBlk, Used);
#endif
}
#endif

#ifdef COCO
/* ******************************************************************** *
 * The system calls. DCC passes arguments on the stack (the first at    *
 * 2,s on entry) and returns in D; U and Y must be kept.                *
 *   allram ()         F$AllRAM, 1 block: its number, or -1             *
 *   mapblk (n)        F$MapBlk, block n: its address, or 0             *
 *   clrblk (addr)     F$ClrBlk, 1 block at addr                        *
 *   delram (n)        F$DelRAM, block n                                *
 * ******************************************************************** */

#asm
_allram pshs y,u
 ldb #1
 os9 $39 F$AllRAM
 bcc allr1
 ldd #-1
allr1 puls y,u,pc

_mapblk pshs y,u
 ldx 6,s
 ldb #1
 os9 $4F F$MapBlk
 bcc mapb1
 ldu #0
mapb1 tfr u,d
 puls y,u,pc

_clrblk pshs y,u
 ldu 6,s
 ldb #1
 os9 $50 F$ClrBlk
 puls y,u,pc

_delram pshs y,u
 ldx 6,s
 ldb #1
 os9 $51 F$DelRAM
 puls y,u,pc
#endasm
#endif

/* "symbol table overflow": one copy of the message (D128, labels.c) */

void
symfull (ZILCH)
{
    errexit ("symbol table overflow");
}
