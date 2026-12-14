/* ******************************************************** *
 * Part3.c                                                  *
 *                                                          *
 * $Id::                                                $   *
 * ******************************************************** */

#include "rma.h"

int is_pass1 (ZILCH);
static int brnch8 (ZILCH);
int auto_brnch ();

static int poprnd (
#ifndef _OS9
    int
#endif
);

#ifdef COCO
#   define strchr(a, b) index(a, b)
#endif

#ifdef COCO
/* auto_brnch (op): the C below, on the 6809 (D128): DCC's code was 211
 * bytes, most of what the pragma cost, and was must stay within 48,384
 * bytes (D37). op is the argument at 4,s; its high byte then holds what
 * the 8-bit form saves (0x41 or 0x42, sizing.c). No operand here ends in
 * ",y": wco68 -2 would make it an extended address */
#asm
_auto_brnch: pshs u
 ldd 4,s op in B
 lda #$41 bra and bsr save a byte at 8 bits
 cmpb #$16 lbra is bra
 bne ab1
 ldb #$20
ab1 cmpb #$17 lbsr is bsr
 bne ab2
 ldb #$8D
ab2 cmpb #$20
 beq ab3
 cmpb #$8D
 beq ab3
 inca the others two
ab3 std 4,s save, op
 lbsr _SkipSpac
 ldu <_SrcChar
 ldd ,u the first two characters
 cmpa #$3C less than
 beq ab4
 cmpa #$3E greater than
 bne ab6
ab4 cmpb #$20 forced unless a blank or the end follows
 ble ab6
 leax 1,u
 stx <_SrcChar
 suba #$3E 0 to force the long form
 tfr a,b
 bra ab9
ab6 tst >_SzTrial
 beq ab7
 lbsr _getNmbr the target, for the record
 stu <_SrcChar
ab7 ldb 4,s
 clra
 pshs d
 ldb #2
 pshs d
 ldd <_NmbrInt+2
 pshs d
 lbsr _sz_pcr
 leas 6,s
ab9 ldx #_MLCod+1
 stx <_CmdCod
 lda 5,s
 sta ,x opcode
 clr -1,x no prebyte
 tstb
 beq ab10
 puls u
 lbra _brnch8
ab10 ldb #3
 clr <_NumBytes
 stb <_NumBytes+1
 ldb #$16 lbra
 suba #$20
 beq ab11
 incb lbsr
 cmpa #$6D
 beq ab11
 inc <_NumBytes+1 lbcc: prebyte 10
 ldb #$10
 stb ,-x
 stx <_CmdCod
 bra ab12
ab11 stb ,x
ab12 puls u
 lbra _brnch_size
#endasm
#else
/* ******************************************************************** *
 * auto_brnch() - lwasm's "pragma autobranchlength" (D128): bra and     *
 *          lbra, bcc and lbcc alike take the 8-bit form when the       *
 *          target is in range and the 16-bit form when not, sized as   *
 *          ",pcr" offsets are (sizing.c: the trial assembles them      *
 *          long); "<" or ">" before the operand forces one (insn_rel.c *
 *          in lwtools). op: the opcode of the 8-bit form, or lbra's or *
 *          lbsr's.                                                     *
 * ******************************************************************** */

int
#ifndef _OS9
auto_brnch (int op)
#else
auto_brnch (op)
     int op;
#endif
{
    register char *p;
    int shrt;

    op &= 0xff;                 /* bsr's $8D from a signed char */

    if (op == 0x16)             /* lbra, lbsr */
    {
        op = 0x20;
    }
    else if (op == 0x17)
    {
        op = 0x8d;
    }

    SkipSpac ();
    p = SrcChar;

    if (((*p == '<') || (*p == '>')) && (p[1] > ' '))
    {
        shrt = (*(SrcChar++) == '<');
    }
    else
    {
        if (SzTrial)            /* the target, for the record */
        {
            getNmbr ();
            SrcChar = p;
        }

        /* bra and bsr save a byte at 8 bits, the others two */

        shrt = sz_pcr ((int) NmbrInt, 2,
                       ((op == 0x20) || (op == 0x8d)) ? 0x41 : 0x42);
    }

    MLCod.prebyte = 0;
    CmdCod = &MLCod.opcode;
    MLCod.opcode = op;

    if (shrt)
    {
        return brnch8 ();
    }

    NumBytes = 3;

    if (op == 0x20)
    {
        MLCod.opcode = 0x16;
    }
    else if (op == 0x8d)
    {
        MLCod.opcode = 0x17;
    }
    else
    {
        MLCod.prebyte = 0x10;
        CmdCod = &MLCod.prebyte;
        ++NumBytes;
    }

    return brnch_size ();
}
#endif

