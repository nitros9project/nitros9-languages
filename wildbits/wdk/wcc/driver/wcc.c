/*
	Driver for the new C compiler

	Based on 'cc', by Carl Kreider and others

	See 'git log' for changes.
*/
#include "wcc.h"

#ifdef MWOS
# include <module.h>
# include <os.h>	/* _os_modlink (D108) */
#else
# include <signal.h>
#endif
#include <errno.h>
#include <fcntl.h>
#include <stdlib.h>
#include <string.h>
#ifndef _OS9
# include <sys/stat.h>
# include <unistd.h>
# include <sys/wait.h>
#endif

/* creat's second argument: the new file's permissions, owner read and write.
 * On OS-9 they are modes.h's, which both C libraries have (nitros9-c-libs has
 * no sys/stat.h, D104). Was O_RDWR|S_IRUSR|S_IWUSR: the same 3 on OS-9, but
 * O_RDWR is an open mode, and on Linux it added write for others */
#ifdef _OS9
# include <modes.h>
# define TMPMODE (S_IREAD|S_IWRITE)
#else
# define TMPMODE (S_IRUSR|S_IWUSR)
#endif

cleanup (cptr)
int *cptr;
{
	if (childid) {
		kill (childid, 2);
		wait(cptr);
	}
	if (childid2) {         /* pass 1, beside pass 2 (runpipe) */
		kill (childid2, 2);
		wait(cptr);
	}

	if (newopath) {
		close (1);
		dup (newopath);
	}

	if (thisfilp)
		unlink (thisfilp);

	if (lasfilp)
		unlink (lasfilp);
}


trap (code)
int code;
{
	cleanup (&code);
	exit (code);
}


#define ARGSFAIL(f, a) error(f, a)
#define ARGSMEM(n) malloc(n)

/* --args=FILE: more arguments, read from FILE, separated by blanks or
 * line ends, in place of that argument (devsys D100; was has it too).
 * The OS-9 shell takes about 200 characters a line, and a program of
 * many files needs more. Returns the new count; *avp the new vector. */
#define MAXARGS 200
static char *argvx[MAXARGS + 1];

argsfile(ac, avp)
int ac;
char ***avp;
{
    char **av = *avp;
    char word[256];
    FILE *f;
    int c, n, i, nx;

    for (i = 0; i < ac; ++i)
        if (strncmp(av[i], "--args=", 7) == 0)
            break;
    if (i == ac)
        return ac;              /* none: argv as it is */
    for (nx = i = 0; i < ac; ++i) {
        if (strncmp(av[i], "--args=", 7) != 0) {
            if (nx < MAXARGS) argvx[nx++] = av[i];
            continue;
        }
        if ((f = fopen(av[i] + 7, "r")) == NULL)
            ARGSFAIL("can't open --args file %s", av[i] + 7);
        do {
            n = 0;
            /* 0x0d and 0x0a, not '\n': on OS-9 '\n' is CR */
            while ((c = getc(f)) != EOF && c != ' ' && c != '\t'
                    && c != 0x0d && c != 0x0a)
                if (n < (int) sizeof(word) - 1)
                    word[n++] = c;
            if (n) {
                word[n] = '\0';
                if (nx >= MAXARGS)
                    ARGSFAIL("more than %d arguments", MAXARGS);
                argvx[nx] = ARGSMEM(n + 1);
                strcpy(argvx[nx++], word);
            }
        } while (c != EOF);
        fclose(f);
    }
    argvx[nx] = 0;
    *avp = argvx;
    return nx;
}

