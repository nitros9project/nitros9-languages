/* **************************************************************** *
 * Part7.c - mostly deals with Numbers                              *
 * NOTE:  this part stack-checks   Compile WITHOUT the "-s" opt     *
 *                                                                  *
 * $Id::                                                        $   *
 * **************************************************************** */

#include "rma.h"

static int do_math (
#ifndef _OS9
    int
#endif
);

static int mathtyp (
#ifndef _OS9
    int
#endif
);

static int get_param();
static void e_ilxtRf ();

/* ************************************************************************ *
 * do_long() - This is a new addition to allow for 32-bit numbers           *
 * ************************************************************************ */

int
do_long (ZILCH)
    /* process a 32-bit operand */
{
    if (getNmbr () == 0)
    {
        return 0;
    }

    rmcoderefs ();
    genreflist ();
    return 1;
}

int
proc_int (ZILCH)
    /* process a 16-bit operand */
{
    if (getNmbr () == 0)
    {
        return 0;
    }

    rmcoderefs ();

    if (OptBPtr > d0791)
    {
        genreflist ();
    }
    else
    {
        /* lwasm keeps the low 16 bits of a too-large 16-bit value */

        if ( ! LwasmMode && ((NmbrInt >= 65536) || (NmbrInt < -65536)))
        {
            return badrange ();
        }
    }

    LOC1Msk &= ~RELATIVE;
    return 1;
}

int
proc_byte (ZILCH)
    /* process an 8-bit operand */
{
    if (getNmbr () == 0)
    {
        return 0;
    }

    LOC1Msk |= LOC1BYT;
    rmcoderefs ();

    if (OptBPtr > d0791)
    {
        genreflist ();
    }
    else
    {
        /* lwasm keeps the low 8 bits of a too-large fcb value, but an
         * 8-bit instruction operand is still an error */

        /* A value that came from --defs constants was a link-time value
         * for lwasm, and the linker keeps the low byte of an 8-bit one */

        if ( ! (LwasmMode && (InDataDir || PlUsed)) &&
             ((NmbrInt >= 256) || (NmbrInt < -256)))
        {
            return badrange ();
        }
    }

    LOC1Msk &= ~(LOC1BYT | RELATIVE);
    return 1;
}

/* ******************************************************************** *
 * getNmbr() - Calculates a mathematical string of operations.          *
 *             Recursively parses the line and retrieves the complete   *
 *             string of operations of precedence equal to or higher    *
 *             than the first op.  The value is stored in NmbrInt.      *
 * Returns : 1 on success - 0 on failure or illegal character following *
 * ******************************************************************** */

int
getNmbr (ZILCH)
{
    SkipSpac ();
    OptBPtr = d0791;
    PlUsed = 0;

    if (do_math (1))
    {
        switch (*SrcChar)
        {
            case ' ':
            case '\t':
            case '\0':
            case ',':
            case ')':
            case ']':
                return 1;
        }

        e_report ("bad operator");
    }

    return 0;
}

/* ******************************************************************** *
 * undef_refs() - 1 if every reference from r to OptBPtr is to a symbol *
 *          that is simply undefined: what condundefzero takes as 0     *
 *          (do_ifs, and do_math in a module, D128)                     *
 * ******************************************************************** */

int
#ifndef _OS9
undef_refs (struct ref_ent *r)
#else
undef_refs (r)
     register struct ref_ent *r;
#endif
{
    while ((r < OptBPtr) && r->RAddr && ! (sym_msk (r->RAddr) & RELATIVE))
    {
        ++r;
    }

    return (r == OptBPtr);
}

static void
e_ilxtRf (ZILCH)
{
    IsExtrn = NmbrInt = ilExtRef ();
}

/* ************************************************************************ *
 * do_math() - Performs mathematical operations.                            *
 *             On entry, One number has been retrieved (int NmbrInt).       *
 *             If a math operator is the next character, the next number is *
 *             parsed and the result is stored in NmbrInt.                  *
 *             The process recurses for all operations on the line or until *
 *             a lower precedence operator is encountered.                  *
 * ************************************************************************ */