int
l_brnch (ZILCH)

    /* lbra & lbsr */
{
    if (PragAutoBr)
    {
        return auto_brnch (MLCod.opcode);
    }

    NumBytes = 3;
    return (brnch_size ());
}

int
do_aim (ZILCH)
    /* aim, oim, tim, eim  */
{

    AIMFlg = 1;

    if (cc_stuff ())
    {                           /* first, get memory byte */
        if (*SrcChar == ',')
        {
            ++SrcChar;
            ++opr_ptr; /* Bump union ptr by one byte */
            /* to allow for extra byte    */
            return bit_stuf ();
        }
    }
    return 0;
}

int
do_band (ZILCH)
{
    char bitpchr,
      namhold[SYMLEN],
     *sr_tmp;
    unsigned bitpos;
    int count;
    char *boff = "01234567CVZNIHFE";

    NumBytes = 4;

    switch (getreg (0))
    {
        case 0x08:             /* accA */
            opr_ptr[0] |= 0x40;
            break;
        case 0x09:             /* accB */
            opr_ptr[0] |= 0x80;
            break;
        case 0x0a:             /* CC   */
            break;              /* default */
        default:
            return bd_rgnam ();
    }

    if (*SrcChar == '.')
    {
        bitpchr = *(++SrcChar);

        if (islower ( (int)bitpchr) )
        {
            bitpchr = _toupper (bitpchr);
        }

        if ( (bitpos = (int) (INTP) strchr (boff, bitpchr)) )
        {
            ++SrcChar;
            bitpos -= (int) (INTP) boff;   /* make bitpos offset into string */

            if ( ((opr_ptr[0]) && (bitpos < 8)) || ! (opr_ptr[0]) )
            {
                if (bitpos > 7)
                {
                    bitpos -= 8;
                }

                opr_ptr[0] |= bitpos;

                if (*SrcChar == ',')
                {
                    ++SrcChar;

                    if (*SrcChar == '<')
                    {
                        ++SrcChar;
                    }

                    count = 0;

                    while ( (count < SYMLEN - 1) && (namhold[count] = *(SrcChar++)) &&
                            (namhold[count] != '.')                          )
                    {
                        ++count;
                    }

                    namhold[count] = '\0';
                    sr_tmp = --SrcChar; /* Tmp save SrcChar */
                    SrcChar = namhold;

                    if (getNmbr () == 0)
                    {
                        SrcChar = sr_tmp;
                        return (e_report ("bad number for band operation"));
                    }

                    SrcChar = sr_tmp;

                    if ((NmbrInt > -256) && (IndxVal < 256))
                    {
                        IndxVal = NmbrInt;
                        rmcoderefs ();
                        genreflist ();
                        opr_ptr[1] = IndxVal;

                        if (*SrcChar == '.')
                        {
                            ++SrcChar;

                            if ( (bitpos = (int) (INTP) strchr (boff, *SrcChar)) )
                            {
                                ++SrcChar;
                                bitpos -= (int) (INTP) boff;

                                if (bitpos < 8)
                                {
                                    opr_ptr[0] |= (bitpos << 3);
                                    return 1;
                                }
                            }
                        }
                    }
                }
            }
        }
    }

    return ilAdrMod ();
}

int
cc_stuff (ZILCH)
    /* orcc, andcc, & cwai */
{
    NumBytes = 2;

    if (immediat ())
    {
        LOC1Msk |= LOC1BYT;
        proc_byte ();
        opr_ptr[0] = NmbrInt;
        return 1;
    }

    return (ilAdrMod ());
}

