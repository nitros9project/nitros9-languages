# install/GNUmakefile - put the WDK onto a NitrOS9 Level 2 Wildbits disk
# (step 29, D130). Run from the top directory:
#
#   make install DSK=disk.dsk NITROS9DIR=../nitros9 [PLATFORM=k2|jr2]
#
# NitrOS9's l2_next recipe runs it on the disk it has just built. It needs
# only what a NitrOS9 builder has: make, a C compiler, the shell, awk and
# ToolShed's os9, with nitros9 and nitros9-c-libs checked out side by
# side (nothing is downloaded). It first checks those and stops with
# instructions if one is missing, then builds the WDK (the Linux tools,
# the F256 tools, nitros9-c-libs' C and float libraries, FPO9) and NitrOS9's
# three libraries as ROF from NITROS9DIR, and writes the WDK's files onto
# DSK:
#
#   CMDS          the tools and FPO9 (executable)
#   SYS           make.default, wcc68.msg, n9mod.opt and n9obj.opt (was's
#                 options for NitrOS9 sources); our entries in helpmsg
#   LIB           wcc's runtime, nitros9-c-libs' n9c.l and n9cf.l,
#                 NitrOS9's wildbitsl2.l, net.l, alib.l; wco68's patterns
#   DEFS          os9defs.a; n9c/ (nitros9-c-libs' headers),
#                 wcc/ (stdarg.h); NITROS9/ (NITROS9DIR's defs/, defsfile)
#   TMP           wcc's work files when there is no RAM disk
#   DEV/WDK       README, EX (examples), TEST (selftest: below)
#
# The same files card.py puts on the test card (harness/card.py; checked
# with harness/installcheck.py), less the card's own test files.
# Not their cgfx: a CoCo 3 windowing library (window escape codes, get/put
# buffers, drawing) that Wildbits' VTIO doesn't have (D130).

DEVSYS	:= $(abspath ..)
DSK	?=
NITROS9DIR ?= $(N9)
PLATFORM ?= jr2
LEVEL	:= 2
NITROS9_C_LIBS_DIR ?= $(if $(NITROS9DIR),$(abspath $(NITROS9DIR)/..)/nitros9-c-libs)
LANGUAGES ?= $(if $(NITROS9DIR),$(abspath $(NITROS9DIR)/..)/nitros9-languages)
OS9	?= os9
# NitrOS9's version numbers, as its recipe passes them (rules.mak)
NOS9VER	?= 0
NOS9MAJ	?= 0
NOS9MIN	?= 0
NOS9RC	?= 0

N9	:= $(abspath $(NITROS9DIR))
NCLSRC	:= $(abspath $(NITROS9_C_LIBS_DIR))
WORK	:= $(DEVSYS)/install/work
WAS	:= $(DEVSYS)/was/build/unix/was
TOOLS	:= was wlink wcc wcpp wcc68p1 wcc68p2 wco68 make modjoin
# The lock's one line with a URL (no '#' here: make and grep disagree on
# escaping it, and newer grep warns about a stray backslash)
NCLPIN	:= $(shell awk 'NF == 2 && $$1 ~ /:/ { print $$2; exit }' $(DEVSYS)/ncl/ncl.lock)
NCLURL	:= https://github.com/nitros9project/nitros9-c-libs.git
N9URL	:= https://github.com/nitros9project/nitros9.git

# the name the member check's messages start with
WHO	?= install

.PHONY: install inputs members build rof disk helpmsg selftest-ref selftest-script
.DELETE_ON_ERROR:

install: inputs
	$(MAKE) -f GNUmakefile build
	$(MAKE) -f GNUmakefile rof
	$(MAKE) -f GNUmakefile selftest-ref
	$(MAKE) -f GNUmakefile disk
	@echo "install: the WDK is on $(DSK) ($(PLATFORM))"