main (argc, argv)
int argc;
char **argv;
{
	char          **emp;
	int           suffix, j, m, deltmpflg;
	register char *p;

	argc = argsfile (argc, &argv);
	j = 0;
	while ((--argc > 0) && (++j < 100)) {
		if (*(p = *++argv) == '-') {
			while (*++p) {
				switch (*p) {
					case 'a':                     /* stop at asm (no .r) (D) */
						aflag = TRUE;
						break;

					case 'b':                      /* use different "cstart" */
						bflag = TRUE;
						if (*(p + 1) != '=')
							break;
						strcpy (mainline, (p + 2));
						goto saver;

					case 'c':                        /* include comments (C) */
						cflag = TRUE;
						break;

					case 'C':     /* CMOC's convention, nitros9-c-libs (D91):
						       * the default since D116, kept for old
						       * command lines */
						Cflag = TRUE;
						break;

					case 'W':     /* Microware's convention (D116): its
						       * cstart.r and clib.l from /dd/lib,
						       * which devsys doesn't ship (CoCoC's,
						       * Microware's), headers from /dd/defs */
						Cflag = FALSE;
						break;

					case 'F':     /* floats: CMOC's --mc6839 (D94) */
						Fflag = TRUE;
						break;

					case 'd':                /* make identifier (define) (C) */
					case 'D':
						if (*(p + 1) == '\0')
							goto saver;
						*--p = '-';
						*(p + 1) = 'D';
						macarray[maccnt++] = p;
						goto saver;

					case 'e':                          /* set edition number */
						emp = &edition;
						goto emcommon;

					case 'f':                        /* set outfile path (L) */
						if (*++p != '=')
							goto saver;
						strcpy (objname, (p + 1));
						if (objname[0] == '\0')
							goto saver;
						++fflag;
						suffix = findsuff (objname);
						if (suffix == 'c')
							error ("Suffix '.%c' not allowed for output", suffix);
						goto saver;

					case 'k':                      /* preprocess in K&R mode */
						kflag = TRUE;
						break;

					case 'l':                       /* specify a library (L) */
						if (libcnt == 4) {
							error ("Too many libraries");
						} else if (*(p + 1) == 'g') {           /* want cgfx */
							lgflg++;
							goto saver;
						} else if (*(p + 1) == 'l') {         /* want lexlib */
							llflg++;
							goto saver;
						} else if (*(p + 1) == 's') {          /* want sys.l */
							lsflg++;
							goto saver;
						} else if (*(p + 1) != '=') {
							goto saver;
						}
						*--p = '-';
						libarray[libcnt++] = p;
						goto saver;

					case 'm':                             /* set memory size */
						emp = &xtramem;
						*p &= 0x5f;
					emcommon:
						if ((*(p + 1))) {
							*--p = '-';
							*emp = p;
						}
						goto saver;

					case 'M':                 /* ask linker for link map (L) */
						mflag = TRUE;
						break;

					case 'n':                      /* give module a name (L) */
						*--p = '-';
						modname = p;
						goto saver;

					case 'o':                            /* no optimizer (O) */
						oflag = FALSE;
						break;

					case 'O':                     /* stop after optimization */
						o2flg = TRUE;
						break;

					case '2':                    /* Optimize for Level 2 (O) */
						lv2flag = TRUE;
						break;

					case 'P':           /* use debug profiler (fall through) */
						p2flg = TRUE;
					case 'p':                            /* add profiler (C) */
						pflag = TRUE;
						break;

					case 'q':                              /* use quiet mode */
						qflag = TRUE;
						freopen ("c.errors", "w", stderr);
						break;

					case 'r':                        /* stop at .r (no link) */
						rflag = TRUE;
						if (*++p != '=')    /* support putting ROFs in a dir */
							goto saver;
						strcpy (rlib, (p + 1));
						if (*rlib == '\0')
							goto saver;
						strcat (rlib, "/");
						goto saver;
						break;

					case 's':                       /* no stack checking (C) */
						sflag = TRUE;
						break;

					case 'S':             /* ask linker for symbol table (L) */
						s2flg = TRUE;
						break;

					case 't':                   /* use transendental library */
						tflag = TRUE;
						break;

					case 'T':                /* use alternate (or NO) tmpdir */
						if (*(p + 1) != '=') {
							tmpdir = FALSE;
							break;
						} else {
							strcpy (tmpname, (p + 2));
							strcat (tmpname, "/");
						}
						goto saver;

					case 'V':                         /* give version number */
						hello = TRUE;
						logo();
						exit(0);
						break;

					case 'w':           /* waste the compile for error check */
						nullflag = TRUE;
						break;

					case 'x':           /* use the work dir for main library */
						xflag = TRUE;
						break;

					case 'z':
						zflag = TRUE;
						break;

					case '?':
						usage();
						break;

					default:
						error ("unknown flag: -%c\n", *p);
				}	/* end of switch */
			}	/* end of inner while */
saver:
			continue;
		}   /* end of if */
		else {
			switch ((suffix = findsuff (*argv))) {
				case 'r':
					rsufflg = 1;
				case 'a':
				case 'c':
				case 'o':
					suffarray[filcnt] = suffix;
					namarray[filcnt] = *argv;
					++filcnt;
					break;

				default:
					error ("%s: no recognised suffix", *argv);
			}	/* end of switch */
		}	/* end of else */
	}	/* end of outer while */

	/* command line now parsed, start real work */
	logo ();                                           /* identify ourselves */
	if (filcnt == 0)
		error ("%s: no input files", PROGNAME);

	if ((aflag && rflag))
		error ("incompatible flags");

	if (fflag && filcnt > 1 && (aflag || rflag))
		error ("%s: output name not applicable", objname);

	if (!fflag)
		strcpy (objname, ((filcnt == 1) ? namarray[0] : "output"));


	if (tmpdir && !(*tmpname)) {
		for (loopcnt = 0; loopcnt < sizeof (tmproot) / sizeof (char *); loopcnt++) {
			if (access (tmproot[loopcnt], 0x83) == 0) {
				strcpy (tmpname, tmproot[loopcnt]);
				strcat (tmpname, "/");
				break;
			}
		}
	}

	strcat (tmpname, tmptail);

	mktemp (tmpname);
	strcat (tmpname, ".m");	/* add a suffix for chgsuff */

#ifdef MWOS
	intercept (trap);
#else
	signal (SIGINT, (void (*)(int)) trap);
	signal (SIGQUIT, (void (*)(int)) trap);
	signal (SIGTERM, (void (*)(int)) trap);
#endif
	dummy ();

	for (j = 0; j < filcnt; ++j) {              /* for each file on cmd line */
		fprintf (stderr, "'%s'\n", namarray[j]);

		if (suffarray[j] == 'c') {
			deltmpflg = 1;               /* is C prog so prep and compile it */
			strcpy (destfile, tmpname);
			chgsuff (destfile, 'm');
			frkprmp = parmbuf;

			if (cflag)	/* we want comments */
				splcat ("-l");

			if (edition)	/* explicit edition number */
				splcat (edition);

			if (kflag)	/* K&R C: no __STDC__ (step 34, D82; wcpp's own
					 * -k also drops __DCC__ and changes macros) */
				splcat ("-U__STDC__");

			if (Cflag) {	/* nitros9-c-libs' headers, and only them:
					 * wcpp searches DEFS only without -I (D91) */
				if (!(p = chkccdev ()))
					error ("can't find default drive");
				sprintf (ofn, "-I=%s/defs/n9c", p);
				splcat (ofn);
				/* then wcc's own, stdarg.h, as CMOC's
				 * include directory (D116) */
				sprintf (ofn, "-I=%s/defs/wcc", p);
				splcat (ofn);
				if (Fflag)	/* the headers then declare atof ... */
					splcat ("-D_CMOC_MC6839_");
			}

			for (m = 0; m < maccnt;) {
				splcat (macarray[m++]);                 /* tack on "defines" */
			}
			splcat (namarray[j]);                   /* and now the file name */
			newopath = dup (1);
			close (1);
			if ((creat (destfile, TMPMODE)) != 1)
				error ("can't create temporary file for '%s'", namarray[j]);

			trmcat ();
			thisfilp = 0;
			lasfilp = destfile;
			runit (PREPROC, 1);
			close (1);
			dup (newopath);
			close (newopath);
			newopath = 0;

			/* now compile it: pass 1 and pass 2 at once, through a
			 * pipe (step 34, D74) */
			strcpy (srcfile, destfile);
			frkprmp = parmbuf;
			thisfilp = srcfile;

			if (nullflag) {
				/* waste the output. cc gave its one-pass c.comp -n
				 * here; dcc68 has no -n (it fails "unknown flag"),
				 * and -o=/nil already throws the code away */
#ifdef MWOS
				strcpy (destfile, "/nil");
#else
				strcpy (destfile, "/dev/null");
#endif
				deltmpflg = 0;
			} else {
				if (aflag) {
					if (fflag) {
						strcpy (destfile, objname);     /* explicit obj name */
					} else {
						strcpy (destfile, namarray[j]);
						chgsuff (destfile, 'a');
					}
				} else {
					chgsuff (destfile, 'i');
				}
			}

			if (sflag)
				splcat ("-s");          /* no stack checking */

			if (kflag)
				splcat ("-k");          /* K&R: void is an int */

			if (Cflag)
				splcat ("-m");          /* CMOC's convention (D90) */

			if (pflag)
				splcat ("-p");          /* wants profiler code */

			splcat (srcfile);

			trmcat ();
			lasfilp = destfile;
			sprintf (p2parm, " -o=%s\n", destfile);
			runpipe (COMPILER, COMPILER2, p2parm);
			unlink (srcfile);
		} else {
			deltmpflg = 0;
		}

		/* now assemble and perhaps optimize it */
		if (aflag || nullflag || (suffarray[j] == 'r')) {
			lasfilp = 0;                /* is .r so no work to do */
		} else {
			/* don't optimize ".a" or ".o" files */
			if ((suffarray[j] == 'a') || (suffarray[j] == 'o')) {
				strcpy (srcfile, namarray[j]);
				thisfilp = 0;
			} else {
				strcpy (srcfile, destfile);
				thisfilp = srcfile;
				if (oflag) {	/* optimize it? */
					frkprmp = parmbuf;

					if (lv2flag)
						splcat ("-2");          /* work only on Level II (O) */

					splcat (srcfile);
					if ((filcnt == 1) && !o2flg) {
						strcpy (destfile, tmpname);
						chgsuff (destfile, 'm');
					} else {
						if (fflag && o2flg) {
							strcpy (destfile, objname);
						} else {
							chgsuff (namarray[j], 'o');
							strcpy (destfile, namarray[j]);
						}
					}
					splcat (destfile);
					trmcat ();
					lasfilp = destfile;
					runit (OPTIMIZER, 0);
					if (deltmpflg)
						unlink (srcfile);
					strcpy (srcfile, destfile);
					thisfilp = srcfile;
				}
			}

			if (!o2flg) {
				frkprmp = parmbuf;

				if ((filcnt == 1) && !rflag) {
					strcpy (destfile, tmpname);
					chgsuff (destfile, 'r');
				} else {
					if (fflag && rflag) {
						strcpy (destfile, rlib);
						strcat (destfile, objname);
					} else {
						chgsuff (namarray[j], 'r');
						strcpy (destfile, rlib);
						strcat (destfile, namarray[j]);
					}
				}
				sprintf (ofn, "-o=%s", destfile);
				splcat (ofn);

				splcat (srcfile);

				trmcat ();
				lasfilp = destfile;
				runit (ASSEMBLER, 0);
				if (deltmpflg)
					unlink (srcfile);
			}
		}
	}	/* end of "for each file" */

	if (nullflag || aflag || rflag || o2flg)
		exit (0);

	/* now link all together*/
	frkprmp = parmbuf;

	if (!fflag)
		chgsuff (objname, '\0');
	sprintf (ofn, "-o=%s", objname);
	splcat (ofn);

	if (edition)
		splcat (edition);
	if (mflag)
		splcat ("-m");
	if (xtramem)
		splcat (xtramem);
	if (modname)
		splcat (modname);
	if (s2flg)
		splcat ("-s");

	if (!(p = chkccdev ()))
		error ("can't find default drive");

	if (bflag) {
		strcpy (ofn, mainline);	/* use cstart.r or whatever */
	} else {
		sprintf (ofn, "%s%s%s", p, libdir,	/* global */
			 Cflag ? "wcstart.r" : mainline);
	}
	splcat (ofn);

	if ((filcnt == 1) && (suffarray[0] != 'r')) {
		splcat (thisfilp = destfile);
	} else if (filcnt > LINKFILES) {
		/* more objects than wlink's startup takes as arguments
		 * (cstart.a's MAXARGS, 30, with the options and libraries):
		 * their names through a file, wlink --args=FILE, in their
		 * place in the order (D100); removed as the other temporaries */
		FILE *af;

		strcpy (argsname, tmpname);
		chgsuff (argsname, 'k');
		if ((af = fopen (argsname, "w")) == NULL)
			error ("can't create '%s'", argsname);
		for (j = 0; j < filcnt; ++j)
			fprintf (af, "%s\n", namarray[j]);
		fclose (af);
		sprintf (ofn, "--args=%s", argsname);
		splcat (ofn);
		thisfilp = argsname;
	} else {
		for (thisfilp = 0, j = 0; j < filcnt; ++j) {
			splcat (namarray[j]);
		}
	}

	for (j = 0; j < libcnt; j++) {
		splcat (libarray[j]);
	}

	if (lgflg) {
		/* -C: nitros9-c-libs' cgfx, built for CMOC's convention (D99) */
		sprintf (ofn, "-l=%s%s%scgfx.l", p, libdir, Cflag ? "n9" : "");
		splcat (ofn);
	}

	if (llflg) {
		sprintf (ofn, "-l=%s%slexlib.l", p, libdir);
		splcat (ofn);
	}

	if (lsflg) {
		sprintf (ofn, "-l=%s%ssys.l", p, libdir);
		splcat (ofn);
	}

	if (p2flg) {
		sprintf (ofn, "-l=%s%sdbg.l", p, libdir);
		splcat (ofn);
	}

	if (Cflag) {
		/* nitros9-c-libs as n9c.l (D113), then what it lacks (wcrt.l, D115).
		 * wlink reads a library once: two pairs of its members call each
		 * other, so it is named twice, and again after wcrt.l (D90) */
		/* -F: its floating library n9cf.l (D94) */
		sprintf (ofn, "-l=%s%sn9c%s.l", p, libdir, Fflag ? "f" : "");
		splcat (ofn);
		splcat (ofn);
		sprintf (ofn, "-l=%s%swcrt.l", p, libdir);
		splcat (ofn);
		sprintf (ofn, "-l=%s%sn9c%s.l", p, libdir, Fflag ? "f" : "");
		splcat (ofn);
	} else {
		sprintf (ofn, "-l=%s%sclib%s.l", xflag ? "" : p, xflag ? "" : libdir, tflag ? "t" : "");
		splcat (ofn);
	}

	trmcat ();
	lasfilp = 0;
	runit (LINKER, 0);
	cleanup ();
}