int
q_immed (ZILCH)
    /* does q register (needed for long usage on immediate mode */
{
    if (immediat ())
    {
        NumBytes += 4;
        do_long ();
#ifdef COCO
        opr_ptr->q_long = NmbrInt;
#else
        storInt (opr_ptr, (NmbrInt >> 16) & 0xffff);   /* save 16 MSB */
        storInt (&(opr_ptr[2]), NmbrInt & 0xffff);     /* and 16 LSB */
#endif
        return (not_immed ());
    }
    else
    {
        MLCod.prebyte = 0x10;   /* all other modes require MLCod.prebytee */
        CmdCod = &MLCod.prebyte;
        ++NumBytes;
        MLCod.opcode = 0xcc;    /* Opcode is also different */
        return (regofst ());
    }
}

int
do_md (ZILCH)
{
    if ( ! immediat ())
    {
        return 0;
    }

    ++NumBytes;
    proc_byte ();
    opr_ptr[0] = NmbrInt;
    return 1;
}

int
int_stuf (ZILCH)
    /* add's etc for 16-bit stuff */
{
    if (immediat ())
    {
        NumBytes += 2;
        proc_int ();
#ifdef COCO
        opr_ptr->C_Int[0] = NmbrInt;
#else
        storInt (opr_ptr, NmbrInt);
#endif
        return (not_immed ());
    }
    else
    {
        return (regofst ());
    }
}

         /* add, sub, cmp, ld */
         /* for special cases that include "E" & "F" regs
            if "E" or "F" not found, falls through to chr_stuf() */

int
chr_ef (ZILCH)
    /* 8-bit processes */
{
    int lngreg = 0;

    switch (*CmdNamEnd)
    {
        case 'e':
            *(--CmdCod) = 0x11;
            ++NumBytes;
            break;
        case 'f':
            *(--CmdCod) = 0x11;
            ++NumBytes;
            MLCod.opcode |= 0x40;
            break;
        default:
            return (chr_stuf ());       /* then check for standard regs */
    }

    return poprnd (lngreg);
}

         /* sbc,and, bit, st, eor, adc, etc */
int
chr_stuf (ZILCH)
    /* 8-bit processes */
{
    int lngreg = 0;

    switch (*CmdNamEnd)
    {
        case 'd':
            *(--CmdCod) = 0x10;
            ++NumBytes;
            lngreg = 1;
            break;
        case 'b':
            MLCod.opcode |= 0x40;
            break;
        case 'a':
            break;
        default:
            return (bd_rgnam ());
    }

    return poprnd (lngreg);
}

/* ******************************************************************** *
 * poprand() - Process the operand ref_ent                              *
 * ******************************************************************** */

static int
#ifndef _OS9
poprnd (int notbyte)
#else
poprnd (notbyte)
     int notbyte;
#endif
{
    if (immediat ())
    {
        ++NumBytes;

        if (notbyte)
        {
            ++NumBytes;
            proc_int ();
#ifdef COCO
            opr_ptr->C_Int[0] = NmbrInt;
#else
            storInt (opr_ptr, NmbrInt);
#endif
        }
        else    /* Single byte */
        {
            LOC1Msk |= LOC1BYT;
            proc_byte ();
            opr_ptr[0] = NmbrInt;
        }

        return (not_immed ());
    }
    else
    {
        return (regofst ());
    }
}

int
do_divd (ZILCH)
{
    return poprnd (0);
}

int
bit_stuf (ZILCH)
{
    if (  (MLCod.opcode != 1)           &&
        ! AIMFlg && (MLCod.opcode != 5) &&
          (MLCod.opcode != 0x0b)        &&
          (MLCod.opcode != 0x0e)        &&
          *CmdNamEnd                       )
    {
        switch (*CmdNamEnd)
        {
            case 'w':
                /* If not neg, asr, lsl, asl */
                if ( MLCod.opcode        &&
                     (MLCod.opcode != 7) &&
                     (MLCod.opcode != 8)    )
                {
                    MLCod.opcode |= 0x50;
                    *(--CmdCod) = 0x10;
                    ++NumBytes;
                }

                break;
            case 'd':
                MLCod.opcode |= 0x40;
                *(--CmdCod) = 0x10;
                ++NumBytes;
                break;
            case 'a':
                MLCod.opcode |= '\x40';
                break;
            case 'b':
                MLCod.opcode |= '\x50';
                break;
            case 'e':
            case 'f':
                if ((MLCod.opcode == 3) || (MLCod.opcode >= 0x0a))
                {
                    MLCod.opcode |= ((*CmdNamEnd == 'e') ? 0x40 : 0x50);
                    *(--CmdCod) = 0x11;
                    ++NumBytes;
                    break;
                }
            default:
                return (bd_rgnam ());
        }

        return 1;
    }

    if (regofst ())
    {
        if (MLCod.opcode & 0xe0)
        {
            MLCod.opcode |= 0x40;
        }

        return 1;
    }

    return 0;
}

