# wcc/rt/GNUmakefile - wcc's runtime for CMOC's convention (D90, D115)
#
#   make -f GNUmakefile          # lib/wcstart.r, lib/wcrt.l
#
# What a program built by wcc -C needs besides its C library
# (nitros9-c-libs, /dd/LIB/n9c.l on the F256), as crt0 and libgcc go
# with gcc and crt.asm and libcmoc with CMOC:
#   wcstart.r  the startup: memory, stack, argv, main, exit (cstart.a)
#   wcrt.l     the helpers wcc68's code calls and that library doesn't
#              define: long arithmetic (dword, divmod, clushr), the
#              double helpers on FPO9 (flt) and their text conversion
#              (fltio, C, before flt, whose entries it calls: D94), and
#              struct assignment (strass, D116)
#   include/   the header the compiler supplies, as CMOC's own include
#              directory does: stdarg.h (D88); /dd/DEFS/wcc on the F256,
#              searched after /dd/DEFS/n9c (D116)
# A program links: wcstart.r OBJS -l=n9c.l -l=n9c.l -l=wcrt.l -l=n9c.l
# (wcc -C's order). Until D115 these were clib/cmoc's cmoc_cstart.r and
# cmoc.l.
#
# The .c goes through the passes wcc runs, in CMOC's convention:
#   wcpp -> wcc68 -m -s -> wco68 -> was
# The host tools must be built first (see CLAUDE.md "Key files").

DEVSYS	:= $(abspath ../..)
SRC	?= .

DCPP	:= $(DEVSYS)/wcc/CPP/wcpp
DCC68	:= $(DEVSYS)/wcc/CC09/wcc68
DCO68	:= $(DEVSYS)/wcc/COpt/wco68
LAS	:= $(DEVSYS)/was/build/unix/was

HOSTTOOLS := $(DCPP) $(DCC68) $(DCO68) $(LAS)

# -2: Level 2 patterns, as the tools (devsys is Level 2 only, D4)
OPTFLAGS ?= -2

OBJ	?= obj
LIB	?= lib

RTL	:= $(patsubst %,$(OBJ)/%.r,dword divmod fltio flt clushr strass)

# The Linux tools are named in an ordinary rule so the pattern rules may
# use them: on cygwin the files are was.exe and the like (stat finds
# "was", make's directory listing doesn't)
all: $(HOSTTOOLS) $(LIB)/wcstart.r $(LIB)/wcrt.l

.PHONY: all clean
.SECONDARY:

$(LIB)/wcstart.r: $(OBJ)/cstart.r | $(LIB)
	cp $< $@
$(LIB)/wcrt.l: $(RTL) | $(LIB)
	cat $^ >$@

# The sources say "use /dd/defs/os9defs.a", as on OS-9; the copy was
# reads says "use os9defs.a" and -i= gives defs/ (our os9defs.a:
# CoCoC's without its unfinished CMOC blocks)
UNDD	:= sed -e 's,^\( *use  *\)/[dD][dD]/[dD][eE][fF][sS]/,\1,'

$(OBJ)/%.r: $(SRC)/%.c $(HOSTTOOLS) | $(OBJ)
	cd $(@D) && $(DCPP) $(abspath $<) >$*.i
	cd $(@D) && $(DCC68) -m -s $*.i -o=$*.raw.a
	cd $(@D) && $(DCO68) $(OPTFLAGS) <$*.raw.a >$*.a
	cd $(@D) && $(LAS) -o=$*.r $*.a

$(OBJ)/%.r: $(SRC)/%.a $(SRC)/defs/os9defs.a $(LAS) | $(OBJ)
	$(UNDD) <$< >$(OBJ)/$*.a
	cd $(OBJ) && $(LAS) -i=$(abspath $(SRC)/defs) -o=$*.r $*.a

$(OBJ) $(LIB):
	mkdir -p $@

clean:
	rm -rf $(OBJ) $(LIB)
