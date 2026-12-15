# devsys - build everything with make, a C compiler and the shell
# (step 33, DESIGN.md D72). No Python, no MAME, no CoCoC tree.
#
#   make                 the Linux tools, then the F256 tools and C libraries
#   make check           build the F256 ones from scratch with a fixed date
#                        and compare their SHA-256 sums with check/sums
#   make sums            the same build, writing check/sums (after a change
#                        to the tools or the libraries, on the reference host)
#   make HOSTARCH=-m32   32-bit Linux tools (a test build; make clean first
#                        when switching width)
#   make decls           regenerate the tools' decls.h (needs gcc and Python:
#                        after adding a function or changing a return type)
#
# The Linux tools are the passes the F256 build runs on Linux: was, wlink,
# wcpp, wcc68, wco68 and the wcc driver. native/GNUmakefile then compiles,
# assembles and links the seven F256 tools (native/bin), wcc/rt/GNUmakefile
# wcc's runtime (wcc/rt/lib: wcstart.r, wcrt.l, D115), and ncl/GNUmakefile
# nitros9-c-libs' C library
# (ncl/lib/n9c.l, D106: in devsys their source cloned at ncl/ncl.lock's
# commit into corpus/nitros9-c-libs, so the first build needs git and the
# network; in nitros9-languages the checkout beside it, below),
# and fpo9/GNUmakefile FPO9, the MC6839 floating-point module wcc's doubles
# call, from its source with the Linux was (D131).
# make check passes on any host whose tools give the bytes devsys tested
# on the F256.

HOSTARCH ?=

# Where nitros9-c-libs' source is (D130). In nitros9-languages, where this
# directory is wildbits/wdk, it is the checkout beside nitros9-languages
# (as NitrOS9 finds nitros9-languages), used as it is: nothing is
# downloaded, and its library members are checked first (they must be the
# tested commit's: ncl/order*). In devsys, the clone ncl/fetch.sh keeps at
# ncl/ncl.lock's commit in corpus/ (the first build needs git and the
# network). NCLSRC=DIR FETCH= builds another tree as it is.
ifeq ($(notdir $(abspath ..))/$(notdir $(CURDIR)),wildbits/wdk)
NCLSRC	?= $(abspath ../../../nitros9-c-libs)
FETCH	?=
else
NCLSRC	?= $(CURDIR)/corpus/nitros9-c-libs
FETCH	?= yes
endif
NCLARGS	= NCLSRC=$(NCLSRC) FETCH=$(FETCH)
# without a download, first make sure the tree is there and fits
NCLCHECK = $(if $(FETCH),,@$(MAKE) -s -C install -f GNUmakefile members \
	    NITROS9_C_LIBS_DIR=$(NCLSRC) WHO=wdk)
HOSTDIRS := was/build/unix wlink wcc/CPP wcc/CC09 wcc/COpt wcc/driver modjoin
# The time every ROF header gets in make check and make sums (was reads
# SOURCE_DATE_EPOCH): 2000-01-01 00:00 UTC
EPOCH	:= 946684800

.PHONY: all host native check sums clean decls install

all: native

host:
	@for d in $(HOSTDIRS); do \
	    $(MAKE) -C $$d -f GNUmakefile HOSTARCH=$(HOSTARCH) || exit 1; \
	done

native: host
	$(NCLCHECK)
	$(MAKE) -C native -f GNUmakefile $(NCLARGS)
	$(MAKE) -C ncl -f GNUmakefile $(NCLARGS)
	$(MAKE) -C fpo9 -f GNUmakefile verify

# A clean F256 build with the fixed date and no topslot.py (Python)
fresh: host
	rm -rf native/obj native/bin wcc/rt/obj wcc/rt/lib ncl/obj ncl/lib
	$(NCLCHECK)
	SOURCE_DATE_EPOCH=$(EPOCH) $(MAKE) -C native -f GNUmakefile TOPSLOT= $(NCLARGS)
	SOURCE_DATE_EPOCH=$(EPOCH) $(MAKE) -C ncl -f GNUmakefile $(NCLARGS)
	rm -f fpo9/FPO9
	$(MAKE) -C fpo9 -f GNUmakefile verify
.PHONY: fresh

check: fresh
	@sh check/sums.sh >check/sums.new
	@if cmp -s check/sums check/sums.new; then \
	    echo "make check: identical: the F256 tools and C libraries are the tested ones"; \
	    rm -f check/sums.new; \
	else \
	    echo "make check: DIFFERENT (expected, then this host):"; \
	    diff check/sums check/sums.new; \
	    exit 1; \
	fi

sums: fresh
	sh check/sums.sh >check/sums
	@echo "check/sums written"

# The WDK onto a NitrOS9 disk (D130): install/GNUmakefile
#   make install DSK=disk.dsk NITROS9DIR=../nitros9 [PLATFORM=k2|jr2]
# (nitros9-c-libs beside nitros9, or NITROS9_C_LIBS_DIR=)
install:
	@$(MAKE) -s -C install -f GNUmakefile install HOSTARCH=$(HOSTARCH) \
	    $(foreach v,DSK NITROS9DIR N9 NITROS9_C_LIBS_DIR LANGUAGES,$(if $($(v)),$(v)=$(abspath $($(v)))))

clean:
	@for d in $(HOSTDIRS); do $(MAKE) -C $$d -f GNUmakefile clean; done
	rm -rf native/obj native/bin wcc/rt/obj wcc/rt/lib ncl/obj ncl/objf ncl/objg ncl/lib fpo9/FPO9 install/work check/sums.new

# Every function each tool defines, declared (harness/mkdecls.py, D72).
# The flags are the tool's Linux ones that decide what it compiles.
# devsys's tool (not in nitros9-languages' copy).
MKDECLS	= python3 $(CURDIR)/harness/mkdecls.py
decls:
	@test -f harness/mkdecls.py || { echo "make decls: needs devsys's harness/mkdecls.py"; exit 1; }
	cd wcc/CPP && : >decls.h && $(MKDECLS) decls.h "wcpp, the preprocessor" -- \
	    -fsigned-char -Dunix -DUNIX -DDCC -DDEBUG -- \
	    scan.c dues.c eval.c history.c lex.c macros.c main.c misc.c parse.c
	cd wcc/CC09 && : >decls.h && $(MKDECLS) decls.h "wcc68, the compiler pass" -- \
	    -fsigned-char -DFUNCNAME -DUNIX -DPTREE -DPROF -DREGCONTS -- \
	    bool.c build.c cmain.c codgen.c declare.c floats.c get.c inits.c lex.c \
	    local.c longs.c misc.c optim.c prtree.c regscont.c stats.c tb.c \
	    tranexp.c fp6809.c:FP6809 symdb.c bank.c
	cd wcc/COpt && : >decls.h && $(MKDECLS) decls.h "wco68, the optimiser" -- \
	    -fsigned-char -DUNIX -DDEBUG -DCONFDIR=\"x\" -- \
	    main.c parse.c labels.c inst.c optim.c match.c misc.c ctype.c bank.c
	cd wcc/driver && : >decls.h && $(MKDECLS) decls.h "wcc, the compiler driver" -- \
	    -fsigned-char -- wcc.c