int
no_opcod (ZILCH)
    /* No opcode, just a null subroutine */
{
    return 1;
}

int
lea_s (ZILCH)
    /* leax, leas, etc. */
{
    if (regofst ())
    {
        return 1;
    }
    else
    {
        return (ilAdrMod ());
    }
}

int
do_tfm (ZILCH)
{
    int rg0,
      rg1;
    char nxtc;
    int sgn0,
      sgn1;

    sgn0 = sgn1 = 0;
    NumBytes += 1;

    if (((rg0 = getreg (0)) >= 0x100) && (rg0 <= 0x104) &&
        (((nxtc = *SrcChar) == ',') || (nxtc == '+') || (nxtc == '-')))
    {
        if (nxtc != ',')
        {
            ++SrcChar;
            if (nxtc == '+')
            {
                ++sgn0;
            }
            else
            {
                --sgn0;
            }
            if (*SrcChar != ',')
            {
                return bdrglist ();
            }
        }
        
        ++SrcChar;
        
        if (((rg1 = getreg (0)) >= 0x100) && (rg1 <= 0x104))
        {
            if (((nxtc = *SrcChar) == '+') || (nxtc == '-'))
            {
                ++SrcChar;
                if (nxtc == '+')
                {
                    ++sgn1;
                }
                else
                {
                    --sgn1;
                }
            }
            
            if (sgn0 || sgn1)
            {
                if ((sgn0 > 0) && (sgn1 > 0))
                {
                    MLCod.opcode = 0x38;
                }
                else
                {
                    if ((sgn0 < 0) && (sgn1 < 0))
                    {
                        MLCod.opcode = 0x39;
                    }
                    else
                    {
                        if ((sgn0 > 0) && (sgn1 == 0))
                        {
                            MLCod.opcode = 0x3a;
                        }
                        else
                        {
                            if ((sgn0 == 0) && (sgn1 > 0))
                            {
                                MLCod.opcode = 0x3b;
                            }
                            else
                            {
                                return bdrglist ();
                            }
                        }
                    }
                }
            }

            opr_ptr[0] = (rg0 << 4 | rg1);
            return 1;
        }
    }

    return bdrglist ();
}

int
tfr_exg (ZILCH)
{
    int rg0,
        rg1;

    NumBytes = 2;
    
    if ( (rg0 = getreg (0)) && (*SrcChar == ',') )
    {
        ++SrcChar;

        if ( (rg1 = getreg (0)) )
        {
            /* the zero register goes with either size (lwasm) */

            if ((((rg0 ^ rg1) & 8) == 0) || (rg0 == 0x0c) || (rg1 == 0x0c))
            {
                opr_ptr[0] = (rg0 << 4 | rg1);
                return 1;
            }
            else
            {
                return (e_report ("register size mismatch"));
            }
        }
    }

    return bdrglist ();
}

int
do_addr (ZILCH)
{
    int rg0,
      rg1;

    NumBytes = 3;  /* Orig code ws 2 - did we do this for 6309 ? */
    
    if ((rg0 = getreg (0)) && (*SrcChar == ','))
    {
        ++SrcChar;
    
        if ( (rg1 = getreg (0)) )
        {
            if (rg1 != 0x0a)
            {
                opr_ptr[0] = (rg0 << 4 | rg1);
                return 1;
            }
            else
            {
                return (e_report ("storing to CCR"));
            }
        }
    }

    return bdrglist ();
}

