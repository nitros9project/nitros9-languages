# devsys: the patterns next to the source, not ~/.dcc (which CoCoC's
# dco68 reads): a change to level?.patterns must reach devsys's dco68 only
DCCDIR	= $(CURDIR)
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
CFLAGS	= -g $(HOSTARCH) $(CSTD) -fsigned-char -DUNIX -DDEBUG -DCONFDIR=\"$(DCCDIR)\" \
	-Wall -Wno-char-subscripts -Wno-implicit-int -Wno-parentheses \
	-Wno-return-type $(STRICT)

LDFLAGS = $(HOSTARCH)

BINARY	= wco68
OBJS    = main.o parse.o labels.o inst.o optim.o match.o misc.o ctype.o bank.o
CONFS=	level1.patterns level2.patterns

$(BINARY):	$(OBJS)
	$(CC) $(LDFLAGS) $(OBJS) -o $@

.PHONY: clean install uninstall

clean:
	rm -f $(BINARY) *.o

install: $(BINARY) $(CKEYS)
	install -D -t $(HOME)/bin $(BINARY)
	install -D -m0600 -t $(DCCDIR) $(CONFS)

uninstall:
	-rm $(HOME)/bin/$(BINARY)
	-rm $(foreach file,$(CONFS),$(DCCDIR)/$(file))
	-rmdir $(DCCDIR)

$(OBJS) : op.h ctype.h actions.h GNUmakefile
