#include "cj.h"
#include "ir.h"

#ifdef ERROR	/* work around a header bug on some OS9/6809 installs */
# undef ERROR
#endif

#define        ESCHAR         '#'
#define        ERROR          '0'
#define        FATERR         '1'
#define        ASSLINE        '2'
#define        WARNLEV        'W'     /* new in dcpp */
#define        NEWLINO        '5'
#define        SOURCE         '6'
#define        NEWFNAME       '7'
#define        ARTHFLG        '8'
#define        PSECT          'P'

#define isdigit(c) (chartab[c] == DIGIT)
/*
#ifdef  SPLIT
static long soffset;
#endif
*/


preinit()
{
        lptr=line;
        *line='\0';
        cc=' ';
}


blanks()
{
        while(cc==' ' || cc == '\t') getch();
}


getch()
{
        if(cc= *lptr++)
                ;
        else
                cc=getlin();
}


getlin()
{
        int lno, n, x;
        static char temp[LINESIZE];
        static direct int lineflg;
        char *cgets();

        if(lineflg == 0) {
                lineflg = 1;
                lptr = "";
                return ' ';
        }
        lineflg = 0;
        strcpy(lastline,line);
        for(;;) {
                if((lptr=cgets())==NULL) {
                        return EOF;
                }

                if(*lptr == ESCHAR) {
                        n = lptr[1];
                        if(cgets() == NULL)
                                return EOF;
                        switch(n)  {
                        case NEWLINO:
                                lineno=atoi(line);
                                continue;
                        case SOURCE:
                                comment();
                        case ASSLINE:
#ifdef SPLIT
                                passthru();
#endif
                                fprintf(code,"%s\n",line);
                                continue;
                        case NEWFNAME:
                                strncpy (filename, line, sizeof (filename) - 1);
                                filename[sizeof (filename) - 1] = '\0';
#ifdef SPLIT
                                p2file(filename);
#endif
#ifdef WPASS1
                                {   /* pass 2 gets it (ir1.c) */
                                    extern direct int irnewfile;
                                    irnewfile = 1;
                                }
#endif
                                if(cgets() == NULL)
                                        return EOF;
                                continue;
                        case PSECT:
                                strcpy(temp,line);
                                if(cgets() == NULL)
                                        return EOF;
#ifdef SPLIT
                                passthru();
#endif
                                fprintf(code," psect %s,0,0,%d,0,0\n",
                                             temp,atoi(line));
#ifdef SPLIT
                                passthru();
#endif
                                fprintf(code," nam %s\n",temp);
                                continue;
                        case ERROR:
                        case FATERR:
                        case WARNLEV:
                                strcpy(temp,line);
                                if(cgets() == NULL)
                                        return EOF;
                                lno = atoi(line);
                                if(cgets() == NULL)
                                        return EOF;
                                x = atoi(line);
                                if(cgets() == NULL)
                                        return EOF;
#ifdef WPASS1   /* pass 2 prints it, in order (ir1.c) */
                                ir_ppmsg(n,temp,lno,x,line);
#else
                                if (lno)
                                        eprintf("%s:%d: ",filename,lno);
                                else
                                        eprintf("args: ");
                                if (n == WARNLEV)
                                        eprintf("*** warning: %s ***\n",line);
                                else {
                                        ++errcount;
                                        eprintf("*** %s ***\n",line);
                                }
                                if(temp[0]){
                                        eputs(temp);
                                        for(;x;--x)
                                                putchar(' ');
                                        puts("^");
                                }
#endif
                                if (n == FATERR)
#ifdef  SPLIT
                                        tidy();
#else
                                        errexit();
#endif
                                continue;
                        }
                }
                else {
#ifdef  SPLIT
/*
                        p2line(++lineno,soffset);
*/
                        ++lineno;
#else
                        ++lineno;
#endif
                        return ' ';
                }
        }
}


/* this atoi is smaller than the library version */
#ifdef _OS9
atoi(s)
register char *s;
{
        int n = 0;

        while (isdigit (*s))
                n = n * 10 + (*s++ - '0');

        return n;
}
#endif


#ifdef _OS9
/* lnfast (lp, max): the characters of the line that are already in
 * in's buffer, up to its CR, copied to lp while lp < max; returns lp.
 * devsys (step 28): cgets called getc for each one and went round its
 * switch, about 30 instructions a character; here 10. The CR, the end
 * of the buffer and everything else are left to getc, as before (stdio:
 * _ptr at 0, _end at 4, _flag at 6; a file written in update mode,
 * _WRITTEN, reads as EOF in getc, so it is left to getc entirely) */
char *lnfast();
#asm
_lnfast: pshs u
 ldx <_in
 ldu 4,s lp
 lda 6,x
 bita #1 _WRITTEN
 bne lnf9
 ldd 4,x _end
 pshs d
 ldx ,x _ptr
lnf1 cmpx ,s
 bhs lnf3
 cmpu 8,s max
 bhs lnf3
 ldb ,x
 cmpb #$0D CR
 beq lnf3
 stb ,u+
 leax 1,x
 bra lnf1
lnf3 leas 2,s
 tfr x,d
 ldx <_in
 std ,x _ptr
lnf9 tfr u,d
 puls u,pc
#endasm
#endif

char *
cgets()                 /* Function to input a line of source.
                         * Returns a pointer to the start of the line
                         * if all is well.
                         * Returns NULL on end of file.
                         * 'exit' on error or line too long
                         */
{
        int c;
        static char *max = &line[LINESIZE-1];   /* marker for size */
        register char *lp = line;

#ifdef  SPLIT
#ifdef CUTOUT
        soffset = ftell(in);             /* file position for pass 2 */
#endif
#endif
        if((c = getc(in)) == EOF){
                if(ferror(in)) {
                        fputs("error reading input\n",stderr);
#ifdef SPLIT
                        tidy();
#else
                        errexit();
#endif
                }
                return NULL;
        }

        while(lp != max)
                switch (c) {
                        case '\n':
                        case EOF:
                                *lp = '\0';
                                return line;    /* normal return point */
                        default:
                                *lp++ = c;
#ifdef _OS9
                                lp = lnfast(lp, max);
#endif
                                c = getc(in);
                }

        /* if we get here, lp == max; i.e. too far */
        symline = ++lineno;             /* fix up for 'error' */
        symptr = line;
        fatal(M_INPUT_LINE_TOO_LONG);   /* NO RETURN ! */
}