static int
#ifndef _OS9
do_math (int precedence)
#else
do_math (precedence)
     int precedence;
#endif
{
    struct ref_ent *var1,
                   *_start = OptBPtr;   /* this expression's first ref */
    long frstnum;
    int _oldxtrn,
        _opratr,
        _oplevel;

    if (get_param () == 0)
    {
        return 0;
    }

    while ((_oplevel = mathtyp (*SrcChar)) >= precedence)
    {
        _opratr = (*(SrcChar++));

        if ((_opratr == '<') || (_opratr == '>'))
        {
            ++SrcChar;          /* the second character of << or >> */
        }
        frstnum = NmbrInt;
        var1 = OptBPtr;
        _oldxtrn = IsExtrn;

        if (do_math (_oplevel + 1) == 0)
        {
            return 0;
        }

        IsExtrn |= _oldxtrn;

        /* lwasm mode: ROF can only add or subtract an external symbol.
         * For any other operator on --defs constants, use their values
         * (preload.c); the references on either side are dropped. */

        if (LwasmMode && IsExtrn && (_opratr != '+') && (_opratr != '-'))
        {
            long _l = frstnum, _r = NmbrInt;
            struct ref_ent *_top = OptBPtr;
            int _ok = (var1 == _top) || preload_resolve (var1, &_r);

            if (_ok && ((_start == var1) || preload_resolve (_start, &_l)))
            {
                frstnum = _l;
                NmbrInt = _r;
                IsExtrn = 0;
            }
            else
            {
                OptBPtr = _top;

                /* condundefzero in a module (D128): a value built on
                 * symbols that are simply undefined stays undefined, as
                 * lwasm keeps it symbolic ("X equ (Level-1)*H6309"): its
                 * references stay, so a condition takes it as 0 (do_ifs)
                 * and code still reports the symbol undefined (D62). In
                 * ROF they are externals: still an error. */

                if (PragUndefZero && (PASS1 || UsedModule) &&
                    undef_refs (_start))
                {
                    IsExtrn = 0;
                }
            }
        }

        switch (_opratr)
        {
            case '+':
                NmbrInt += frstnum;
                break;
            case '-':
                NmbrInt = frstnum - NmbrInt;

                while (var1 < OptBPtr)
                {
                    (var1++)->ETyp ^= _HEXDIG;
                }

                break;
            case '*':
                if (IsExtrn)
                {
                    e_ilxtRf ();
                }
                else
                {
                    NmbrInt *= frstnum;
                }

                break;
            case '/':
                if (IsExtrn)
                {
                    e_ilxtRf ();
                }
                else
                {
                    if (NmbrInt == 0)
                    {
                        return zerodiv ();
                    }

                    NmbrInt = frstnum / NmbrInt;
                }

                break;
            case '&':
                if (IsExtrn)
                {
                    e_ilxtRf ();
                }
                else
                {
                    NmbrInt &= frstnum;
                }

                break;
            case '!':
            case '|':           /* lwasm mode only (see mathtyp) */
                if (IsExtrn)
                {
                    e_ilxtRf ();
                }
                else
                {
                    NmbrInt |= frstnum;
                }

                break;

            /* lwasm mode only (see mathtyp) */

            case '^':           /* binary ^ is exclusive or */
            case '%':           /* remainder */
            case '<':           /* << */
            case '>':           /* >> */
                if (IsExtrn)
                {
                    e_ilxtRf ();
                }
                else if (_opratr == '^')
                {
                    NmbrInt ^= frstnum;
                }
                else if (_opratr == '%')
                {
                    if (NmbrInt == 0)
                    {
                        return zerodiv ();
                    }

                    NmbrInt = frstnum % NmbrInt;
                }
                else if (_opratr == '<')
                {
                    NmbrInt = frstnum << NmbrInt;
                }
                else
                {
                    NmbrInt = frstnum >> NmbrInt;
                }

                break;
        }
    }

    return 1;
}

