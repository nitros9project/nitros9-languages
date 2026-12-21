
/* ******************************************************************** *
 * part 8 - for RMA                                                     $
 * This deals with input/output.. both printing/listing and the rof,    $
 *                          symbol table etc..                          $
 *                                                                      $
 * $Id::                                                                $
 * ******************************************************************** */

#include <time.h>
#ifdef COCO
#include <os.h>                 /* _os_getime (D109) */
#endif
#ifndef COCO
#include <stdlib.h>
#endif
#include "rma.h"

/* OS-9's F$Time packet, for _os_getime() (D109: nitros9-c-libs' getime is
 * C3's only). Our own name: the wcc library calls it
 * struct sgtbuf, nitros9-c-libs struct os_time (D104) */
struct ostime {
    unsigned char t_year, t_month, t_day, t_hour, t_minute, t_second;
};

#ifndef COCO
/* The time las writes into ROF headers, listings and dtb/dts. With
 * SOURCE_DATE_EPOCH set (reproducible-builds.org) it is that time, in UTC,
 * so a build gives the same bytes every time (make check, step 33, D72);
 * without it, the local time as before. */
struct tm *
nowtm (ZILCH)
{
    char *e = getenv ("SOURCE_DATE_EPOCH");
    time_t t;

    if (e && *e)
    {
        t = (time_t) strtol (e, NULL, 10);
        return gmtime (&t);
    }
    t = time (0);
    return localtime (&t);
}
#endif

#define BEGIN 0                 /* fseek "place" */
#define DO_FF putc( 0x0c, PrtPth );
#define DO_CR putc ( '\n', PrtPth );

/* A 16-bit value, high byte first. (The 6809 build used to fwrite the
 * value's first two bytes, which for a long - a common's address - is
 * the high half.) */
#define PUTINT(i,c) (putc (((i) >> 8) & 0xff, c), putc ((i) & 0xff, c))

static long CurFPos = 0;

static struct binhead
{                               /* header structure */
#ifdef COCO
    long h_sync;                /* d03e0 */
    _ushort h_tylan;            /* d03e4 */
#else
    char h_sync[4];
    char h_tylan[2];
#endif
    char h_valid,                                      /* d03e6 */
         h_date[5],                                    /* d03e7 */
         h_edit,                                       /* d03ec */
         h_spare;                                      /* d03ed */
#ifdef COCO
    _ushort h_udata,    /* Uninit NDP data size */
            h_udpd,     /* Uninit DP data size  */
            h_idata,    /* Init NDP data size   */
            h_idpd,     /* Init DP data size    */
            h_ocode,    /* Code size            */
            h_stack,    /* Stack size           */
      h_entry;          /* Program entry point  */
} RofHdr = {
    0x62cd2387, 0, 0,
   {0, 0, 0, 0, 0},
    0, 1, 0, 0, 0, 0, 0, 0, 0
};
#else
    char h_udata[2],
         h_udpd[2],
         h_idata[2],
         h_idpd[2],
         h_ocode[2],
         h_stack[2],
         h_entry[2];
} RofHdr =
{
    {'\x62', '\xcd', '\x23', '\x87'},
    { 0, 0},
    0,
    {0, 0, 0, 0, 0},
    0, 1,
    {0, 0},
    {0, 0},
    {0, 0},
    {0, 0},
    {0, 0},
    {0, 0},
    {0, 0}
};

#endif

static void do_reflist (
#ifndef _OS9
    REFH parm
#endif
);

static int DecSFil ();

static void PrtSmbl (
#ifndef _OS9
    SYMH smbl
#endif
);

static void wrtxtrn (
#ifndef _OS9
    SYMH parm1
#endif
);

static void wrt_global (
#ifndef _OS9
    SYMH parm
#endif
);

static void ck_xtrnl();

static void cantopen (
#ifndef _OS9
    const char *fna
#endif
);

/* ******************************************************** *
 * GetOpts - Parse command line for options.                *
 *          This uses the same routine that interprets      *
 *          inline options (read from source file)          *
 * ******************************************************** */

/* ******************************************************** *
 * set_pragmas() - lwasm's --pragma=a,b,c, or a "pragma"    *
 *          line's operand (lwstruct.c). The ones las       *
 *          implements change its behaviour; the rest are   *
 *          accepted and ignored, so lwasm command lines    *
 *          work unchanged. Returns where the list ended.   *
 * ******************************************************** */

static char *PragFlag[] = {&PragNoCase, &PragUndefZero, &PragExport,
                           &PragAutoBr, &PragNoFwd, &PragAutoBr, &PragNoFwd};

char *
#ifndef _OS9
set_pragmas (char *list)
#else
set_pragmas (list)
     char *list;