runit (cmd, code)
char  *cmd;
int code;
{
	fprintf (stderr, "%6s:%s", cmd, parmbuf);
	if (zflag)
		return 0;
#ifdef MWOS
	if ((childid = os9fork (cmd, frkprmsiz, parmbuf, 1, 1, 0)) < 0)
		error ("can't run '%s'", cmd);
#else
	if ((childid = fork()) == 0) { /* we're the child */
		char foo[4096];
		sprintf(foo, "%s%s", cmd, parmbuf);
		/* don't clean up. system() returns a wait status (exit
		 * code * 256), and exit() keeps only the low byte: pass
		 * the pass's own exit code, or every failure is 0 */
		childstat = system (foo);
		exit (WIFEXITED (childstat) ? WEXITSTATUS (childstat) : 1);
	} else if (childid < 0) { /* fork failed */
		error ("can't run '%s' -- fork() failed, reason: %s", cmd, strerror(errno));
		return 0;
	}
#endif
	wait (&childstat);
	childid = 0;
#ifndef MWOS
	childstat = WIFEXITED (childstat) ? WEXITSTATUS (childstat) : 1;
#endif
	if (childstat > code)
		trap (childstat);
}


/* Pass 1 (parameters in parmbuf) and pass 2 (p2parm) at once, pass 1's
 * output going to pass 2's input through a pipe (step 34, D74): the
 * intermediate file never reaches the disk, which made the first, file-
 * based split 20% slower. Pass 2 prints pass 1's messages and ends with
 * its status, so pass 2's is the one that counts. */