static int
#ifndef _OS9
mathtyp (int tst_char)
#else
mathtyp (tst_char)
     char tst_char;
#endif
{
    /* lwasm mode: lwasm's operators and precedence, lowest first:
     *     | ! ^      or, or, exclusive or
     *     &          and
     *     + -
     *     * / % << >>
     * RMA's own order is different: & and ! bind tighter than * and +,
     * so "A+B&C" is A+(B&C) in RMA but (A+B)&C in lwasm. */

    if (LwasmMode)
    {
        switch (tst_char)
        {
            case '|':
            case '!':
            case '^':
                return 1;
            case '&':
                return 2;
            case '+':
            case '-':
                return 3;
            case '*':
            case '/':
            case '%':
                return 4;
            case '<':
            case '>':
                return (SrcChar[1] == tst_char) ? 4 : 0;
        }

        return 0;
    }

    switch (tst_char)
    {
        case '+':
        case '-':
            return 1;
        case '*':
        case '/':
            return 2;
        case '&':
        case '!':
            return 3;
    }

    return 0;                   /* Default to "no match" */
}

/* ******************************************************************** *
 * get_param() - Retrieves a mathematical parameter from the source     *
 *               buffer.  If a math operator or parentheses is          *
 *               encountered, it recurses into itself until the entire  *
 *               expression is handled.                                 *
 *               It handles math precedence.                            *
 * ******************************************************************** */

static int
get_param (ZILCH)
{
    struct ref_ent *refminus;
    unsigned var3;

    IsExtrn = 0;

    switch (var3 = *(SrcChar++))
    {
        case '+':
            if (!get_param ())
            {
                return 0;
            }

            break;
        case '-':
            refminus = OptBPtr;

            if (!get_param ())
            {
                return 0;
            }

            NmbrInt = -NmbrInt;

            while (refminus < OptBPtr)
            {
                (refminus++)->ETyp ^= NEGMASK;
            }

            break;
        case '^':
            refminus = OptBPtr;

            if (!get_param ())
            {
                return 0;
            }

            if (IsExtrn && LwasmMode && pl_fix (refminus))
            {
                IsExtrn = 0;    /* complement of a --defs constant */
            }

            if (IsExtrn)
            {
                e_ilxtRf ();
            }
            else
            {
                NmbrInt = ~NmbrInt;
            }

            break;
        case '(':
            if (!do_math (1))
            {
                return 0;
            }

            if (*SrcChar == ')')
            {
                ++SrcChar;
                break;
            }
            else
            {
                e_report ("parenthesis missing");
            }

            break;
        case '"':       /* lwasm: "xy is a two-character 16-bit value */
            if ( ! LwasmMode)
            {
                --SrcChar;
                return (NmbrInt = badopnd ());
            }

            if ((SrcChar[0] == '\0') || (SrcChar[1] == '\0'))
            {
                return (NmbrInt = badopnd ());
            }

            NmbrInt = ((SrcChar[0] & 0xff) << 8) | (SrcChar[1] & 0xff);
            SrcChar += 2;

            if (*SrcChar == '"')
            {
                ++SrcChar;      /* optional closing quote */
            }

            break;
        case '~':       /* lwasm: complement (RMA spells it ^) */
            if ( ! LwasmMode)
            {
                --SrcChar;
                return (NmbrInt = badopnd ());
            }

            refminus = OptBPtr;

            if ( ! get_param ())
            {
                return 0;
            }

            if (IsExtrn && pl_fix (refminus))
            {
                IsExtrn = 0;    /* complement of a --defs constant */
            }

            if (IsExtrn)
            {
                e_ilxtRf ();
            }
            else
            {
                NmbrInt = ~NmbrInt;
            }

            break;
        case '.':       /* data counter in a module, else same as '*' */
            NmbrInt = mod_dot ();
            break;
        case '*':
            if (InModule || InTop)
            {
                NmbrInt = *S_Addrs;     /* plain numbers, no relocation */
            }
            else if (S_Addrs == 0)
            {
                if (CurntOrg == 0)
                {
                    return (NmbrInt = e_report ("undefined org"));
                }
                else
                {
                    NmbrInt = *CurntOrg;
                }
            }
            else
            {
                NmbrInt = *(int *) S_Addrs;

                /* Add a ref to the reflist */

                OptBPtr->ETyp = WhereLoc;
                /*(OptBPtr++)->RAddr = CurLclRef;*/
                OptBPtr->RAddr = CurLclRef;
                OptBPtr++;
                IsExtrn = 1;
            }

            if (LwasmMode)
            {
                NmbrInt -= DatOff;  /* the line's start, not this value's (D129) */
            }

            break;
        case '\'':
            if ((NmbrInt = *(SrcChar++)) == '\0')
            {
                --SrcChar;
                return 0;
            }

            if (*SrcChar == '\'')
            {
                ++SrcChar;      /* lwasm allows a closing quote: 'A' (in */
            }                   /* RMA mode too: CMOC's asm, step 34) */

            break;
        default:
            --SrcChar;

            if (!_getnum ())
            {
                if (MovLbl (d0587) == 0)
                {
                    return (NmbrInt = badopnd ());
                }

                lblnumeric ();
            }

            break;
    }

    return 1;                   /* Success */
}