#endif
{
    char name[32];
    register int n;
    register char *p;

    while (*list > ' ')         /* to a blank: a "pragma" line too */
    {
        for (n = 0; (*list > ' ') && (*list != ',') && (n < 31); ++list)
        {
            name[n++] = _tolower (*list);
        }

        name[n] = '\0';

        if (*list == ',')
        {
            ++list;
        }

        /* the names was implements, a flag each (PragFlag): the first
         * five set theirs, the last two clear autobranchlength's
         * (part3.c) and noforwardrefmax's (labels.c, D129) */

        for (p = "nosymbolcase\0condundefzero\0export\0autobranchlength\0"
                 "noforwardrefmax\0noautobranchlength\0forwardrefmax\0",
             n = 0; *p; p += strlen (p) + 1, ++n)
        {
            if (strcmp (name, p) == 0)
            {
                *PragFlag[n] = (n < 5);
            }
        }
    }

    return list;
}

/* -DNAME[=value] definitions from the command line (lwasm's -D) */

static char *Defines[32];
static int DefCount;

/* ******************************************************** *
 * do_defines() - Create a "set" symbol for each -D option, *
 *          as if the source began with "NAME set value".   *
 *          The value defaults to 1 and may be decimal,     *
 *          $hex or 0x hex, like lwasm's.                   *
 * ******************************************************** */

void
do_defines (ZILCH)
{
    int i;

    for (i = 0; i < DefCount; ++i)
    {
        char name[SYMLEN];
        register char *p = Defines[i];
        register int n = 0;
        long val = 1;
        SYMH sym;

        while (*p && (*p != '=') && (n < SYMLEN - 1))
        {
            name[n++] = *p++;
        }

        name[n] = '\0';

        if (*p == '=')
        {
            int base = 10;

            ++p;

            if (*p == '$')
            {
                base = 16;
                ++p;
            }
            else if ((p[0] == '0') && ((p[1] == 'x') || (p[1] == 'X')))
            {
                base = 16;
                p += 2;
            }

            for (val = 0; *p; ++p)
            {
                int d = ((*p >= '0') && (*p <= '9')) ? (*p - '0')
                      : ((*p >= 'a') && (*p <= 'f')) ? (*p - 'a' + 10)
                      : ((*p >= 'A') && (*p <= 'F')) ? (*p - 'A' + 10) : 99;

                if (d >= base)
                {
                    errexit ("bad -D value");
                }

                val = val * base + d;
            }
        }

        if (n == 0)
        {
            errexit ("bad -D option");
        }

        if ( ! (sym = sym_find (name)))
        {
            sym = sym_add (name);
        }

        sym_settyp (sym, CODENT | INIENT);     /* a "set" symbol */
        /* defined, a plain number. Keep LOC1BYT: it is the symbol
         * table tree's "real right child" flag (symtab.c), and this runs
         * again before pass 2 when the symbol may have children. */

        sym_setmsk (sym, (sym_msk (sym) & LOC1BYT) | RELATIVE | DIRENT);
        sym_setval (sym, val);
    }
}

static void one_arg ();
static char ModeSet;    /* --lwasm or --rma was given */

/* ******************************************************************** *
 * guess_mode() - With neither --lwasm nor --rma, the source decides:   *
 *                the first "psect" means RMA, the first "section" or   *
 *                "mod" means lwasm. A "psect" inside IF...ENDC (cgfx's *
 *                C3 version before its lwasm one) is only remembered:  *
 *                RMA if the file has no "section" or "mod" (phase A). Only the source files themselves   *
 *                are read (not use files), and only a line's operation *
 *                field counts. No such line: lwasm, as RMA can't put   *
 *                code or data outside a psect (raw data files, fonts). *
 *                Read a character at a time: las's data is one 8K      *
 *                block (D37)                                           *
 * ******************************************************************** */

static void
#ifndef _OS9
guess_mode (void)
#else
guess_mode ()
#endif
{
    const char **src;
    FILE *f;
    char word[8];
    int c, n, found = 0, depth = 0, condps = 0;

    for (src = SrcNam; src < LastSrc; ++src)
    {
        if ( ! (f = fopen (*src, "r")))
        {
            return;     /* the assembly itself reports it */
        }

        c = getc (f);

        while ((c != EOF) && ! found)
        {
            /* 0x0d and 0x0a, not '\n': on OS-9 '\n' is CR */

            if ((c != '*') && (c != ';'))       /* not a comment line */
            {
                while ((c != EOF) && (c != ' ') && (c != '\t') &&
                       (c != 0x0d) && (c != 0x0a))
                {
                    c = getc (f);       /* the label, if any */
                }

                while ((c == ' ') || (c == '\t'))
                {
                    c = getc (f);
                }

                n = 0;

                while ((c != EOF) && (c != ' ') && (c != '\t') &&
                       (c != 0x0d) && (c != 0x0a))
                {
                    if (n < (int) sizeof (word) - 1)
                    {
                        word[n] = _tolower (c);
                    }

                    ++n;
                    c = getc (f);
                }

                if ((n >= 2) && (word[0] == 'i') && (word[1] == 'f'))
                {
                    ++depth;            /* ifdef, ifeq, ifp1, ... */
                }

                if (n < (int) sizeof (word))
                {
                    word[n] = '\0';

                    if (strcmp (word, "endc") == 0)
                    {
                        --depth;
                    }
                    else if (strcmp (word, "psect") == 0)
                    {
                        if (depth > 0)
                        {
                            condps = 1;
                        }
                        else
                        {
                            found = 1;  /* RMA, the default */
                        }
                    }
                    else if ((strcmp (word, "section") == 0) ||
                             (strcmp (word, "mod") == 0))
                    {
                        LwasmMode = found = 1;
                    }
                }
            }

            while ((c != EOF) && (c != 0x0d) && (c != 0x0a))
            {
                c = getc (f);
            }

            c = getc (f);
        }

        fclose (f);

        if (found || condps)
        {
            return;             /* condps alone: RMA */
        }
    }

    LwasmMode = 1;
}