# ------------------------------------------------------------ inputs
# Each missing input: what it is and how to get it; then stop.
inputs:
	@bad=0; \
	if [ -z "$(DSK)" ]; then \
	    echo "install: no disk given. Name the NitrOS9 disk image to install onto:"; \
	    echo "    make install DSK=path/to/disk.dsk NITROS9DIR=path/to/nitros9"; bad=1; \
	elif [ ! -f "$(DSK)" ]; then \
	    echo "install: $(DSK): no such disk image. Build the NitrOS9 disk first"; \
	    echo "    (for example: make -C nitros9/recipes/wildbits/l2 PLATFORM=k2)"; bad=1; \
	fi; \
	if [ -z "$(NITROS9DIR)" ]; then \
	    echo "install: NITROS9DIR not set: the NitrOS9 tree whose defs and libraries go"; \
	    echo "    on the disk. Give it, or clone NitrOS9 and give its path:"; \
	    echo "    git clone $(N9URL)"; \
	    echo "    make install DSK=... NITROS9DIR=path/to/nitros9"; bad=1; \
	elif [ ! -f "$(N9)/defs/os9.d" ] || [ ! -f "$(N9)/recipes/wildbits/l2/defsfile" ]; then \
	    echo "install: $(N9) is not a NitrOS9 tree (no defs/os9.d or"; \
	    echo "    recipes/wildbits/l2/defsfile). Clone it:"; \
	    echo "    git clone $(N9URL)"; bad=1; \
	fi; \
	if [ -n "$(NITROS9DIR)" ] && [ ! -f "$(NCLSRC)/lib/Makefile" ]; then \
	    echo "install: no nitros9-c-libs at $(NCLSRC)"; \
	    echo "    (the WDK's C library; it is looked for beside NitrOS9). Clone it there:"; \
	    echo "    git clone $(NCLURL) $(NCLSRC)"; \
	    echo "    or name another copy: NITROS9_C_LIBS_DIR=path/to/nitros9-c-libs"; bad=1; \
	fi; \
	case "$(PLATFORM)" in k2|jr2) ;; *) \
	    echo "install: PLATFORM=$(PLATFORM): the WDK is for the Wildbits k2 or jr2"; bad=1;; esac; \
	if ! command -v $(OS9) >/dev/null 2>&1; then \
	    echo "install: no '$(OS9)' command: ToolShed's os9 tool writes the disk."; \
	    echo "    NitrOS9's own build needs it too: https://github.com/nitros9project/toolshed"; \
	    echo "    (or OS9=path/to/os9)"; bad=1; \
	fi; \
	if ! command -v $${CC:-cc} >/dev/null 2>&1; then \
	    echo "install: no C compiler ($${CC:-cc}): the WDK's Linux tools are built with it"; bad=1; \
	fi; \
	if ! command -v awk >/dev/null 2>&1; then \
	    echo "install: no awk (POSIX awk: it merges the help entries)"; bad=1; \
	fi; \
	[ $$bad = 0 ] || { echo "install: stopped: nothing was written"; exit 1; }
	@$(MAKE) -s -f GNUmakefile members

# nitros9-c-libs' members must be those of the tested commit: the
# libraries' member orders (ncl/order*) are worked out for it (wlink reads
# a library once). Another commit with the same members only gets a note.
MODS	= $(shell printf 'include Makefile\nprint:\n\t@echo $$(%s)\n' $(2) | \
	    $(MAKE) -s -C $(NCLSRC)/$(1) -f - print 2>/dev/null)
same	= $(if $(strip $(filter-out $(1),$(2)) $(filter-out $(2),$(1))),no,yes)
members:
	@if [ ! -f "$(NCLSRC)/lib/Makefile" ]; then \
	    echo "$(WHO): no nitros9-c-libs at $(NCLSRC) (the WDK's C library). Clone it:"; \
	    echo "    git clone $(NCLURL) $(NCLSRC)"; \
	    echo "    git -C $(NCLSRC) checkout $(NCLPIN)"; \
	    echo "$(WHO): stopped: nothing was written"; exit 1; \
	fi
	@if [ "$(call same,$(patsubst %.o,%,$(call MODS,lib,BASE_MODS)),$(shell cat $(DEVSYS)/ncl/order))" = no ] || \
	    [ "$(call same,$(patsubst %.o,%,$(call MODS,lib,FLOAT_MODS)),$(shell cat $(DEVSYS)/ncl/order.f))" = no ]; then \
	    echo "$(WHO): nitros9-c-libs at $(NCLSRC) has other library members than"; \
	    echo "    the commit the WDK was tested with ($(NCLPIN))."; \
	    echo "    Check that commit out there:"; \
	    echo "    git -C $(NCLSRC) fetch origin && git -C $(NCLSRC) checkout $(NCLPIN)"; \
	    echo "$(WHO): stopped: nothing was written"; exit 1; \
	fi
	@head=$$(git -C $(NCLSRC) rev-parse HEAD 2>/dev/null); \
	if [ -n "$$head" ] && [ "$$head" != "$(NCLPIN)" ]; then \
	    echo "$(WHO): note: nitros9-c-libs is at $$head, not the tested $(NCLPIN)"; \
	    echo "    (same members, so it builds; its code may differ from the tested one)"; \
	fi

