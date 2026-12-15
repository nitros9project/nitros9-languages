# FPO9: the MC6839 floating-point package, built from source

FPO9 is Motorola's floating-point package for the 6809: IEEE single and
double arithmetic, comparisons, square root, conversions to and from
integers and decimal. Motorola wrote it for the MC6839 floating-point ROM,
whose 8 KB image is laid out as an OS-9 module named `FPO9`, so OS-9 loads
it like any other module. In the WDK, programs built with `wcc -F` (and
anything using `double`) call it through `wcc/rt/flt.a`; it is installed as
`/dd/CMDS/FPO9`.

This directory builds it from source with devsys's own `was`, so the WDK
needs no outside copy of it (D131). `make` (the top-level GNUmakefile, or
`make -f GNUmakefile verify` here) assembles `src/` into `FPO9` and checks
it against the ROM's SHA-256; `make check` checks it too (`check/sums`).

## Where it came from

| When | Who | What |
|---|---|---|
| 1980–82 | Joel Boney (with Greg Walker's structured macros), Motorola | the source and the ROM; the module header says 1982, revision `$82` |
| 1988 | Motorola | released it into the public domain, through its PD software BBS (Rich Kottke's notes, quoted below) |
| 1989 | Rich Kottke | documentation and applications for the Tandy Color Computer |
| — | Eric Smith | `fp09` (github.com/brouhaha/fp09), a copy of the original sources |
| 2026 | Mark Murray | `nfp09` (github.com/markrvmurray/nfp09), a fork of fp09: `romsrc/`, the original sources adapted for lwasm, reconstructing the ROM byte for byte (five corrections to the sources, listed in nfp09's README); `ROM/Float09.bin`, the ROM image |

Kottke's notes (nfp09 `doc/kottke.txt`) open:

    Written for Motorola by Joel Boney, 1980
    Released into the public domain by Motorola in 1988

`romsrc/` here is nfp09's `romsrc/` at commit
`637ae13d6c03f3b3441b75067ca098a93336daf2` (2026-04-03), copied unchanged.
nfp09 states no licence of its own for its changes; that question is open
(DESIGN.md §10).

The ROM image is `Float09.bin` from the same commit:
8,192 bytes, SHA-256
`c5332caac4cda960d240b059b6fccc9f450140ce94a0ebf5893c1f8f0fb83813`.
`FPO9` built here has exactly those bytes.

## The files

| Path | What | Used by |
|---|---|---|
| `romsrc/` | nfp09's adapted source, unchanged: the input | `expand.py` only |
| `expand.py` | turns `romsrc/` into `src/` (below) | whoever updates FPO9; never the build |
| `src/` | the generated source, committed: plain 6809 assembly | the build |
| `GNUmakefile` | assembles `src/frnbak.s` with the Linux `was` into `FPO9`; `verify` compares its SHA-256 with the ROM's | the build |

## Why there is a generated copy

`romsrc/` doesn't assemble with stock lwasm, nor with `was`: nfp09 built it
with a custom lwasm that has three extensions, `IFC`/`IFNC` (conditionals
that compare text) with `EXIT` (leave a macro early), `pragma shadow` (a
macro named like a directive, `IF`), and macro arguments grouped in
parentheses (`MOVD (,Y),(,U)`). Motorola's structured macros, `IF`, `ELSE`,
`ENDIF`, `IFCC`, `WHILE`, `ENDWH` and the rest, about 800 uses, depend on
them: each keeps a stack of addresses in `SET` symbols, emits a branch with
a dummy offset, and later goes back (`ORG`) to patch it.

`expand.py` does the macros' work once, so `src/` needs none of that:

1. **Structured macros** become the compare or test and a branch to a
   generated label (`SM0001` …, 487 of them). A branch is long only where
   the source says `L`, as the macros did, so each instruction has the size
   the ROM has:

       *> IF B,GT,#FCMAX       IF OPCODE IS ILLEGAL
               CMPB    #FCMAX
               BLE     SM0001
       ...
       SM0001  EQU     *

2. **Other macros** (`MOVD`, `LSHIFT`, `ADRTBL`, `UP` …) become their bodies
   with the arguments put in; a conditional inside one is decided when its
   value is already known, else left for the assembler.
3. `include` becomes `use`; `pragma shadow` and the macro definitions stay
   as comments (`*: `). Every macro use stays as a comment (`*> `) above its
   expansion, so `src/` still reads like Motorola's source.
4. **Operand sizes.** On 62 `,PCR` operands that name a label defined
   further on, lwasm's default rule picks the 8- or 16-bit offset in a way
   `was` doesn't share (`was` sizes them as lwasm does under
   `noforwardrefmax`; 17 came out short and `FPO9` 17 bytes smaller). So
   `expand.py` assembles its output once with lwasm, reads the listing and
   writes each size into the source (`<` 8-bit, `>` 16-bit):
   `LEAX >SIZTAB,PCR`. After that the bytes don't depend on any
   assembler's sizing rules.

Checked 2026-12-14: `src/` assembles to the ROM's 8,192 bytes with stock
lwasm and with `was` (Linux, and the 6809 `was` in `harness/os9run.py`),
each with and without `--pragma=noforwardrefmax`.

## Updating FPO9

Only if nfp09's `romsrc/` changes (a fix to the reconstruction) or another
source of the same code turns up:

1. Copy the new files over `romsrc/` (all of them, unchanged), and note the
   source and commit in this README.
2. `LWASM=/path/to/lwasm python3 expand.py` (a plain lwasm: devsys's
   `lwasm` on PATH may be a wrapper that adds options). It rewrites `src/`;
   it stops with a message if it meets a macro form it doesn't know.
3. `make -f GNUmakefile verify`. If the ROM image itself changed, put its
   SHA-256 in `GNUmakefile` (`ROMSUM`) and in `check/sums`, after checking
   the new `FPO9` against it byte for byte (`cmp FPO9 Float09.bin`).
4. Commit `romsrc/`, `src/` and the sums together, so `git diff src/` shows
   what the change did to the code.