/* ******************************************************************** *
 * args_file() - --args=FILE: more arguments, read from FILE, separated *
 *               by spaces, tabs or line ends. The OS-9 shell takes at  *
 *               most 200 characters a line, and NitrOS9 builds need    *
 *               longer las commands than that.                         *
 * ******************************************************************** */

static void
#ifndef _OS9
args_file (char *name)
#else
args_file (name)
     char *name;
#endif
{
    FILE *f;
    char word[256];
    int c, n;

    if ( ! (f = fopen (name, "r")))
    {
        errexit ("can't open --args file");
    }

    do
    {
        n = 0;

        /* 0x0d and 0x0a, not '\n': on OS-9 '\n' is CR */

        while (((c = getc (f)) != EOF) && (c != ' ') && (c != '\t') &&
               (c != 0x0d) && (c != 0x0a))
        {
            if (n < (int) sizeof (word) - 1)
            {
                word[n++] = c;
            }
        }

        if (n)
        {
            char *a = (char *) getmem (n + 1);

            word[n] = '\0';
            strcpy (a, word);
            one_arg (a);
        }
    } while (c != EOF);

    fclose (f);
}

/* ******************************************************************** *
 * one_arg() - Handle one command-line argument.                        *
 * ******************************************************************** */

static void
#ifndef _OS9
one_arg (char *arg)
#else
one_arg (arg)
     char *arg;
#endif
{
    char var;

    if (strncmp (arg, "--pragma=", 9) == 0)
    {
        set_pragmas (arg + 9);
    }
    else if (strcmp (arg, "--lwasm") == 0)
    {
        LwasmMode = ModeSet = 1;
    }
    else if (strcmp (arg, "--rma") == 0)
    {
        LwasmMode = 0;
        ModeSet = 1;
    }
    else if (strncmp (arg, "--defs=", 7) == 0)
    {
        preload_add (arg + 7);   /* preload.c */
    }
    else if (strncmp (arg, "--args=", 7) == 0)
    {
        args_file (arg + 7);
    }
    else if (strncmp (arg, "--defsimg=", 10) == 0)
    {
        ImgName = arg + 10;     /* defsimg.c */
    }
    else if ((*arg == '-') && (arg[1] == 'D'))
    {
        /* -D is case-sensitive: lower-case -d is the page depth */

        if (DefCount >= 32)
        {
            errexit ("too many -D options");
        }

        Defines[DefCount++] = arg + 2;
    }
    else if (*arg == '-')
    {
        SrcChar = arg + 1;
        set_opts ();        /* Check to see if SrcChar must be passed */

        if ((OFlg) && ((var = _toupper (SrcChar[-1])) != '\0') &&
            (var == 'O') && (*SrcChar == '='))
        {
            if (O_Nam)
            {
                errexit ("too many object files");
            }
            else
            {
                O_Nam = ++SrcChar;
            }
        }

        if (_toupper(*SrcChar) == 'I')
        {
            char *p = ++SrcChar;

            if (*p == '=')
            {
                p++;
            }

            incdirs[inccount++] = p;
        }
    }
    else
    {
        if (LastSrc > &SrcNam[31])
        {
            errexit ("too many input files");
        }

        *(LastSrc++) = arg;
    }
}

void
#ifndef _OS9
GetOpts (unsigned _argc, char **_argv)  /* parse parameter line */
#else
GetOpts (_argc, _argv)
     unsigned _argc;
     char **_argv;
#endif
{
    SrcFile = OutFile = 0;
    PrtPth = stdout;
    ++_argv;

    while (--_argc)
    {
        one_arg (*_argv);
        ++_argv;
    }

    if (LastSrc == SrcNam)
    {
        errexit ("no input file");
    }

    if ( ! ModeSet)
    {
        guess_mode ();
    }

    if ( ! O_Nam)
    {
        O_Nam = "output.r";
    }
}