# ------------------------------------------------------------ build
# The WDK itself, against NCLSRC as it is (FETCH=: nothing downloaded);
# TOPSLOT=: no Python
build:
	$(MAKE) -C $(DEVSYS) -f GNUmakefile host
	$(MAKE) -C $(DEVSYS)/native -f GNUmakefile NCLSRC=$(NCLSRC) FETCH= TOPSLOT=
	$(MAKE) -C $(DEVSYS)/ncl -f GNUmakefile wdk NCLSRC=$(NCLSRC) FETCH=
	$(MAKE) -C $(DEVSYS)/fpo9 -f GNUmakefile verify

# ------------------------------------------------------------ NitrOS9's libraries
# alib, net and wildbitsl2 as ROF (the F256's linker reads ROF; NitrOS9's
# build makes them as lwasm objects), with was and the options NitrOS9's
# recipe assembles objects with (rules.mak's ASM pragmas, wildbits.mak's
# AFLAGS and include directories); wildbitsl2.l, the constants, first, as
# --defs for the others. Members as recipes/libs.mak lists them.
PRAGMOD	:= $(shell sed -n 's/^AS[[:space:]]*=.*--pragma=\([^ ]*\).*/\1/p' $(N9)/rules.mak 2>/dev/null)
PRAGOBJ	:= $(shell sed -n 's/^ASM[[:space:]]*=.*--pragma=\([^ ]*\).*/\1/p' $(N9)/rules.mak 2>/dev/null)
DEFINES	:= -Dwildbits=1 -DNOS9VER=$(NOS9VER) -DNOS9MAJ=$(NOS9MAJ) -DNOS9MIN=$(NOS9MIN) \
	   -DNOS9RC=$(NOS9RC) -D$(PLATFORM)
RECIPE	:= $(N9)/recipes/wildbits/l2
INCS	:= $(RECIPE) $(N9)/defs $(RECIPE) $(N9)/level2/wildbits $(N9)/level2/modules/kernel \
	   $(N9)/level2/wildbits/modules $(N9)/level1/modules/kernel \
	   $(N9)/level1/wildbits/modules $(LANGUAGES)/basic09
ALIB	:= $(patsubst %.o,%,$(shell printf 'include %s\nprint:\n\t@echo $$(ALIB_OBJS)\n' \
	    $(N9)/recipes/libs.mak | $(MAKE) -s -f - print 2>/dev/null))
CONSTS	:= wildbitsl$(LEVEL)
ROFDIR	:= $(WORK)/rof
ROFLIBS	:= $(ROFDIR)/$(CONSTS).l $(ROFDIR)/net.l $(ROFDIR)/alib.l

rof: $(ROFLIBS)

# was SRC [--defs=LIB]: one member, run in a directory of its own (was
# writes its macro work file there), the source's own directory first
define asm
	mkdir -p $(ROFDIR)/run
	cd $(ROFDIR)/run && $(WAS) $(1) --lwasm $(DEFINES) $(2) --pragma=$(PRAGOBJ) \
	    -i=$(dir $(1)) $(INCS:%=-i=%) -o=$(3) >$(3).lst || { cat $(3).lst; exit 1; }
endef

$(ROFDIR)/$(CONSTS).l: $(N9)/lib/$(CONSTS).as $(WAS)
	$(call asm,$<,,$(ROFDIR)/$(CONSTS).r)
	cp $(ROFDIR)/$(CONSTS).r $@

$(ROFDIR)/net.l: $(N9)/lib/net.as $(ROFDIR)/$(CONSTS).l
	$(call asm,$<,--defs=$(ROFDIR)/$(CONSTS).l,$(ROFDIR)/net.r)
	cp $(ROFDIR)/net.r $@