int
stk_stuf (ZILCH)
    /* Psh.. pul.. on/off stacks */
{
    int var2;

    NumBytes = 2;
    SkipSpac ();
    
    while ((var2 = getreg (1)))
    {
        opr_ptr[0] |= var2;
    
        if (*SrcChar != ',')
        {
            return 1;
        }

        ++SrcChar;
    }

    return (bdrglist ());
}

/* ******************************************************************** *
 * lb_() - All lb's except "lbra" and "lbsr"                            *
 * ******************************************************************** */

int
lb_ (ZILCH)
    /* Long branches */
{
    NumBytes = 4;

    if ( (Cod_Ent = FindCmd (&(LabelName[1]), S_branch, SBsr_End)) )
    {
        MLCod.opcode = Cod_Ent->op_cod;

        if (PragAutoBr)
        {
            return auto_brnch (MLCod.opcode);
        }

        return (brnch_size ());               /* in part4.c */
    }
    else
    {
        return (e_report ("bad mnemonic"));
    }
}

/* ******************************************************** *
 * do_brnch() - Handles short branches                      *
 * ******************************************************** */

int
do_brnch (ZILCH)
{
    if (PragAutoBr)
    {
        return auto_brnch (MLCod.opcode);
    }

    return brnch8 ();
}

static int
brnch8 (ZILCH)
{
    int _jmpsize;

    NumBytes = 2;

    if (getNmbr ())
    {
        if (Pass2)
        {
            _jmpsize = (int)NmbrInt - (unsigned) PC_BASE - 2;
            LOC1Msk |= RELATIVE | LOC1BYT;
            rmcoderefs ();

            if (d0791 == OptBPtr)
            {
                if ((_jmpsize > 127) || (_jmpsize < -128))
                {
                    _jmpsize = -2;
                    e_report ("branch out of range");
                }
            }
            else
            {
                genreflist ();
            }

#ifdef COCO
            MLCod.opers.shrtlng.f_byt = _jmpsize;   /* was MLCod.shrtlng: the prebyte */
#else
            opr_ptr[0] = _jmpsize;
#endif
        }

        return 1;
    }

    return 0;
}

/* equset(): handles fcc's, fcb's , etc */

int
equset (ZILCH)
{
    NumBytes = 0;
    return ( (*CnstTbl[(int)(MLCod.opcode)]) () );
}

int
asm_dirct (ZILCH)
    /* setdp, org, etc */
{
    NumBytes = 0;
    return ( (*d03b6[(int)(MLCod.opcode)]) () );
}

/* ************************************************************ *
 * do_ifs() - Handles if statememts.                            *
 * ************************************************************ */

int
do_ifs (ZILCH)
{
    int _istrue = 1,    /* an expression error counts as true, as in RMA */
        _ok = 1;

    NumBytes = 0;
    ++_If_Dpth;

    if ((_if_tbl[(int)(MLCod.opcode)] != is_pass1) &&
        (_if_tbl[(int)(MLCod.opcode)] != is_def) &&
        (_if_tbl[(int)(MLCod.opcode)] != is_ndef))
    {
        if (getNmbr () == 0)
        {
            _ok = 0;
        }
        /* No --defs values here: lwasm can't know link-time values
         * while assembling, so an undefined symbol in a condition is 0
         * (condundefzero). Using them skipped os9.d entirely: its guard
         * "IFNE OS9.D-1" saw the defs library's OS9.D = 1. */

        else if (d0791 != OptBPtr)
        {
            /* condundefzero: symbols that are simply undefined count as
             * 0 (getNmbr already used 0 for them). References to
             * relocatable or external symbols are still an error. */

            if ( ! (PragUndefZero && undef_refs (d0791)))
            {
                ilExtRef ();
                _ok = 0;
            }
            else
            {
                OptBPtr = d0791;
            }
        }
    }

    if (_ok)
    {
        _istrue = ((*_if_tbl[(int)(MLCod.opcode)]) () != 0);
    }

    /* lwasm decides a conditional once, as it first reads the line, with
     * what is known at that point; values are worked out later. So in
     * lwasm mode pass 2 replays pass 1's decisions instead of deciding
     * again with pass 1's final symbol values. Otherwise an include guard
     * ("ifne OS9.D-1 / OS9.D set 1") true in pass 1 is false in pass 2. */

    if (LwasmMode)
    {
        _istrue = cond_log (_istrue);
    }

    if ( ! _istrue)
    {
        ++FalseIf;     /* Inc FalseIf on FALSE */
    }

    if (_ok)            /* as RMA: an error line stays in the listing */
    {
        doList &= (C_Flg > 0);
    }

    return _ok;
}