runpipe (cmd1, cmd2, p2parm)
char  *cmd1, *cmd2, *p2parm;
{
	int s2 = 0;
#ifdef MWOS
	int p, save, id1, id, st, n;
#else
	char foo[8192];
	int len;
#endif

	fprintf (stderr, "%6s:%s", cmd1, parmbuf);
	fprintf (stderr, "%6s:%s", cmd2, p2parm);
	if (zflag)
		return 0;
#ifdef MWOS
	if ((p = open ("/pipe", 3)) < 0)
		error ("can't open a pipe for '%s'", cmd1);
	save = dup (1);                 /* pass 1's standard output */
	close (1);
	dup (p);
	id1 = os9fork (cmd1, frkprmsiz, parmbuf, 1, 1, 0);
	close (1);
	dup (save);
	close (save);
	if (id1 < 0) {
		close (p);
		error ("can't run '%s'", cmd1);
	}
	childid2 = id1;
	save = dup (0);                 /* pass 2's standard input */
	close (0);
	dup (p);
	childid = os9fork (cmd2, strlen (p2parm), p2parm, 1, 1, 0);
	close (0);
	dup (save);
	close (save);
	close (p);                      /* so pass 2 sees pass 1's end */
	if (childid < 0) {
		childid = 0;
		error ("can't run '%s'", cmd2);
	}
	for (n = 2; n; --n)
		if ((id = wait (&st)) == childid)
			s2 = st;
	childid = childid2 = 0;
#else
	len = strlen (parmbuf) - 1;     /* without its newline */
	sprintf (foo, "%s%.*s |%s%s", cmd1, len, parmbuf, cmd2, p2parm);
	s2 = system (foo);
	s2 = WIFEXITED (s2) ? WEXITSTATUS (s2) : 1;
#endif
	if (s2)
		trap (s2);
}