$(ROFDIR)/alib.l: $(ALIB:%=$(N9)/lib/alib/%.as) $(ROFDIR)/$(CONSTS).l
	mkdir -p $(ROFDIR)/alib
	for m in $(ALIB); do \
	    ( cd $(ROFDIR) && mkdir -p run && cd run && $(WAS) $(N9)/lib/alib/$$m.as --lwasm $(DEFINES) \
	        --defs=$(ROFDIR)/$(CONSTS).l --pragma=$(PRAGOBJ) -i=$(N9)/lib/alib/ $(INCS:%=-i=%) \
	        -o=$(ROFDIR)/alib/$$m.r >$(ROFDIR)/alib/$$m.lst ) || { cat $(ROFDIR)/alib/$$m.lst; exit 1; }; \
	done
	cat $(ALIB:%=$(ROFDIR)/alib/%.r) >$@

# ------------------------------------------------------------ the disk
# In the shell: o = the os9 command, k = the disk; putt copies text with
# CR line ends (-l), put a binary; -r replaces a file that is there
EX	:= $(DEVSYS)/install/examples
HELP	:= $(DEVSYS)/install/help
NCLINC	:= $(NCLSRC)/include
# NitrOS9's defs: the files git knows in defs/ (not the build's generated
# ones), or, outside git, every file there but those
N9DEFS	= $(shell cd $(N9) && { git ls-files defs 2>/dev/null | grep -v '^defs/.*/' || \
	    find defs -maxdepth 1 -type f ! -name buildinfo ! -name builddate ! -name buildsuffix; })
SH	:= set -e; o="$(OS9)"; k="$(abspath $(DSK))"; \
	   put() { $$o copy -r "$$1" "$$k,$$2"; }; putt() { $$o copy -r -l "$$1" "$$k,$$2"; }; \
	   mkd() { $$o makdir "$$k,$$1" 2>/dev/null || true; }; \
	   exe() { $$o attr -q -pe -npw -pr -e -w -r "$$k,$$1"; }