FILE *
#ifndef _OS9
f_opn (const char *fna, char *fmo)
#else
f_opn (fna, fmo)
     char *fna,
      *fmo;
#endif
{
    FILE *fptr;

    if ( ! (fptr = fopen (fna, fmo)) )
    {
        cantopen (fna);
    }

    return fptr;
}

/* one copy of the message (each use of a string is its own copy) */

static void
#ifndef _OS9
cantopen (const char *fna)
#else
cantopen (fna)
     char *fna;
#endif
{
    fprintf (stderr, "\"%s\" - ", fna);
    errexit ("can't open file");
}

/* Find and open a use-file (D126, lwasm's order): in the directory of
 * the file doing the use (from: the part of its path up to the last
 * '/'; none if the name is absolute or from has no directory, which is
 * the name as given), then in each include directory, the first of
 * them "." (rma_main.c). Returns the FILE * (UsePath is the path
 * opened), or 0.
 */

char UsePath[128];

FILE *
#ifndef _OS9
u_find(char *fna, char *from)
#else
u_find(fna, from)
    char *fna,
         *from;
#endif
{
     FILE           *fptr;
     register char  *p;
     int            i;

    for (i = -1; i < inccount; ++i)
    {
        if (i < 0)
        {
            p = ((*fna != '/') && (p = rindex (from, '/'))) ? p + 1 : from;
            *UsePath = '\0';
            strncat (UsePath, from, p - from);
        }
        else
        {
            sprintf (UsePath, "%s/", incdirs[i]);
        }

        if ((strlen (UsePath) + strlen (fna) < sizeof (UsePath)) &&
            (fptr = fopen (strcat (UsePath, fna), "r")))
        {
            return fptr;
        }
    }

    return 0;
}

/* Each open use-file (D126, D132): UseF[n] for level n of the use stack
 * (n = ThisFile - FrstFil; level 0, the source file, is CurSrcName):
 * its path as opened (u_find takes the including file's directory from
 * it) and, while a deeper file is read, its line count (FilLin is the
 * current file's). A path is kept once for the whole run in NamList
 * (getmem: a run meets few files, and was's data, stack and heap share
 * one 8K block, D37). UseFrom is the including file's of the use u_opn
 * opened last (defsimg.c records it).
 */

static struct
{
    char *nam;
    unsigned lin;
} UseF[USEMAX + 1];
static char *NamList;           /* each: the next one's address, the text */
char *UseFrom;

static char *
keepnam (ZILCH)
{
    register char *p;

    for (p = NamList; p; p = *(char **) p)
    {
        if ( ! strcmp (p + sizeof (char *), UsePath))
        {
            return p + sizeof (char *);
        }
    }

    p = (char *) getmem (strlen (UsePath) + 1 + sizeof (char *));
    *(char **) p = NamList;
    NamList = p;
    return strcpy (p + sizeof (char *), UsePath);
}

/* the file being read, as messages name it: "file:line: message" */

const char *
curfile (ZILCH)
{
    register char *p = UseF[ThisFile - FrstFil].nam;

    return p ? p : CurSrcName;
}

/* Open a use-file and make it the current file, its includer pushed;
 * it is an error if it can't be found */

FILE *
#ifndef _OS9
u_opn(char *fna)
#else
u_opn(fna)
    char *fna;
#endif
{
     FILE           *fptr;

    if ((ThisFile != &FrstFil[USEMAX]) &&
        (fptr = u_find (fna, UseFrom = (char *) curfile ())))
    {
        UseF[ThisFile - FrstFil].lin = FilLin;
        FilLin = 0;
        *(ThisFile++) = SrcFile;
        UseF[ThisFile - FrstFil].nam = keepnam ();
        return fptr;
    }

    fprintf (stderr, "%s:%u: ", curfile (), FilLin);    /* the use line */

    if (ThisFile == &FrstFil[USEMAX])
    {
        errexit ("use nesting too deep");
    }

    cantopen (fna);
    return 0;  /* Doesn't happen but it does keep gcc quiet */
}

/* ******************************************************************** *
 * pagehdr() - If we're not on Pass 2 and not listing, do nothing.      *
 *             If anything has been printed, first eject the page.      *
 *             Print header with current time, set list_line to 2       *
 * ******************************************************************** */

void
pagehdr (ZILCH)
    /*  Prints header for listing */
{
#ifdef COCO
    long now;
    struct ostime tm;
#else
    struct tm *tm;
#endif

    if (Pass2 && doList)
    {
        if (list_lin)
        {
            if (ff_flg)
            {
                DO_FF;
            }
            else
            {
                while (list_lin < PgDepth)
                {
                    DO_CR;
                    ++list_lin;
                }
            }
        }

#ifdef COCO
        _os_getime (&tm);
#else
        tm = nowtm ();
#endif
        printf ("%s  %02d/%02d/%02d  %02d:%02d", "was 0.1 (from Microware RMA V2.0)",
#ifdef COCO
                tm.t_month, tm.t_day, tm.t_year + 1900,
                tm.t_hour, tm.t_minute
#else
                tm->tm_mon + 1, tm->tm_mday, tm->tm_year + 1900,
                tm->tm_hour, tm->tm_min
#endif
            );

        printf ("   %-22s Page %03d\n", SrcNam[0], ++ListPag);
        printf ("%s - %s\n\n", _nam, _ttl);
        list_lin = 3;
    }
}

