/* fltio.c - ftoa and atoff for wcc's CMOC mode (devsys, step 34, D94).
 *
 * nitros9-c-libs' printf (pffloat) and atof call these; CMOC's own float
 * library has them. Here they rest on the MC6839 code (FPO9) through
 * flt.a: fpbcd converts a float to a 26-byte BCD string, fpdec back. The
 * string: byte 0 the exponent's sign (15 negative), 1-4 its four
 * digits, 5 the fraction's sign, 6-24 the fraction's 19 digits right
 * justified, 25 the digits after the point (0 here). ftoa asks for
 * all 19, as CMOC's own does, and rounds to its 6. Built with wcc68 -m. */

void fpbcd(float *f, char *bcd, int k);
void fpdec(char *bcd, float *f);

/* f in CMOC's ftoa's form (what nitros9-c-libs' tests expect): rounded
 * to 6 significant digits, trailing zeros dropped, no 0 before the point
 * (".125", "18.44", "1234.5"); below .01 or above 8 integer digits as
 * "1.2345E+09"; "0"; and "nan", "inf", "-inf", as pffloat looks for
 * them. out has room for 38 characters */
char *
ftoa(char *out, float f)
{
    char b[26];
    char *d = b + 6;                /* the 19 fraction digits */
    unsigned char *u = (unsigned char *) &f;
    char *p = out;
    int e, i, first, last, point, n;

    if ((u[0] & 0x7f) == 0x7f && (u[1] & 0x80)) {      /* exponent all 1s */
        if ((u[1] & 0x7f) | u[2] | u[3]) {
            out[0] = 'n'; out[1] = 'a'; out[2] = 'n'; out[3] = 0;
            return out;
        }
        if (u[0] & 0x80) *p++ = '-';
        p[0] = 'i'; p[1] = 'n'; p[2] = 'f'; p[3] = 0;
        return out;
    }
    fpbcd(&f, b, 19);
    for (first = 0; first < 19 && d[first] == 0; ++first)
        ;
    if (first == 19) {
        out[0] = '0';
        out[1] = 0;
        return out;
    }
    e = ((b[1] * 10 + b[2]) * 10 + b[3]) * 10 + b[4];
    if (b[0]) e = -e;
    /* 6 significant digits, half up */
    if ((n = first + 6) < 19) {
        i = d[n] >= 5;
        for (; n < 19; ++n)
            d[n] = 0;
        for (n = first + 5; i && n >= first; --n) {
            if (++d[n] <= 9)
                i = 0;
            else
                d[n] = 0;
        }
        if (i) {                    /* 999999.5 -> 1000000 */
            d[--first] = 1;
            if (first < 0) {        /* no room before: one place right */
                for (n = 18; n > 0; --n)
                    d[n] = d[n - 1];
                d[0] = 1;
                first = 0;
                ++e;
            }
        }
    }
    for (last = 18; d[last] == 0; --last)
        ;
    point = 18 - b[25] + e;         /* the point goes after d[point] */
    if (b[5]) *p++ = '-';
    if (first - point >= 3 || point - first > 7) {
        *p++ = '0' + d[first];
        if (last > first) {
            *p++ = '.';
            for (i = first + 1; i <= last; ++i)
                *p++ = '0' + d[i];
        }
        e = point - first;
        if (e) {
            *p++ = 'E';
            if (e < 0) {
                *p++ = '-';
                e = -e;
            } else
                *p++ = '+';
            if (e >= 100) *p++ = '0' + e / 100;
            *p++ = '0' + e / 10 % 10;
            *p++ = '0' + e % 10;
        }
    } else if (point < first) {
        *p++ = '.';
        for (i = point + 1; i < first; ++i)
            *p++ = '0';
        for (; i <= last; ++i)
            *p++ = '0' + d[i];
    } else {
        for (i = first; i <= point && i <= 18; ++i)
            *p++ = '0' + d[i];
        for (; i <= point; ++i)
            *p++ = '0';
        if (last > point) {
            *p++ = '.';
            for (i = point + 1; i <= last; ++i)
                *p++ = '0' + d[i];
        }
    }
    *p = 0;
    return out;
}

/* the number at the start of s: blanks, a sign, digits with a point,
 * an exponent; up to 19 significant digits count */
float
atoff(const char *s)
{
    char b[26], d[19];
    int n = 0, point = 0, frac = 0, drop = 0, ex = 0, esign = 0, i;
    float f;

    for (i = 0; i < 26; ++i)
        b[i] = 0;
    while (*s == ' ' || *s == '\t')
        ++s;
    if (*s == '-') {
        b[5] = 15;
        ++s;
    } else if (*s == '+')
        ++s;
    for (;; ++s) {
        if (*s >= '0' && *s <= '9') {
            if (n == 0 && *s == '0') {
                if (point) ++frac;
            } else if (n < 19) {
                d[n++] = *s - '0';
                if (point) ++frac;
            } else if (!point)
                ++drop;
        } else if (*s == '.' && !point)
            point = 1;
        else
            break;
    }
    if (*s == 'e' || *s == 'E') {
        ++s;
        if (*s == '-') {
            esign = 1;
            ++s;
        } else if (*s == '+')
            ++s;
        while (*s >= '0' && *s <= '9') {
            if (ex < 1000) ex = ex * 10 + *s - '0';
            ++s;
        }
        if (esign) ex = -ex;
    }
    if (n == 0) {
        f = 0;
        return f;
    }
    ex += drop - frac;
    if (ex < 0) {
        b[0] = 15;
        ex = -ex;
    }
    if (ex > 9999) ex = 9999;
    b[4] = ex % 10;
    b[3] = ex / 10 % 10;
    b[2] = ex / 100 % 10;
    b[1] = ex / 1000;
    for (i = 0; i < n; ++i)
        b[25 - n + i] = d[i];
    fpdec(b, &f);
    return f;
}
