# ncl/GNUmakefile - nitros9-c-libs' C library (their libc.a) built with
# devsys's tools, as lib/n9c.l (D106). The C library our F256 tools link
# with as they move to CMOC's convention (D104).
#
#   make -f GNUmakefile          # lib/n9c.l
#   make -f GNUmakefile wdk      # also lib/n9cf.l (wcc -F's: their libcf.a,
#                                # the C with _CMOC_MC6839_), for make install
#   make -f GNUmakefile all3     # and lib/n9cgfx.l (wcc -lg's: their cgfx/,
#                                # a CoCo 3 library, not in the WDK: D130)
#   NCLSRC=DIR FETCH=            # another tree of theirs, used as it is
#
# Their source is the clone ncl/ncl.lock pins (ncl/fetch.sh puts it in
# NCLSRC, harness/ncl.py uses the same one), built as harness/ncl.py
# builds it: each .c through wcpp, wcc68 -m -s, wco68 -2 and was, each
# .as by was from their lib/ (their sources say "use ../include/os9.d").
# wlink reads a library once, top to bottom, so a member must come before
# the members it calls: the orders are ncl/order, order.f and order.g,
# which harness/ncl.py works out and checks (ncl.py --write-order after
# moving the pin).

DEVSYS	:= $(abspath ..)
NCLSRC	?= $(DEVSYS)/corpus/nitros9-c-libs
# FETCH=yes: first put NCLSRC at ncl/ncl.lock's commit (fetch.sh);
# empty: NCLSRC is used as it is (make install's sibling checkout, D130)
FETCH	?= yes

WCPP	:= $(DEVSYS)/wcc/CPP/wcpp
WCC68	:= $(DEVSYS)/wcc/CC09/wcc68
WCO68	:= $(DEVSYS)/wcc/COpt/wco68
WAS	:= $(DEVSYS)/was/build/unix/was
HOSTTOOLS := $(WCPP) $(WCC68) $(WCO68) $(WAS)

OBJ	:= obj
OBJF	:= objf
OBJG	:= objg
LIB	:= lib
OBJS	:= $(patsubst %,$(OBJ)/%.r,$(shell cat order))
OBJSF	:= $(patsubst %,$(OBJF)/%.r,$(shell cat order.f))
OBJSG	:= $(patsubst %,$(OBJG)/%.r,$(shell cat order.g))
FLOATDEF := -D_CMOC_MC6839_

# First the clone (each time: a quick check that it is at the pinned
# commit), then make again: a source that isn't there when make starts has
# no rule to build its member
all:
	$(if $(FETCH),sh fetch.sh $(NCLSRC))
	$(MAKE) -f GNUmakefile hosttools $(LIB)/n9c.l $(OBJ)/pfldummy.r

wdk:
	$(if $(FETCH),sh fetch.sh $(NCLSRC))
	$(MAKE) -f GNUmakefile hosttools $(LIB)/n9c.l $(OBJ)/pfldummy.r $(LIB)/n9cf.l

all3:
	$(if $(FETCH),sh fetch.sh $(NCLSRC))
	$(MAKE) -f GNUmakefile hosttools $(LIB)/n9c.l $(OBJ)/pfldummy.r $(LIB)/n9cf.l $(LIB)/n9cgfx.l

# The Linux tools are named in an ordinary rule first so the pattern rules
# may use them: on cygwin the files are was.exe and the like (stat finds
# "was", make's directory listing doesn't), as in wcc/rt/GNUmakefile
hosttools: $(HOSTTOOLS)

.PHONY: all wdk all3 hosttools clean
.DELETE_ON_ERROR:

# Sources, never made: without this, make's built-in "%: %.f" (Fortran)
# would try to make order from order.f
order order.f order.g: ;

$(LIB)/n9c.l: $(OBJS) order | $(LIB)
	cat $(OBJS) >$@