char *
chkccdev ()
{
#ifdef MWOS
	char          *s, c;
	register char *p;
	mod_data      *q;
	mod_config    *r;

	/* devsys (D108): nitros9-c-libs' _os_modlink (language, then the
	 * type already in the upper nibble: Data $40, Systm $C0), which returns
	 * the error code and the module through a pointer; modlink and munlink
	 * are only in C3's build of their library */
	if (_os_modlink ("ccdevice", 0, 0x40, &q) == 0) {
		strcpy (devnam1, (char *) q + q->m_data);
		_os_modunlink (q);
		return (devnam1);
	} else if (_os_modlink ("Init", 0, 0xC0, &r) == 0) {
		s = (char *) r + r->m_sysdrive;
		p = devnam1;
		while ((c = *s++) > 0) {
			*p++ = c;
		}
		*p++ = (c & 0x7f);
		*p = 0;
		_os_modunlink (r);
		return (devnam1);
	}
	return defdrive;
#else
	return defdrive;
#endif
}


#ifndef _OS9
/* Linux: printf-style with stdarg, so a char argument passes whole on a
 * 64-bit host (step 33); the 6809 keeps the K&R version */
#include <stdarg.h>

error (char *format, ...)
{
	va_list ap;

	hello = TRUE;
	logo ();                            /* print logo if not done yet */
	va_start (ap, format);
	vfprintf (stderr, format, ap);
	va_end (ap);
	putc ('\n', stderr);
	trap (0);
}
#else
error (format, arg)
char  *format, *arg;
{
	hello = TRUE;
	logo ();                            /* print logo if not done yet */
	fprintf (stderr, format, arg);
	putc ('\n', stderr);
	trap (0);
}
#endif


