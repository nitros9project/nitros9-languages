/* ******************************************************************** *
 * modjoin - join OS-9 modules into one module                         *
 *                                                                      *
 *   modjoin [-t=offset] output input...                                *
 *                                                                      *
 * The inputs, each an OS-9 module, are joined in order into one file. *
 * The first input's header then describes the whole: its size field   *
 * gets the total size; with -t= (decimal or $hex) the word at offset  *
 * gets the start of the second input, the word after it the third's, *
 * and so on; the header parity byte is made again, and the last three *
 * bytes become the CRC of everything before them.                     *
 *                                                                      *
 * This is the step NitrOS9's Basic09 builds do in Python               *
 * (build-modular-basic09.py, -t=$0F): six modules, assembled apart,    *
 * become one Basic09 whose first part finds the others by the table.  *
 * devsys step 30 (D129) does it on the F256 with this.                 *
 * ******************************************************************** */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MAXIN   16
#define HDR     64              /* header bytes held: the table's end */
#define BUF     512

static unsigned char Hdr[HDR];
static unsigned char Buf[BUF];
static unsigned char Crc[3];
static long Start[MAXIN];

/* The OS-9 module CRC (F$CRC), one byte at a time */

static void
crc (p, n)
    register unsigned char *p;
    int n;
{
    register unsigned char a;

    while (n-- > 0)
    {
        a = *p++ ^ Crc[0];
        Crc[0] = Crc[1];
        Crc[1] = Crc[2] ^ (a >> 7) ^ (a >> 2);
        Crc[2] = (a << 1) ^ (a << 6);
        a ^= a << 1;
        a ^= a << 2;
        a ^= a << 4;

        if (a & 0x80)
        {
            Crc[0] ^= 0x80;
            Crc[2] ^= 0x21;
        }
    }
}

static void
fail (msg, name)
    char *msg, *name;
{
    fprintf (stderr, "modjoin: %s%s\n", msg, name);
    exit (1);
}

/* Write n bytes, the CRC taken over them */

static void
put (out, p, n)
    FILE *out;
    unsigned char *p;
    int n;
{
    crc (p, n);

    if ((n > 0) && (fwrite (p, n, 1, out) != 1))
    {
        fail ("can't write the output", "");
    }
}

static int
number (s)
    register char *s;
{
    register int v = 0, base = 10, d;

    if (*s == '$')
    {
        base = 16;
        ++s;
    }

    for (; *s; ++s)
    {
        d = (*s >= '0' && *s <= '9') ? *s - '0' :
            (*s >= 'a' && *s <= 'f') ? *s - 'a' + 10 :
            (*s >= 'A' && *s <= 'F') ? *s - 'A' + 10 : 99;

        if (d >= base)
        {
            fail ("bad number: ", s);
        }

        v = v * base + d;
    }

    return v;
}

int
main (argc, argv)
    int argc;
    char **argv;
{
    FILE *in, *out;
    long total = 0, left;
    int table = -1, nin, i, n, x;

    ++argv;
    --argc;

    if ((argc > 0) && (strncmp (*argv, "-t=", 3) == 0))
    {
        table = number (*argv + 3);
        ++argv;
        --argc;
    }

    nin = argc - 1;

    if ((nin < 1) || (nin > MAXIN) || (**argv == '-'))
    {
        fprintf (stderr, "usage: modjoin [-t=offset] output input...\n");
        exit (1);
    }

    /* where each part starts, and the total */

    for (i = 0; i < nin; ++i)
    {
        if ( ! (in = fopen (argv[i + 1], "r")))
        {
            fail ("can't open ", argv[i + 1]);
        }

        Start[i] = total;
        fseek (in, 0L, 2);
        total += ftell (in);
        fclose (in);
    }

    if ((total > 0xffffL) || (total < HDR + 3) || (table + 2 * (nin - 1) > HDR))
    {
        fail ("the joined module's size doesn't fit", "");
    }

    if ( ! (out = fopen (argv[0], "w")))
    {
        fail ("can't create ", argv[0]);
    }

    Crc[0] = Crc[1] = Crc[2] = 0xff;
    left = total - 3;           /* the bytes the CRC covers */

    for (i = 0; i < nin; ++i)
    {
        in = fopen (argv[i + 1], "r");

        if (i == 0)
        {
            /* the first part's header: size, table, parity */

            if ((fread (Hdr, HDR, 1, in) != 1) || (Hdr[0] != 0x87) || (Hdr[1] != 0xcd))
            {
                fail ("not an OS-9 module: ", argv[1]);
            }

            Hdr[2] = total >> 8;
            Hdr[3] = total;

            for (n = 1; (table >= 0) && (n < nin); ++n)
            {
                Hdr[table + 2 * (n - 1)] = Start[n] >> 8;
                Hdr[table + 2 * (n - 1) + 1] = Start[n];
            }

            for (x = n = 0; n < 8; ++n)
            {
                x ^= Hdr[n];
            }

            Hdr[8] = ~x;        /* the first nine bytes XOR to $FF */
            put (out, Hdr, HDR);
            left -= HDR;
        }

        while ((left > 0) && ((n = fread (Buf, 1, BUF, in)) > 0))
        {
            if (n > left)
            {
                n = (int) left;
            }

            put (out, Buf, n);
            left -= n;
        }

        fclose (in);
    }

    Crc[0] = ~Crc[0];
    Crc[1] = ~Crc[1];
    Crc[2] = ~Crc[2];

    if ((left != 0) || (fwrite (Crc, 3, 1, out) != 1) || fclose (out))
    {
        fail ("can't write ", argv[0]);
    }

    return 0;
}
