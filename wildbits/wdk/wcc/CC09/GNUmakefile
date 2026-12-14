-include local.make

DCCDIR	?= $(HOME)/.wcc
# Step 33 (D72): K&R C, built as C89 on any host (Linux, macOS, a Pi,
# cygwin), 64-bit by default; HOSTARCH=-m32 builds the 32-bit test copy.
# STRICT makes the mistakes that break a 64-bit build errors everywhere.
HOSTARCH ?=
# clang (macOS's cc) warns at every K&R declaration that C23 would read
# "()" as no arguments; gnu89 reads it as K&R, as the 6809 does. Only
# clang gets the switch (an older clang doesn't know it, a gcc complains).
CLANG	:= $(shell $(CC) -dM -E - </dev/null 2>/dev/null | grep -c __clang__)
CSTD	= -std=gnu89 $(if $(filter-out 0,$(CLANG)),-Wno-unknown-warning-option -Wno-deprecated-non-prototype)
STRICT	= -Werror=implicit-function-declaration -Werror=int-conversion \
	  -Werror=int-to-pointer-cast -Werror=pointer-to-int-cast \
	  -Werror=incompatible-pointer-types

CFLAGS	= -g $(HOSTARCH) $(CSTD) -fsigned-char -DFUNCNAME -DUNIX -DPTREE -DPROF -DREGCONTS \
	-Wall -Wno-implicit-int -Wno-parentheses -Wno-return-type \
	-Wno-char-subscripts $(STRICT) \
	-DCKEYSFILE=\"$(DCCDIR)/ckeys\" -DMSGFILE=\"$(CURDIR)/wcc68.msg\"

LDFLAGS = $(HOSTARCH) -g -lm

BINARY	= wcc68
CKEYS	= ckeys
# This is a nifty hack, 'wildcard' expands to files that exist...
DEPS	= cj.h msgs.h bank.h ir.h GNUmakefile $(wildcard local.make)
OBJS	= bool.o build.o cmain.o codgen.o declare.o floats.o get.o inits.o \
	lex.o local.o longs.o misc.o optim.o prtree.o regscont.o stats.o tb.o \
	tranexp.o fp6809.o symdb.o bank.o

$(BINARY):	$(OBJS) wcc68.msg
	$(CC) -o $@ $(OBJS) $(LDFLAGS) 


clean:
	rm -f $(BINARY) *.o

install: $(BINARY) $(CKEYS)
	install -D -t $(HOME)/bin $(BINARY)
	chmod 0600 ckeys
	install -D -t $(DCCDIR) ckeys

uninstall:
	-rm $(HOME)/bin/$(BINARY)
	-rm $(DCCDIR)/ckeys

$(OBJS) : $(DEPS)

.PHONY: clean install uninstall

# wcc68's message texts, one per line, from the comments in msgs.h (the
# native wcc68 reads them from /dd/SYS/wcc68.msg)
wcc68.msg: msgs.h
	sed -n 's|^#define M_[A-Z0-9_]* *"\\[0-7]*" /\* \(.*\) \*/$$|\1|p' $< >$@
