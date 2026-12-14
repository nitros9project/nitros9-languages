# modjoin, the Linux build (D129): K&R C as the other tools (wlink/GNUmakefile)

HOSTARCH ?=
CLANG	:= $(shell $(CC) -dM -E - </dev/null 2>/dev/null | grep -c __clang__)
CSTD	= -std=gnu89 $(if $(filter-out 0,$(CLANG)),-Wno-unknown-warning-option -Wno-deprecated-non-prototype)
STRICT	= -Werror=implicit-function-declaration -Werror=int-conversion \
	  -Werror=int-to-pointer-cast -Werror=pointer-to-int-cast \
	  -Werror=incompatible-pointer-types
CFLAGS	= -g $(HOSTARCH) $(CSTD) -fsigned-char -Wno-implicit-int $(STRICT)
LFLAGS	= $(HOSTARCH)

modjoin: modjoin.o
	$(CC) $(LFLAGS) -o $@ modjoin.o

clean:
	-rm modjoin modjoin.o
