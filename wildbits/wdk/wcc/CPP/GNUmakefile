-include local.make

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

CFLAGS	= -g $(HOSTARCH) $(CSTD) -fsigned-char -Dunix -DUNIX -DDCC -DDEBUG \
	-Wall -Wno-implicit-int -Wno-parentheses -Wno-return-type $(STRICT)

LDFLAGS = $(HOSTARCH) -g

BINARY	= wcpp
DEPS	= prep.h GNUmakefile $(wildcard local.make)

OBJS	= scan.o dues.o eval.o history.o lex.o macros.o main.o misc.o parse.o

$(BINARY): $(OBJS)
	$(CC) $(LDFLAGS) $(OBJS) -o $@

.PHONY: clean install uninstall

clean:
	-rm -f $(BINARY) *.o

install: $(BINARY)
	install -D -t $(HOME)/bin $(BINARY)

uninstall:	
	-rm $(HOME)/bin/$(BINARY)

$(OBJS): $(DEPS)