int
ilExtRef (ZILCH)
{
    return (e_report ("illegal external reference"));
}

/* ******************************************** *
 * do_endc() - Handle "endc" or "else"          *
 *         "endc": reduce _If_Dpth and FalseIf  *
 *         "else": invert case of FalseIf       *
 *                                              *
 *         Sets doList to proper state          *
 * ******************************************** */

int
do_endc (ZILCH)
{
    NumBytes = 0;

    if (_If_Dpth)
    {
        if (MLCod.opcode == 0)  /* "endc" */
        {
            --_If_Dpth;

            if (FalseIf)
            {
                --FalseIf;
            }
        }
        else        /* then it's "else" */
        {
            (FalseIf) ? --FalseIf : ++FalseIf;  /* Invert FalseIf */
        }

        doList &= (C_Flg > 0);
        return 1;
    }

    return (e_report ("conditional nesting error"));
}

int
_psect (ZILCH)
{
    if (UsedModule)
    {
        return mixed ();
    }

    SawPsect = 1;
    codsetup ();    /* Set up now to allow reading of real commands */
    do_psect ();
    CodeSize = 0;
    I_dpd = U_dpd = I_data = U_data = 0;
    return 1;
}

/* ************************************************************ *
 * codsetup() - Sets up for code data within a psect            *
 * ************************************************************ */

int
codsetup (ZILCH)
{
    NumBytes = 0;
    CodTbBgn = S_realcmds;
    CodTbEnd = SLbrEnd;
    jmp_ptr = codtabl;
    CurLclRef = LRefs_Code;
    TypeBasic = CODENT;
    DLocField = RELATIVE | CODLOC | DIRENT; /* DIRENT is CONENT?? */
    TmpLocMsk = CODLOC;
    S_Addrs = &CodeSize;
    CurntOrg = 0;
    return 1;
}

/* Sets up to do a csect section */

int
csectsetup (ZILCH)
{
    NumBytes = 0;
    CodTbBgn = S_Rmb;
    CodTbEnd = S_Rmbend;
    jmp_ptr = CsecTbl;
    CurLclRef = 0;
    TypeBasic = CODENT | DIRENT;
    DLocField = (DLocField & DIRENT) | RELATIVE;
    S_Addrs = (int *) 0;
    TmpLocMsk = 0;
    Adrs_Ptr = CurntOrg = &CsectOrg;
    CsectOrg = 0;

    if (SkipSpac ())
    {
        if (getNmbr () == 0)
        {
            return 0;
        }

        if (OptBPtr != d0791)
        {
            return ilExtRef ();
        }

        CsectOrg = NmbrInt & 0xffff;
    }

    return 1;
}

/* Sets up to do a vsect section if OUTSIDE a psect */

int
vsectsetup (ZILCH)
{
    NumBytes = 0;
    CodTbBgn = S_Rmb3;
    CodTbEnd = Rmb3End;
    jmp_ptr = VsecTbl;
    CurntOrg = 0;       /* as before module.c gave the top level a counter */
    TypeBasic = 0;

    if (is_dp ())
    {
        TypeBasic = DIRENT;
    }

    return 1;
}

int
end_csect (ZILCH)
{
    Adrs_Ptr = CurntOrg;

    if (DLocField & DIRENT)
    {
        return (codsetup ());
    }
    else
    {
        return (precodeset ());
    }
}

               /* sets up a macro definition */

int
setmac (ZILCH)
{
    if (MacDefining)
    {
        return (nstmacdf ());
    }
    else
    {
        if (Label == 0)
        {
            return (nolabel ());
        }
        else
        {
            l2069 (8);      /* LOC1BYT ?? */

            if (PASS1)
            {
                createMac ();
            }

            return (MacDefining = 1);
        }
    }
}

int
endmac (ZILCH)
{
    return (e_report ("ENDM without MACRO"));
}
