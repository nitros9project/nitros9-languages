#include "op.h"

#ifdef UNIX
# include <unistd.h>
#endif

#define GRABSIZE 512

char *
grab(n)
unsigned n;
{
    char *ptr;

    if ((ptr = sbrk(n)) == (char *)-1) error("memory overflow");
    return (char *)ptr;
}

#ifndef _OS9
/* Linux: printf-style with stdarg, so an int or a pointer argument passes
 * whole on a 64-bit host (step 33); the 6809 keeps the K&R versions */
#include <stdarg.h>

error(char *fmt, ...)
{
    va_list ap;

    fprintf(stderr,"error: ");
    va_start(ap, fmt);
    vfprintf(stderr,fmt,ap);
    va_end(ap);
    putc('\n',stderr);
    bank_done();        /* devsys: give the RAM blocks back */
    exit(1);
}
#else
error(s1,s2,s3,s4)
char *s1,*s2,*s3,*s4;
{
    fprintf(stderr,"error: ");
    fprintf(stderr,s1,s2,s3,s4);
    putc('\n',stderr);
    bank_done();        /* devsys: give the RAM blocks back */
    exit(1);
}
#endif

#ifdef DEBUG
#ifndef _OS9
debug(char *fmt, ...)
{
    va_list ap;

    if (dbflag) {
        va_start(ap, fmt);
        vfprintf(stderr,fmt,ap);
        va_end(ap);
    }
}
#else
debug(fmt,s1,s2,s3,s4)
char *fmt,*s1,*s2,*s3,*s4;
{
    if (dbflag) fprintf(stderr,fmt,s1,s2,s3,s4);
}
#endif

prtins(i)
H i;
{
    H l, a;
    int t;

    if (dbflag) {
        fprintf(stderr,"@%04x ",i);
        for (l = I_LLIST(i); l; l = L_NEXTL(l))
            fprintf(stderr,"%s%s",LAB(l)->lname,L_NEXTL(l) ? "/" : "");
        if (i == ilist)
            fprintf(stderr," (list head)\n");
        else {
            t = I_ITYPE(i);
            fprintf(stderr," %s ",MNEMOF(i));
            a = I_ARG(i);
            if (a == 0)         /* a branch whose label isn't set yet */
                putc('\n',stderr);
            else
                fprintf(stderr,"%s\n",(t & BRANCH ? LAB(a)->lname : ARG(a)));
        }
    }
}
#endif
