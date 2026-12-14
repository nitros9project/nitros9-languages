# make_rma : makefile to compile the new 6309-compatible "rma"

vpath %.c ../..
vpath %.h ../..

RDIR = RELS
ODIR = .
OBJS = rma_main.o globals.o findcmd.o part3.o registers.o directives.o labels.o \
   numeric.o file_io.o macros.o symtab.o bank.o module.o lwobj.o preload.o sizing.o defsimg.o lwstruct.o

PROTOS = rma_main.c findcmd.c part3.c registers.c directives.c labels.c \
   numeric.c file_io.c macros.c symtab.c bank.c module.c lwobj.c preload.c sizing.c defsimg.c lwstruct.c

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
CFLAGS = $(HOSTARCH) $(CSTD) -g -Wall -fsigned-char $(STRICT)
LFLAGS = $(HOSTARCH)

#LFLAGS = -l=/dd/lib/clib.l -l=/dd/lib/sys.l -M=11 -E=13
#CC	= gcc-3.3

# This file will be named "r63", following the 68xxx - type modules

all: $(OBJS) was

rma_main.o: rma.h rmabase.h
globals.o: rma.h rmabase.h rtables.h

was: $(OBJS) rma.h
	$(CC) $(LFLAGS) $(OBJS) -o was

proto.h: $(PROTOS)
	echo >proto.h
	cproto $(PROTOS) -o proto.z
	mv proto.z proto.h

clean:
	rm -f las *.o