disk:
	@echo "install: writing the WDK onto $(DSK)"
	@$(SH); \
	for t in $(TOOLS); do put $(DEVSYS)/native/bin/$$t CMDS/$$t; exe CMDS/$$t; done; \
	put $(DEVSYS)/fpo9/FPO9 CMDS/FPO9; exe CMDS/FPO9; \
	for d in LIB TMP SYS DEFS DEFS/n9c DEFS/wcc DEFS/NITROS9 DEV DEV/WDK DEV/WDK/EX DEV/WDK/EX/M; do \
	    mkd $$d; done; \
	putt $(DEVSYS)/make/make.default SYS/make.default; \
	putt $(DEVSYS)/wcc/CC09/wcc68.msg SYS/wcc68.msg; \
	for f in level1.patterns level2.patterns; do putt $(DEVSYS)/wcc/COpt/$$f LIB/$$f; done; \
	for f in wcstart.r wcrt.l; do put $(DEVSYS)/wcc/rt/lib/$$f LIB/$$f; done; \
	for f in n9c.l n9cf.l; do put $(DEVSYS)/ncl/lib/$$f LIB/$$f; done; \
	for f in $(notdir $(ROFLIBS)); do put $(ROFDIR)/$$f LIB/$$f; done; \
	putt $(DEVSYS)/wcc/rt/defs/os9defs.a DEFS/os9defs.a; \
	for f in $(DEVSYS)/wcc/rt/include/*; do putt $$f DEFS/wcc/$${f##*/}; done; \
	for inc in $(NCLINC); do \
	    for d in $$(cd $$inc && find . -type d); do [ "$$d" = . ] || mkd DEFS/n9c/$${d#./}; done; \
	    for f in $$(cd $$inc && find . -type f); do putt $$inc/$${f#./} DEFS/n9c/$${f#./}; done; \
	done; \
	for f in $(N9DEFS) recipes/wildbits/l2/defsfile; do putt $(N9)/$$f DEFS/NITROS9/$${f##*/}; done; \
	mkdir -p $(WORK); \
	printf '%s\n' $(DEFINES) --pragma=$(PRAGMOD) -i=/dd/DEFS/NITROS9 \
	    --defsimg=/dd/SYS/n9mod.img >$(WORK)/n9mod.opt; \
	printf '%s\n' $(DEFINES) --pragma=$(PRAGOBJ) -i=/dd/DEFS/NITROS9 \
	    --defs=/dd/LIB/$(CONSTS).l --defsimg=/dd/SYS/n9obj.img >$(WORK)/n9obj.opt; \
	for x in mod obj; do putt $(WORK)/n9$$x.opt SYS/n9$$x.opt; done; \
	putt $(DEVSYS)/install/README DEV/WDK/README; \
	putt $(EX)/hello.asm DEV/WDK/EX/hello.asm; \
	putt $(EX)/hello.c DEV/WDK/EX/hello.c; \
	putt $(N9)/level1/cmds/grep.as DEV/WDK/EX/grep.as; \
	for f in makefile main.c util.c dbl.a; do putt $(EX)/make/$$f DEV/WDK/EX/M/$$f; done; \
	for d in TEST TEST/S TEST/M TEST/X TEST/R; do mkd DEV/WDK/$$d; done; \
	for f in $(ST)/S/*; do putt $$f DEV/WDK/TEST/S/$${f##*/}; done; \
	putt $(STSRC)/chk.c DEV/WDK/TEST/S/chk.c; \
	putt $(EX)/hello.c DEV/WDK/TEST/S/hello.c; \
	putt $(EX)/hello.asm DEV/WDK/TEST/S/hello.asm; \
	for f in makefile main.c util.c dbl.a; do putt $(EX)/make/$$f DEV/WDK/TEST/M/$$f; done; \
	for f in HO AO MO GO; do putt $(SX)/$$f DEV/WDK/TEST/X/$$f; done; \
	for f in chk hello $(STCMDS) hey grep mkdemo; do put $(SX)/$$f DEV/WDK/TEST/X/$$f; done; \
	put $(SX)/chk DEV/WDK/TEST/chk; exe DEV/WDK/TEST/chk; \
	putt $(ST)/selftest DEV/WDK/TEST/selftest; \
	$$o attr -q -e -pe -r -pr "$$k,DEV/WDK/TEST/selftest"
	@$(MAKE) -s -f GNUmakefile helpmsg

# SYS/helpmsg: the disk's, with our entries (help/*.hp) added in their
# names' order, replacing any of the same name
helpmsg:
	@$(SH); mkdir -p $(WORK); \
	$$o copy -r "$$k,SYS/helpmsg" $(WORK)/helpmsg.old 2>/dev/null || : >$(WORK)/helpmsg.old; \
	for f in $(HELP)/*.hp; do printf '%s\t%s\n' "$$(head -1 $$f | tr -d ' \t\r' | tr a-z A-Z)" "$$f"; \
	    done | LC_ALL=C sort >$(WORK)/help.keys; \
	tr '\r' '\n' <$(WORK)/helpmsg.old | awk -v keys=$(WORK)/help.keys ' \
	    BEGIN { keep = 1; while ((getline l <keys) > 0) { split(l, a, "\t"); ours[a[1]] = 1; file[++n] = a[2] } } \
	    /^@/ { h = $$0; gsub(/[ \t]/, "", h); keep = !(toupper(h) in ours) } \
	    keep { out[++m] = $$0 } \
	    END { while (m > 0 && out[m] == "") m--; for (i = 1; i <= m; i++) print out[i]; \
	          for (j = 1; j <= n; j++) { c = 0; while ((getline l <file[j]) > 0) t[++c] = l; \
	              while (c > 0 && t[c] == "") c--; for (i = 1; i <= c; i++) print t[i] } }' \
	    >$(WORK)/helpmsg; \
	$$o del "$$k,SYS/helpmsg" 2>/dev/null || true; \
	putt $(WORK)/helpmsg SYS/helpmsg

# ------------------------------------------------------------ selftest
# /dd/DEV/WDK/TEST/selftest checks the WDK on the machine itself (D130):
# it builds a few programs with the WDK's tools and compares each with the
# one the Linux tools made here, at install (X/), printing PASS or FAIL and
# a total (chk, install/selftest/chk.c). Run again, it overwrites its
# results (">-"): the shell won't redirect into a file that exists.
#   C        chk.c (the checker itself) and hello.c: wcc, then run
#   NitrOS9  level1/cmds' STCMDS: was with /dd/SYS/n9mod.opt (the first
#            run writes its defs image)
#   module   hello.asm: was, then run
#   object   grep.as: was with n9obj.opt, wlink with NitrOS9's libraries,
#            then run on the README
#   make     the make example (a copy in M/): make, then run
# Program output can't be made on Linux: X/HO, AO and MO are committed
# (install/selftest/), X/GO is the Linux grep's.
STSRC	:= $(DEVSYS)/install/selftest
ST	:= $(WORK)/st
SX	:= $(ST)/X
STCMDS	:= echo date attr copy dir list free dump
CMDSRC	:= $(N9)/level1/cmds
WCPP	:= $(DEVSYS)/wcc/CPP/wcpp
WCC68	:= $(DEVSYS)/wcc/CC09/wcc68
WCO68	:= $(DEVSYS)/wcc/COpt/wco68
WLINK	:= $(DEVSYS)/wlink/wlink
RT	:= $(DEVSYS)/wcc/rt
NCLL	:= $(DEVSYS)/ncl/lib/n9c.l
# a command source's own "use" files (attr.asm: rbfguard.asm), which go
# beside it in S/; defsfile comes from /dd/DEFS/NITROS9 (level1/cmds' own
# defsfile, "use ../defsfile", is left behind: was, like lwasm, looks in
# the source's directory first, so the sources are assembled from S/ on
# Linux too)
uses	= $(foreach u,$(shell awk 'tolower($$1) == "use" && $$2 != "defsfile" { print $$2 }' $(1)),$(wildcard $(dir $(1))$(u)))
STUSES	= $(sort $(foreach c,$(STCMDS),$(call uses,$(CMDSRC)/$(c).asm)))

# C as wcc runs it (CMOC's convention): wcpp, wcc68 -m, wco68, was
# $(1) source, $(2) the .r to write
define cc
	cd $(dir $(2)) && $(WCPP) -I=$(NCLSRC)/include -I=$(RT)/include $(1) >$(basename $(2)).i
	cd $(dir $(2)) && $(WCC68) -m $(basename $(2)).i -o=$(basename $(2)).raw.a
	cd $(dir $(2)) && $(WCO68) <$(basename $(2)).raw.a >$(basename $(2)).a
	cd $(dir $(2)) && $(WAS) -o=$(2) $(basename $(2)).a >$(basename $(2)).lst
endef
# and wcc's link: $(1) the program, $(2) its objects
define ld
	$(WLINK) -o=$(1) $(RT)/lib/wcstart.r $(2) -l=$(NCLL) -l=$(NCLL) -l=$(RT)/lib/wcrt.l -l=$(NCLL) >$(ST)/$(notdir $(1)).map
endef

selftest-ref: $(ROFLIBS)
	mkdir -p $(ST)/c $(ST)/m $(ST)/defs $(ST)/S $(SX)
	cp $(addprefix $(N9)/,$(N9DEFS) recipes/wildbits/l2/defsfile) $(ST)/defs/
	cp $(STCMDS:%=$(CMDSRC)/%.asm) $(STUSES) $(CMDSRC)/grep.as $(ST)/S/
	$(call cc,$(STSRC)/chk.c,$(ST)/c/chk.r)
	$(call ld,$(SX)/chk,$(ST)/c/chk.r)
	$(call cc,$(EX)/hello.c,$(ST)/c/hello.r)
	$(call ld,$(SX)/hello,$(ST)/c/hello.r)
	for c in $(STCMDS); do \
	    ( cd $(ST) && $(WAS) $(ST)/S/$$c.asm $(DEFINES) --pragma=$(PRAGMOD) -i=$(ST)/defs \
	        -o=$(SX)/$$c >$(ST)/$$c.lst ) || { cat $(ST)/$$c.lst; exit 1; }; done
	cd $(ST) && $(WAS) $(EX)/hello.asm $(DEFINES) --pragma=$(PRAGMOD) -i=$(ST)/defs -o=$(SX)/hey >hey.lst
	cd $(ST) && $(WAS) $(ST)/S/grep.as $(DEFINES) --pragma=$(PRAGOBJ) -i=$(ST)/defs \
	    --defs=$(ROFDIR)/$(CONSTS).l -o=$(ST)/grep.o >grep.lst
	cd $(ST) && $(WLINK) grep.o $(ROFLIBS:%=-l=%) -o=$(SX)/grep >$(ST)/grep.map
	grep selftest $(DEVSYS)/install/README >$(SX)/GO
	$(call cc,$(EX)/make/main.c,$(ST)/m/main.r)
	$(call cc,$(EX)/make/util.c,$(ST)/m/util.r)
	cd $(ST)/m && $(WAS) $(EX)/make/dbl.a -o=$(ST)/m/dbl.r >dbl.lst
	$(call ld,$(SX)/mkdemo,$(ST)/m/main.r $(ST)/m/util.r $(ST)/m/dbl.r)
	cp $(STSRC)/HO $(STSRC)/AO $(STSRC)/MO $(SX)/
	$(MAKE) -s -f GNUmakefile selftest-script

# The script. T: the test's directory on the disk
T	:= /dd/DEV/WDK/TEST
selftest-script:
	@{ echo "* selftest - check the WDK on this machine (D130)"; \
	echo "* Builds a few programs with the WDK and compares each with the one"; \
	echo "* the Linux tools made when it was installed ($(T)/X):"; \
	echo "* PASS or FAIL for each, then a total. The tools' messages and the"; \
	echo "* results are in $(T)/R. -x: a command that fails doesn't stop it."; \
	echo "* Run it as $(T)/selftest; about two minutes."; \
	echo "-x"; \
	echo "date -t"; \
	echo "chd $(T)/S"; \
	echo "$(T)/chk -i"; \
	echo "echo C: wcc"; \
	echo "wcc chk.c -f=$(T)/R/chk >-$(T)/R/chk.o >>-$(T)/R/chk.e"; \
	echo "$(T)/chk chk $(T)/R/chk $(T)/X/chk"; \
	echo "wcc hello.c -f=$(T)/R/hello >-$(T)/R/hello.o >>-$(T)/R/hello.e"; \
	echo "$(T)/chk hello $(T)/R/hello $(T)/X/hello"; \
	echo "$(T)/R/hello >-$(T)/R/HO"; \
	echo "$(T)/chk hello.run $(T)/R/HO $(T)/X/HO"; \
	echo "echo NitrOS9 commands: was with /dd/SYS/n9mod.opt"; \
	for c in $(STCMDS); do \
	    echo "was $$c.asm --args=/dd/SYS/n9mod.opt -o=$(T)/R/$$c >-$(T)/R/$$c.o >>-$(T)/R/$$c.e"; \
	    echo "$(T)/chk $$c $(T)/R/$$c $(T)/X/$$c"; done; \
	echo "echo A module: was"; \
	echo "was hello.asm --args=/dd/SYS/n9mod.opt -o=$(T)/R/hey >-$(T)/R/hey.o >>-$(T)/R/hey.e"; \
	echo "$(T)/chk hello.asm $(T)/R/hey $(T)/X/hey"; \
	echo "attr $(T)/R/hey e pe >-$(T)/R/attr.o >>-$(T)/R/attr.e"; \
	echo "$(T)/R/hey >-$(T)/R/AO"; \
	echo "$(T)/chk hello.asm.run $(T)/R/AO $(T)/X/AO"; \
	echo "echo An object program: was, wlink with NitrOS9's libraries"; \
	echo "was grep.as --args=/dd/SYS/n9obj.opt -o=$(T)/R/grep.r >-$(T)/R/grep.o >>-$(T)/R/grep.e"; \
	echo "wlink $(T)/R/grep.r $(foreach l,$(notdir $(ROFLIBS)),-l=/dd/LIB/$(l)) -o=$(T)/R/grep >-$(T)/R/link.o >>-$(T)/R/link.e"; \
	echo "$(T)/chk grep $(T)/R/grep $(T)/X/grep"; \
	echo "* grep's pattern goes in quotes; it ends with ERROR #115 even when it"; \
	echo "* worked (main's alib, FGETS_NOCR)"; \
	echo "$(T)/R/grep \"selftest\" /dd/DEV/WDK/README >-$(T)/R/GO >>-$(T)/R/GE"; \
	echo "$(T)/chk grep.run $(T)/R/GO $(T)/X/GO"; \
	echo "echo make"; \
	echo "chd $(T)/M"; \
	echo "make >-$(T)/R/make.o >>-$(T)/R/make.e"; \
	echo "$(T)/chk mkdemo $(T)/M/mkdemo $(T)/X/mkdemo"; \
	echo "$(T)/M/mkdemo >-$(T)/R/MO"; \
	echo "$(T)/chk mkdemo.run $(T)/R/MO $(T)/X/MO"; \
	echo "date -t"; \
	echo "$(T)/chk -t"; } >$(ST)/selftest
	@awk 'length > 199 { print "selftest: line " NR " is longer than the shell allows"; bad = 1 } END { exit bad }' $(ST)/selftest