/* **************************************************************** *
 * newline() - Does a newline to listing.                           *
 *             Ejects page and prints header if needed.             *
 * **************************************************************** */

void
newline (ZILCH)
{
    if (Pass2 && doList)
    {
        if ((PgDepth - 3) < list_lin)
        {
            pagehdr ();
        }

        DO_CR;
        ++list_lin;
    }
}

/* ******************************************************************** *
 * getsrcline() - Retrieve a line from a source.  The source line will  *
 *                come from either the current source file, or the      *
 *                macro file if we're reading a macro.                  *
 * Returns: 1 on successful read of either sourcefile or macro          *
 *          0 on end of sourcefile(s)                                   *
 * ******************************************************************** */

/* stdio's read buffer: CoCoC's FILE and glibc's (getsrcline) */

#ifdef COCO
char *lncopy ();
#define BUFPTR(f) ((f)->_ptr)
#define BUFEND(f) ((f)->_end)
#else
#ifdef __GLIBC__
#define BUFPTR(f) ((f)->_IO_read_ptr)
#define BUFEND(f) ((f)->_IO_read_end)
#endif
#endif

int
getsrcline (ZILCH)
{
    int _curchr;        /* D137: getc's result; a char took 0xFF for EOF */
    register char *_dest;

    /* If we are in a macro, get it from macro file,
     * else get it from sourcefile
     */

    if (getmacline () == 0)
    {
        do
        {
            if (d00c4 && (ThisFile == FrstFil))
            {
                printf ("Asm:");
            }

            _dest = SrcChar = InpBuf;

            /* Read up to end of line, EOF, or read error. A line may end
             * with LF (Unix), CR (OS-9) or CR LF (DOS/Windows); the codes
             * are written as numbers because '\n' is CR on OS-9. A line
             * longer than InpBuf is cut short rather than overrunning it,
             * and a last line with no line ending still counts.
             */

            for (;;)
            {
#ifdef BUFPTR
                /* Ordinary characters straight from stdio's buffer (D64):
                 * the same characters getc would return, without a call
                 * each; getc below takes over at a line end, a character
                 * that reads as EOF ((char)-1), or the end of the buffer. */

#ifdef COCO
                /* in assembly below (step 27) */
                _dest = lncopy (SrcFile, _dest, &InpBuf[sizeof (InpBuf) - 1]);
#else
                register char *_p = BUFPTR (SrcFile);
                char *_end = BUFEND (SrcFile),
                     *_lim = &InpBuf[sizeof (InpBuf) - 1];

                while (_p < _end)
                {
                    /* One test passes every ordinary character: below it
                     * are 0x00-0x0d and (char)-1 */

                    if (((unsigned char)((_curchr = *_p) + 1) <= 0x0e) &&
                        ((_curchr == 0x0a) || (_curchr == 0x0d) ||
                         (_curchr == -1)))
                    {
                        break;
                    }

                    if (_dest < _lim)
                    {
                        *(_dest++) = _curchr;
                    }

                    ++_p;
                }

                BUFPTR (SrcFile) = _p;
#endif
#endif
                if ((_curchr = getc (SrcFile)) == -1)
                {
                    break;
                }

                if ((_curchr == 0x0a) || (_curchr == 0x0d))
                {
                    if (_curchr == 0x0d)
                    {
                        int _next = getc (SrcFile);

                        if ((_next != 0x0a) && (_next != -1))
                        {
                            ungetc (_next, SrcFile);
                        }
                    }

                    goto endline;
                }

                if (_dest < &InpBuf[sizeof (InpBuf) - 1])
                {
                    *(_dest++) = _curchr;
                }
            }

            if (_dest != InpBuf)    /* last line had no line ending */
            {
            endline:
                *_dest = '\0';
                ++ListLin;
                ++FilLin;
                return 1;
            }
        } while (DecSFil ());

        return 0;
    }
    else
    {
        return 1;
    }
}

/* ************************************************************ *
 * DecSFil() - Close current input file, decrements file stack  *
 *             and points SrcFile to previous file in stack     *
 * Returns: 0 when all sourcefiles are exhausted                *
 *          1 otherwise                                         *
 * ************************************************************ */

static int
DecSFil (ZILCH)
{
    if (ThisFile == FrstFil)
    {
        return 0;
    }

    if (fclose (SrcFile))
    {
        e_report ("file close error");
    }

    SrcFile = *(--ThisFile);
    FilLin = UseF[ThisFile - FrstFil].lin;

    if (ThisFile == ImgBase)
    {
        img_end ();             /* the use defsimg.c records has ended */
    }

    return 1;
}

