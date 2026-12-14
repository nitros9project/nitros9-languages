/* chk - the WDK selftest's checker (D130).
 *
 *   chk NAME GOT WANT   PASS if file GOT is byte for byte file WANT
 *   chk -i              start a run: empty the log
 *   chk -t              the total; exit status 1 if anything failed
 *
 * Each check prints "PASS NAME" or "FAIL NAME: why" and adds a line to
 * the log (/dd/DEV/WDK/TEST/R/LOG), which -t counts. selftest builds this
 * program with wcc first and checks that copy against the one the Linux
 * tools made at install, so the checker is itself the first test.
 */
#include <stdio.h>

#define LOG "/dd/DEV/WDK/TEST/R/LOG"

/* at: the byte where the files part, or -1 for none */
static note(name, ok, why, at)
char *name, *why;
int ok;
long at;
{
	FILE *log;

	if (ok)
		printf("PASS %s\n", name);
	else if (at >= 0)
		printf("FAIL %s: %s %u\n", name, why, (unsigned) at);
	else
		printf("FAIL %s: %s\n", name, why);
	if ((log = fopen(LOG, "a")) != NULL) {
		fprintf(log, "%c %s\n", ok ? 'P' : 'F', name);
		fclose(log);
	}
}

static check(name, got, want)
char *name, *got, *want;
{
	FILE *a, *b;
	int ca, cb;
	unsigned at;

	if ((b = fopen(want, "r")) == NULL) {
		note(name, 0, "no expected file", -1L);
		return;
	}
	if ((a = fopen(got, "r")) == NULL) {
		fclose(b);
		note(name, 0, "not made (its messages are in R)", -1L);
		return;
	}
	for (at = 0;; ++at) {
		ca = getc(a);
		cb = getc(b);
		if (ca != cb || ca == EOF)
			break;
	}
	fclose(a);
	fclose(b);
	if (ca == cb)
		note(name, 1, "", -1L);
	else if (ca == EOF)
		note(name, 0, "shorter than expected, at byte", (long) at);
	else if (cb == EOF)
		note(name, 0, "longer than expected, at byte", (long) at);
	else
		note(name, 0, "differs at byte", (long) at);
}

static total()
{
	FILE *log;
	char line[80];
	int pass = 0, fail = 0;

	if ((log = fopen(LOG, "r")) != NULL) {
		while (fgets(line, sizeof line, log) != NULL)
			if (line[0] == 'P')
				++pass;
			else if (line[0] == 'F')
				++fail;
		fclose(log);
	}
	printf("selftest: %d passed, %d failed\n", pass, fail);
	printf(fail || !pass ? "selftest: FAILED\n" : "selftest: ALL PASSED\n");
	return fail || !pass;
}

main(argc, argv)
int argc;
char **argv;
{
	FILE *log;

	if (argc == 2 && argv[1][0] == '-' && argv[1][1] == 'i') {
		if ((log = fopen(LOG, "w")) != NULL)
			fclose(log);
		exit(0);
	}
	if (argc == 2 && argv[1][0] == '-' && argv[1][1] == 't')
		exit(total());
	if (argc != 4) {
		fprintf(stderr, "chk: chk NAME GOT WANT, chk -i or chk -t\n");
		exit(1);
	}
	check(argv[1], argv[2], argv[3]);
	exit(0);
}