/* **************************************************************** *
 * _getnum () - Reads in number from input buffer up to the end     *
 *          of the numeric string, and stores it in NmbrInt.        *
 *          If first char is "%", base is binary,                   *
 *                           "$", base is hex                       *
 *                         digit, base is 10                        *
 * Returns : number of digits in string                             *
 * **************************************************************** */

int
_getnum (ZILCH)
{
    int base,
      _lgth,
      _digit;
    unsigned small, lim;
    char CTyp;

    _lgth = base = 0;
    CTyp = 8;

    switch (_digit = *SrcChar)
    {
        case '%':
            _digit = *(++SrcChar);
            base = 2;
            lim = 32767;        /* (65535 - (base - 1)) / base */
            CTyp = 0x10;
            break;
        case '$':
            _digit = *(++SrcChar);
            base = 16;
            lim = 4095;
            CTyp = 0x20;
            break;
        default:
            if ((_digit == '0') &&    /* RMA mode too: CMOC's asm (D90) */
                ((SrcChar[1] == 'x') || (SrcChar[1] == 'X')) &&
                (rmactype[(int) SrcChar[2]] & 0x20))
            {
                SrcChar += 2;           /* lwasm: 0x hex */
                _digit = *SrcChar;
                base = 16;
                lim = 4095;
                CTyp = 0x20;
            }
            else if (isdigit (_digit))
            {
                base = 10;
                lim = 6552;
            }
    }

    if (base == 0)
    {
        return 0;
    }

    /* The digits go into an unsigned int while the next one can't take
     * it past 16 bits, and into NmbrInt (a long on the 6809) from the
     * first that could: the same value, but most numbers (2,s, #1) never
     * need the long multiply, a library call per digit (step 27) */

    small = 0;
    NmbrInt = 0;

    while ( rmactype[_digit = (islower (_digit) ? _toupper (_digit) :
                                                  _digit)] & CTyp)
    {
        _digit -= (_digit < 'A') ? '0' : ('A' - 10);

        if (_lgth >= 0)
        {
            if (small <= lim)
            {
                small = (small * base) + _digit;
                ++_lgth;
                _digit = *(++SrcChar);
                continue;
            }

            NmbrInt = small;
            _lgth = -_lgth;     /* from here on in NmbrInt */
        }

        NmbrInt = (NmbrInt * base) + _digit;
        --_lgth;
        _digit = *(++SrcChar);
    }

    if (_lgth >= 0)
    {
        NmbrInt = small;
        return _lgth;
    }

    return -_lgth;
}
