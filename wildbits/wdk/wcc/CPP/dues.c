/*
	$Id$
*/
#include "prep.h"
#ifdef UNIX
#include <strings.h>
#include <stdlib.h>
#endif
#include <errno.h>


#define MAXIFS 32

static short nextncnt;


char *
nextname(fname, delimiter)
char *fname;
char delimiter;
{
	static char nambuf[FNAMSIZE];	/* an include record's size */

	if (delimiter == '"' && nextncnt < 0) {
		nextncnt = 0;
		return strcpy(nambuf, fname);
	}

	if (nextncnt < inclcount) {
		if (strlen(incl[nextncnt]) + strlen(fname) + 1 >= FNAMSIZE)
			fatal("include path too long");
		sprintf (nambuf, "%s/%s", incl[nextncnt++], fname);
		return nambuf;
	} else return NULL;
}


doinclude()
{
	register char *nameptr, c;
	char fname[FNAMSIZE], *last, msg[FNAMSIZE + 32];
	register FILE *fp;
	int lasterr;

	if (process) {							/* ok to do this? */
		skipsp(1);							/* skip spaces */
		symptr = lptr;
		gch(KEEPSP);
		c = cch;
		nameptr = fname;
		if (c == '"' || c == '<') {
			gch(SKIPSP);
			if (c == '"') nextncnt = -1;
			else {
				c = '>';
				nextncnt = 0;
			}
			while (cch && cch != c) {
				if (nameptr == fname + FNAMSIZE - 1)
					fatal("include file name too long");
				*nameptr++ = cch;
				gch(SKIPSP);
			}
			*nameptr = '\0';
			skipsp(1);	/* get rid of (possible) comment */
			for (last = fname; nameptr = nextname(fname, c); last = nameptr) {
				if (fp = fopen(nameptr, "r")) {
					register include *nptr;

					nptr = (include*)grab(sizeof(include));
					nptr->next = inclptr;
					nptr->lno = lineno;
					nptr->fp = in;
					strcpy(nptr->fname, filename);
					strcpy(nptr->modname, modname);
					setfile(strcpy(filename, nameptr));
					strcpy(modname, makename(nameptr));
					putesc(NEWFNAME, filename, modname);
					inclptr = nptr;

					putesc(NEWLINO, INTARG(0));
					setline(lineno = 0);
					in = fp;
					return 0;
				} else lasterr = errno;
			}
			sprintf (msg, "can't open %s (err=%d)", last, lasterr);
			fatal (msg);
		} else fatal("incorrect include file syntax");
	}
}


dodefine(func)
int func;
{
	char name[NAMESIZE];
	macro *old;

	if (process) {
		skipsp(1);
		gch(KEEPSP);
		if (isalpha(cch) || cch == '_') {
			getword(name, NAMESIZE);
			if (func == DEFINE) {
				skipsp(1);
				/*
				 * C89 allows a redefinition that is the same (white
				 * space aside): parse it, drop it, warn if it differs.
				 * The first definition stays.
				 */
				if (old = findmac(name)) {
					if (redefmac(old, addmac(name, 0)))
						lwarning("redefined macro");
				} else if (strcmp(name, "defined") == 0) {
					lerror("can't #define defined");
				} else {
					addmac(name, 0);
				}
			} else {
				delmac(name);
			}
		} else {
			lerror("illegal macro name");
		}
	}
}


int	iftop, elseflag;
static struct
{
	int		oldproc, oldelse, hitaltern;
} ifstack[MAXIFS];


docond()
{
	if (iftop < MAXIFS) {
		/*
		 * skipsp(1);
		 * gch(SKIPSP);
		 */
		symptr = lptr;
		ifstack[iftop].oldelse = elseflag;
		if (ifstack[iftop].oldproc = process) {
			ifstack[iftop].hitaltern = process = eval();
		} else {
			ifstack[iftop].hitaltern = FALSE;
		}
		iftop++;
		elseflag = TRUE;
	} else {
		lerror("#if nesting too deep");
	}
}


doifdef(_bool)
{
	char name[NAMESIZE];
	
	if (iftop < MAXIFS) {
		skipsp(1);
		gch(SKIPSP);
		symptr = lptr;
		if (isalpha(cch) || cch == '_') {
			getword(name, NAMESIZE);
			ifstack[iftop].oldelse = elseflag;
			if (ifstack[iftop].oldproc = process)
				ifstack[iftop].hitaltern = process = _bool ^ !findmac(name);
			else
				ifstack[iftop].hitaltern = FALSE;
			iftop++;
			elseflag = TRUE;
		} else {
			lerror("illegal #if macro name");
		}
	} else {
		lerror("#if nesting too deep");
	}
}


doelif()
{
	if (elseflag) {
		/*
		 * skipsp(1);
		 * gch(SKIPSP);
		 */
		symptr = lptr;
		if (ifstack[iftop - 1].oldproc && !ifstack[iftop - 1].hitaltern)
			ifstack[iftop - 1].hitaltern = process = eval();
		else
			process = FALSE;
	} else {
		lerror("no #if for #elif");
	}
}


doelse()
{
	if (elseflag) {
		process = ifstack[iftop - 1].oldproc && !ifstack[iftop - 1].hitaltern;
		elseflag = FALSE;
	} else {
		lerror("no #if for #else");
	}
}


unstack()
{
	if (iftop) {
		process = ifstack[--iftop].oldproc;
		elseflag = ifstack[iftop].oldelse;
	} else {
		lerror("too many #endifs");
	}
}


doliner()
{
	register int i;
	char name[NAMESIZE];

	if (process) {
		skipsp(1);
		gch (KEEPSP);
		getword(name, NAMESIZE);
		if (i = atoi(name)) {
			setline(lineno = i);
		}
		skipsp(1);
		gch (KEEPSP);
		getfile(name, NAMESIZE);
		if (*name)
		{
			setfile(strcpy(filename, name));
			strcpy(modname, makename(filename));
		}
		putesc(NEWFNAME, filename, modname);
	}
}


dowarning()
{
	char			lin[LINESIZE];
	register char	*sptr;

	if (process) {
		skipsp(1);
		gch (KEEPSP);
		sptr = lin;
		while (cch && cch != '\n') {
			*sptr++ = cch;
			gch (KEEPSP);
		}
		*sptr = '\0';
		warning(lin);
	}
}


doerror()
{
	char			lin[LINESIZE];
	register char	*sptr;
	if (process) {
		skipsp(1);
		gch (KEEPSP);
		sptr = lin;
		while (cch && cch != '\n') {
			*sptr++ = cch;
			gch (KEEPSP);
		}
		*sptr = '\0';
		lerror(lin);
	}
}