/* ******************************************** *
 * DoSymTbl() - Print Symbol table to stdout    *
 * ******************************************** */

void
DoSymTbl (ZILCH)
{
    printf ("\nSymbol Table\n");
    PgWidth -= 24;
    sym_walk (PrtSmbl);

    if (SColumn > 0)
    {
        printf ("\n");
    }

    printf ("\n");
}

/* ************************************************************ *
 * PrtSmbl() - Called by sym_walk() to format and print symbol   *
 *             description to stdout for symbol defined in      *
 *             symbol passed in the parameter           *
 * ************************************************************ */

static void
#ifndef _OS9
PrtSmbl (SYMH smbl)
#else
PrtSmbl (smbl)
     SYMH smbl;
#endif
{
    register SYMH sblptr = smbl;

    if (SColumn > 0)
    {
        printf ("  |");
    }

    printf ("  %-9s %02x %02x %04x", sym_name (sblptr),
                                     sym_typ (sblptr),
                                     (sym_msk (sblptr)) & 0xff,
                                     sym_val (sblptr));

    if (((SColumn += 25) > PgWidth) || NarrowList)
    {
        printf ("\n");
        SColumn = 0;
    }
}

/* ******************************************************************** *
 * do_psect() - Interprets the psect line and sets up the ROF header    *
 *              Also, on Pass 2, establishes some of the file positions *
 *              in the output file if there is an output file           *
 *              and writes Global data                                  *
 * ******************************************************************** */

void
do_psect (ZILCH)
{
    char rof_nam[16];
    register char *destptr;
#ifdef COCO
    long now;
    struct ostime tm;
#else
    struct tm *tm;
#endif

    if (*SrcChar != '\0')
    {
        int _namlen;
        destptr = rof_nam;
        _namlen = 16;

        /* move psect name to local rof_nam */

        while ((_namlen--) && (*SrcChar != '\0') && (*SrcChar != ','))
        {
            *(destptr++) = *(SrcChar++);
        }

        *destptr = '\0';

        /* Type */

        if (iscomma ())
        {
            getNmbr ();
            ck_xtrnl ();
#ifdef COCO
            RofHdr.h_tylan = NmbrInt << 8;
#else
            RofHdr.h_tylan[0] = NmbrInt & 0xff;
#endif
            /* Language */

            if (iscomma ())
            {
                getNmbr ();
                ck_xtrnl ();
#ifdef COCO
                RofHdr.h_tylan |= NmbrInt;
#else
                RofHdr.h_tylan[1] = NmbrInt & 0xff;
#endif
                /* Edition */

                if (iscomma ())
                {
                    getNmbr ();
                    ck_xtrnl ();
                    RofHdr.h_edit = NmbrInt;

                    /* Stack size */

                    if (iscomma ())
                    {
                        getNmbr ();
                        ck_xtrnl ();
#ifdef COCO
                        RofHdr.h_stack = NmbrInt;
#else
                        storInt (RofHdr.h_stack, NmbrInt);
#endif
                        /* Code entry address */

                        if (iscomma ())
                        {
                            getNmbr ();
                            ck_xtrnl ();
#ifdef COCO
                            RofHdr.h_entry = NmbrInt;
#else
                            storInt (RofHdr.h_entry, NmbrInt);
#endif
                        }
                    }
                }
            }
        }
    }
    else
    {
        strcpy (rof_nam, "program");
    }

#ifdef COCO
    _os_getime (&tm);
    _strass (RofHdr.h_date, &tm, 5);
#else
    tm = nowtm ();
    RofHdr.h_date[0] = (tm->tm_year) & 0xff;
    RofHdr.h_date[1] = (tm->tm_mon) & 0xff;
    RofHdr.h_date[2] = (tm->tm_mday) & 0xff;
    RofHdr.h_date[3] = (tm->tm_hour) & 0xff;
    RofHdr.h_date[4] = (tm->tm_min) & 0xff;
#endif
    RofHdr.h_valid = HadError;
    RofHdr.h_spare = rversion;
#ifdef COCO
    RofHdr.h_udata = U_data;
    RofHdr.h_udpd = U_dpd;
    RofHdr.h_idata = I_data;
    RofHdr.h_idpd = I_dpd;
    RofHdr.h_ocode = CodeSize;
#else
    storInt (RofHdr.h_udata, U_data);
    storInt (RofHdr.h_udpd, U_dpd);
    storInt (RofHdr.h_idata, I_data);
    storInt (RofHdr.h_idpd, I_dpd);
    storInt (RofHdr.h_ocode, CodeSize);
#endif

    /* If applicable:
     * Write ROF header and write Global data info
     * Initialize file positions for begin of code, idpd, and idat
     */

    if (Pass2 && OutFile)
    {
        RofHdLoc = ftell (OutFile);     /*  ?? OutFile assumed */
        fwrite (&RofHdr, sizeof (RofHdr), 1, OutFile);
        fputs (rof_nam, OutFile);
        putc ('\0', OutFile);
        /*fwrite( &GlobCnt, 2, 1, OutFile ); */
        PUTINT (GlobCnt, OutFile);

        if (GlobCnt)
        {
            sym_walk (wrt_global);
        }

        O_idatBegin = (O_idpdBegin = (OCodeBegin = CurFPos = ftell (OutFile)) +
                 (long) CodeSize) + (long) I_dpd;
    }
}

