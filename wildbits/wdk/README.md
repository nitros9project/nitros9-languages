# WDK: the Wild Development Kit

The native development tools for NitrOS9 Level 2 on the Wildbits (F256 K2
and Jr2, 6809): build programs **on the machine itself**, from the same
sources the Linux tools build. Everything here builds with make, a C
compiler and the shell: no Python, nothing downloaded.

| Tool | What it is | Source |
|---|---|---|
| `was` | assembler: RMA's syntax and lwasm's (NitrOS9's sources) | `was/`, from Microware's RMA (C source, public domain) |
| `wlink` | linker: ROF objects and libraries into OS-9 modules | `wlink/`, from Microware's rlink |
| `wcc` | C compiler driver; `wcpp`, `wcc68p1`/`wcc68p2`, `wco68` its passes | `wcc/`, from DCC (CoCoC) |
| `make` | make, with rules for `wcc` and `was` | `make/`, Tim Koonce's public-domain make |
| `modjoin` | joins OS-9 modules into one (the Basic09 family) | `modjoin/` |
| `FPO9` | Motorola's MC6839 floating-point module, which `wcc`'s doubles call | `fpo9/`, public domain since 1988 |

C programs link against nitros9-c-libs (`n9c.l`, `n9cf.l` for floats,
headers in `/dd/DEFS/n9c`), built here from the nitros9-c-libs checkout
beside nitros9-languages, and wcc's own small runtime (`wcc/rt/`).

## Building

With `nitros9-languages` and `nitros9-c-libs` checked out side by side:

    make            # the Linux tools, then the F256 tools and C libraries
    make check      # build those from scratch with a fixed date and compare
                    # their SHA-256 sums with check/sums

`make` first checks the nitros9-c-libs checkout: its library members must
be those of the commit the WDK was tested with (`ncl/ncl.lock`), because
`wlink` reads a library once and the member order (`ncl/order*`) is worked
out for them. If they differ it stops and says which commit to check out.

## Installing onto a NitrOS9 disk

    make install DSK=disk.dsk NITROS9DIR=../../../nitros9 [PLATFORM=k2|jr2]

builds everything, assembles NitrOS9's `alib.l`, `net.l` and `wildbitsl2.l`
from that tree, and writes the WDK onto the disk: the tools in `/dd/CMDS`,
libraries in `/dd/LIB`, headers and NitrOS9's defs in `/dd/DEFS`, its rules
and help in `/dd/SYS`, and `/dd/DEV/WDK` (a README, examples and a
selftest). It needs ToolShed's `os9` and awk, checks every input first, and
stops with instructions before writing anything if one is missing. NitrOS9's
`l2_next` recipe runs it on the disk it builds.

On the machine, `/dd/DEV/WDK/TEST/selftest` builds a few programs with the
WDK and compares each result with what the Linux tools made at install
time: PASS or FAIL for each, and a total.

## Where it comes from

This directory is the WDK's source as developed in devsys
(https://github.com/jfed6000/devsys), where its test bench, design record
(`docs/DESIGN.md`) and primer live; the commit that brought it here names
the devsys commit.