chgsuff (s, c)
char  *s, c;
{
	register char *p = s;

	while (*p++) {
		;
	}
	if (*(p - 3) != '.')
		return 0;
	if (c == '\0') {
		*(p - 3) = 0;
	} else {
		*(p - 2) = c;
	}
}



findsuff (p)
register char *p;
{
	int  j;
	char c;

	j = 0;
	while (c = *p++) {
		if (c == '/') {
			j = 0;
		} else {
			j++;
		}
	}
	if ((j <= 29) && (j > 2) && (*(p - 3) == '.')) {
		return (*(p - 2) | 0x40);
	} else {
		return (0);
	}
}


splcat (s)
char  *s;
{
	register char *p = s;

	*frkprmp++ = ' ';
	while (*frkprmp++ = *p++) {
		;
	}
	--frkprmp;
}


trmcat ()
{
	*frkprmp++ = '\n';
	*frkprmp = '\0';
	frkprmsiz = frkprmp - parmbuf;
}


dummy ()
{
}


logo ()
{
	static int done = FALSE;
	if (hello && !done) {
		done++;
		fprintf (stderr, "%s version %d.%d.%d\n", PROGNAME, VERSION, REVISION, PATCHLVL);
	}
}


usage()
{
	register char	**p;
	static char	*help[] = {
		"wcc - a compiler for the C programming language",
		"Usage: wcc [options] FILE...",
		"General options:",
		"   -2           Use Level 2-only optimizations",
		"   -a           Stop after generating assembly",
		"   -c           Include C comments in assembly",
		"   Default: CMOC's convention, nitros9-c-libs",
		"                (/dd/defs/n9c, /dd/lib/n9c.l)",
		"   -W           Microware's convention: /dd/defs,",
		"                cstart.r and clib.l (not supplied)",
		"   -F           Floats (n9cf.l; FPO9 in /dd/cmds)",
		"   -dSYM[=val]  Define a preprocessor symbol",
		"   -f=<path>    Output to path",
		"   -k           K&R C: no __STDC__, void is an int",
		"   -o           Do not run optimizer",
		"   -O           Stop after optimizing assembly code",
		"   -p           Add profiling code",
		"   -P           Use special debugging profiler and library",
		"   -r           Stop after assembly (do not link)",
		"   -s           Disable stack checks",
		"   -T[=path]    Use alternate temporary directory",
		"   -q           Quiet mode (write to 'c.errors' instead of screen)",
		"   -V           Show version info",
		"   -w           Waste the compile (do error checking only)",
		"   -z           Debug mode (do not run commands)",
		"   --args=<file> More arguments, read from a file",
		"Linker options:",
		"   -b=<path>    Use an alternate \"cstart\"",
		"   -e<#>        Set edition of output module",
		"   -l=<path>    Link with a library file",
		"   -lg          Link with n9cgfx.l (-W: cgfx.l) (Graphics library)",
		"   -ll          -W: link with lexlib.l     (Lex helper library)",
		"   -ls          -W: link with sys.l            (System library)",
		"   -M           Ask linker for linkage map",
		"   -m<##[K]>    Set memory size for output module",
		"   -n=<name>    Set name of output module",
		"   -S           Ask linker for symbol table",
		"   -t           -W: link with clibt.l (Transcendental math library)",
		"   -x           -W: use current directory for the main library",
		NULL
	};

	for (p = help; *p; ++p)
		puts(*p);

	exit (0);
}