static void
ck_xtrnl (ZILCH)
{
    if (Pass2 && RefExtern)
    {
        e_report ("no external allowed");
    }
}


void
wrtvalid (ZILCH)                 /* Write Valid into ROF header */
{
    unsigned hd_sz = (unsigned) (INTP) (&(RofHdr.h_valid)) - (unsigned) (INTP) (&RofHdr);

    if ((OutFile == 0) || (OFlg <= 0))
    {
        return;
    }

    fseek (OutFile, (RofHdLoc + (long) hd_sz), BEGIN);
    putc (HadError, OutFile);
    CurFPos = RofHdLoc + (long) hd_sz + 1;
}


void
#ifndef _OS9
w_ocod (char *_codaddr, int _codlen)
#else
w_ocod (_codaddr, _codlen)
     char *_codaddr;
     int _codlen;
#endif
{
    register long *_filpos;

    if (S_Addrs && _codlen)
    {
        *S_Addrs += _codlen;

        if (InModule || InTop)
        {
            mod_write (_codaddr, _codlen);
            return;
        }

        if ( (Pass2) && (DLocField & DIRENT) && (OutFile) && (OFlg > 0) )
        {
            if (WhereLoc & CODENT)
            {
                _filpos = &OCodeBegin;
            }
            else
            {
                if (WhereLoc & DIRENT)
                {
                    _filpos = &O_idpdBegin;
                }
                else
                {               /* INIENT (clear/init data) */
                    _filpos = &O_idatBegin;
                }
            }

            if (CurFPos != *_filpos)
            {
                fseek (OutFile, *_filpos, BEGIN);
            }

            fwrite (_codaddr, _codlen, 1, OutFile);
            CurFPos = *_filpos = *_filpos + (long) _codlen;
        }
    }
}

/* **************************************************************** *
 * wrt_refs() - Write all external, local, dp, non-dp refs          *
 *              and common symbols if applicable                    *
 * **************************************************************** */

void
wrt_refs (ZILCH)
{
    if (OutFile)
    {
        fseek (OutFile, O_idatBegin, BEGIN);

        /* Write external references */

        PUTINT (ref_cnt, OutFile);

        if (ref_cnt)
        {
            sym_walk (wrtxtrn);
        }

        /* Write local count */

        PUTINT (locl_cnt, OutFile);

        if (locl_cnt)                   /* Write locals, if any */
        {
            if (sym_refs (LRefs_Code))              /* refs to code */
            {
                do_reflist (sym_refs (LRefs_Code));
            }

            if (sym_refs (LRefs_DPD))              /* refs to dp data */
            {
                do_reflist (sym_refs (LRefs_DPD));
            }

            if (sym_refs (LRefs_NonDPdat))              /* refs to non-dp data */
            {
                do_reflist (sym_refs (LRefs_NonDPdat));
            }
        }

        /* Write commons if rof version > 0 */

        if (rversion)
        {
            /*fwrite( &comn_cnt, 2, 1, OutFile ); */
            PUTINT (comn_cnt, OutFile);

            if (comn_cnt)
            {
                sym_walk (wrtCmmns);
            }
        }
    }
}

/* ************************************************************ *
 * wrt_global() - sym_walk function.                             *
 *                Writes an entry contained in the symblstr     *
 *                passed as a parameter, into the ROF file      *
 * ************************************************************ */

static void
#ifndef _OS9
wrt_global (SYMH parm)
#else
wrt_global (parm)
     SYMH parm;
#endif
{
    register SYMH reg = parm;

    short sbloffst;
    char styp;

    /* if bit for 0x40 (NEGMASK) NOT SET */

    if ( (sym_msk (reg) & 0xc6) == (RELATIVE | CODENT | DIRENT) &&
         (sym_typ (reg) != (CODENT | DIRENT | INIENT)) )
    {
        fputs (sym_name (reg), OutFile);
        putc ('\0', OutFile);           /* Null-termiat name */

        /* write symbol type (8-bit), offset (16-bit) */

        styp = sym_typ (reg);
        sbloffst = sym_val (reg);

        /* llink only accepts a constant for a plain value; an exported
         * "set" symbol's final value is just that (lwasm mode, where the
         * export pragma exports set symbols too) */

        if (LwasmMode && ((styp & 0x0f) == (CODENT | INIENT)))
        {
            styp = (styp & 0xf0) | CODENT | DIRENT;
        }
#ifdef COCO
        fwrite( &styp, 3, 1, OutFile );
#else
        putc (styp, OutFile);
        PUTINT (sbloffst, OutFile);
#endif
    }
}

