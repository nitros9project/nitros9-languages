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
CFLAGS	= -g $(HOSTARCH) $(CSTD) -fsigned-char -Wno-implicit-int $(STRICT)
LFLAGS	= $(HOSTARCH)
#CC = c3

OBJS	= \
	rlink_main.o \
	globals.o \
	rl_02.o \
	rl_03.o \
	misc.o \
	rl_05.o \
	util.o \
	lwsel.o \
	bigbuf.o

wlink: $(OBJS)
	$(CC) $(LFLAGS) -o $@ $(OBJS)

# Every object depends on the headers: a struct size change (e.g. SYMLEN)
# must rebuild everything, or the objects disagree about layouts.
$(OBJS): rlink.h rof.h module.h types.h proto.h

clean:
	-rm wlink $(OBJS)