$(OBJ)/%.r: $(NCLSRC)/lib/%.c $(HOSTTOOLS) | $(OBJ)
	cd $(OBJ) && $(WCPP) -I=$(NCLSRC)/include $< >$*.i
	cd $(OBJ) && $(WCC68) -m -s $*.i -o=$*.raw.a
	cd $(OBJ) && $(WCO68) -2 <$*.raw.a >$*.a
	cd $(OBJ) && $(WAS) -o=$*.r $*.a >$*.lst || { cat $*.lst; exit 1; }

$(OBJ)/%.r: $(NCLSRC)/lib/%.as $(HOSTTOOLS) | $(OBJ)
	cd $(NCLSRC)/lib && $(WAS) -o=$(abspath $(OBJ))/$*.r $*.as >$(abspath $(OBJ))/$*.lst || { cat $(abspath $(OBJ))/$*.lst; exit 1; }

$(OBJ)/%.r: $(NCLSRC)/lib/%.asm $(HOSTTOOLS) | $(OBJ)
	cd $(NCLSRC)/lib && $(WAS) -o=$(abspath $(OBJ))/$*.r $*.asm >$(abspath $(OBJ))/$*.lst || { cat $(abspath $(OBJ))/$*.lst; exit 1; }

# n9cf.l: lib/'s FLOAT_MODS, the C with _CMOC_MC6839_ (what wcc -F
# defines: their headers then declare atof ...), the assembly as above
$(LIB)/n9cf.l: $(OBJSF) order.f | $(LIB)
	cat $(OBJSF) >$@

$(OBJF)/%.r: $(NCLSRC)/lib/%.c $(HOSTTOOLS) | $(OBJF)
	cd $(OBJF) && $(WCPP) $(FLOATDEF) -I=$(NCLSRC)/include $< >$*.i
	cd $(OBJF) && $(WCC68) -m -s $*.i -o=$*.raw.a
	cd $(OBJF) && $(WCO68) -2 <$*.raw.a >$*.a
	cd $(OBJF) && $(WAS) -o=$*.r $*.a >$*.lst || { cat $*.lst; exit 1; }

$(OBJF)/%.r: $(NCLSRC)/lib/%.as $(HOSTTOOLS) | $(OBJF)
	cd $(NCLSRC)/lib && $(WAS) -o=$(abspath $(OBJF))/$*.r $*.as >$(abspath $(OBJF))/$*.lst || { cat $(abspath $(OBJF))/$*.lst; exit 1; }

$(OBJF)/%.r: $(NCLSRC)/lib/%.asm $(HOSTTOOLS) | $(OBJF)
	cd $(NCLSRC)/lib && $(WAS) -o=$(abspath $(OBJF))/$*.r $*.asm >$(abspath $(OBJF))/$*.lst || { cat $(abspath $(OBJF))/$*.lst; exit 1; }

# n9cgfx.l: cgfx/'s MODS; the C sees their headers and cgfx's, the .as
# need was --lwasm (C3's RMA copy comes first in a false IFDEF, D99)
$(LIB)/n9cgfx.l: $(OBJSG) order.g | $(LIB)
	cat $(OBJSG) >$@

$(OBJG)/%.r: $(NCLSRC)/cgfx/%.c $(HOSTTOOLS) | $(OBJG)
	cd $(OBJG) && $(WCPP) -I=$(NCLSRC)/include -I=$(NCLSRC)/cgfx/include $< >$*.i
	cd $(OBJG) && $(WCC68) -m -s $*.i -o=$*.raw.a
	cd $(OBJG) && $(WCO68) -2 <$*.raw.a >$*.a
	cd $(OBJG) && $(WAS) -o=$*.r $*.a >$*.lst || { cat $*.lst; exit 1; }

$(OBJG)/%.r: $(NCLSRC)/cgfx/%.as $(HOSTTOOLS) | $(OBJG)
	cd $(NCLSRC)/cgfx && $(WAS) --lwasm -o=$(abspath $(OBJG))/$*.r $*.as >$(abspath $(OBJG))/$*.lst || { cat $(abspath $(OBJG))/$*.lst; exit 1; }

$(OBJ) $(OBJF) $(OBJG) $(LIB):
	mkdir -p $@

clean:
	rm -rf $(OBJ) $(OBJF) $(OBJG) $(LIB)