/* ******************************************************** *
 * CountRfs() : counts references and apparently reverses   *
 *              the direction ->NxtRef points in the line   *
 * Used for externals and commons                           *
 * ******************************************************** */


static int
CountRfs
#ifndef _OS9
    (SYMH smbls)
#else
    (smbls)
    SYMH smbls;
#endif
{
    register REFH _curnt;
    REFH next;
    int _refcount;

    _refcount = 0;
    next = sym_refs (smbls);          /* init next */
    sym_setrefs (smbls, 0);

    while ( (_curnt = next) )
    {
        next = ref_next (_curnt);
        ref_setnext (_curnt, sym_refs (smbls));     /* Point NxtRef to prev ref    */
        sym_setrefs (smbls, _curnt);             /* point sym_refs (smbls) to last */
        ++_refcount;
    }

    return _refcount;
}

static void
wrtxtrn 
#ifndef _OS9
    (SYMH parm1)
#else
    (parm1)
     SYMH parm1;
#endif
{
    register SYMH smbldef = parm1;
    short numrefs;

    if (    ! ((sym_msk (smbldef) & (NEGMASK | DIRENT)))
         &&   (sym_refs (smbldef))
         &&   ((numrefs = sym_typ (smbldef) & 0x0f) != (CODENT | DIRENT))
         &&   (numrefs != (CODENT | INIENT)))
    {
        /* Write null-terminated symbol name */
        fputs (sym_name (smbldef), OutFile);
        putc ('\0', OutFile);

        numrefs = CountRfs (smbldef);   /* Ref count */
        PUTINT (numrefs, OutFile);

        /* List all references to this name */

        do_reflist (sym_refs (smbldef));
    }
}

/* ******************************************************************** *
 * do_reflist() - Writes the whole list of references passed in the     *
 *                parameter                                             *
 * ******************************************************************** */

static void
#ifndef _OS9
do_reflist (REFH parm)
#else
do_reflist (parm)
     REFH parm;
#endif
{
    register REFH sref = parm;

    /* No fwrite of the entry, as RMA's 6809 build did: sref is a handle
     * into a banked block (symtab.c), not an address */

    while (sref)
    {
        putc (ref_typ (sref), OutFile);
        PUTINT ((int) ref_off (sref), OutFile);
        sref = ref_next (sref);
    }
}

void
#ifndef _OS9
wrtCmmns (SYMH parm)
#else
wrtCmmns (parm)
     SYMH parm;
#endif
{
    register SYMH reg = parm;
    int var;

    /* DIRENT && CODENT && RELATIVE && ! NEGMASK */

    if (((sym_msk (reg) & 0xc6) == (RELATIVE | CODENT | DIRENT)) &&
         ((sym_typ (reg) & 0x0f) == 7))    /* Code for Common */
    {
        fputs (sym_name (reg), OutFile);
        putc ('\0', OutFile);

        PUTINT (sym_val (reg), OutFile); /* Address of common  */

        var = CountRfs (reg);          /* Count refs to this */
        PUTINT (var, OutFile);

        do_reflist (sym_refs (reg));      /* Write all refs     */
    }
}

#ifdef COCO
/* lncopy (fp, dest, lim): getsrcline's loop above on the 6809 (step 27:
 * DCC's code took about 19 instructions a character, this 11). Copies
 * the ordinary characters at fp's _ptr (stdio.h: _ptr at 0, _end at 4)
 * to dest while dest < lim (the rest of an overlong line is dropped),
 * stops before LF, CR or the byte that reads as EOF ((char)-1: c + 1 is
 * 0x0b, 0x0e or 0, and only 0x00-0x0d and 0xff give c + 1 <= 0x0e), or
 * at the end of the buffer; sets _ptr there and returns dest. No operand
 * here ends in ",y": dco68 -2 would make it an extended address */
#asm
_lncopy: pshs u
 ldx 4,s fp
 ldd 4,x _end
 pshs d
 ldx ,x _ptr
 ldu 8,s dest
lnc1 cmpx ,s
 bhs lnc4
 lda ,x+
 tfr a,b
 incb
 cmpb #$0E
 bls lnc5
lnc2 cmpu 10,s lim
 bhs lnc1
 sta ,u+
 bra lnc1
lnc5 cmpb #$0B LF
 beq lnc3
 cmpb #$0E CR
 beq lnc3
 tstb (char)-1
 bne lnc2
lnc3 leax -1,x for getc
lnc4 tfr x,d
 ldx 6,s
 std ,x _ptr
 tfr u,d
 leas 2,s
 puls u,pc
#endasm
#endif
