# wcc68 as two passes (step 34, DESIGN.md D74), built from ../CC09's
# sources: wcc68p1 (-DWPASS1) reads the C and writes the intermediate
# file (ir1.c), wcc68p2 reads that and writes the assembly (ir2.c).
#   wcc68p1 -o=f.ir f.i && wcc68p2 -o=f.a f.ir
# gives what wcc68 -o=f.a f.i does, byte for byte.
vpath %.c ../CC09
vpath %.h ../CC09
include ../CC09/GNUmakefile
CFLAGS += -I../CC09 -UMSGFILE -DMSGFILE=\"$(abspath ../CC09)/wcc68.msg\"
DEPS := $(addprefix ../CC09/,cj.h msgs.h bank.h ir.h)

P1	= cmain lex get declare local inits stats build optim misc symdb \
	  bank prtree tb fp6809 ir1
P2	= codgen tranexp bool longs floats regscont misc symdb bank \
	  local prtree tb fp6809 ir2
P1OBJS	= $(addprefix p1/,$(addsuffix .o,$(P1)))
P2OBJS	= $(addprefix p2/,$(addsuffix .o,$(P2)))

all: wcc68p1 wcc68p2

wcc68p1: $(P1OBJS)
	$(CC) -o $@ $(P1OBJS) $(LDFLAGS)
wcc68p2: $(P2OBJS)
	$(CC) -o $@ $(P2OBJS) $(LDFLAGS)

p1/%.o: %.c $(DEPS) | p1
	$(CC) $(CFLAGS) -DWPASS1 -c -o $@ $<
p2/%.o: %.c $(DEPS) | p2
	$(CC) $(CFLAGS) -DWPASS2 -c -o $@ $<
p1 p2:
	mkdir -p $@

clean:
	rm -rf p1 p2 wcc68p1 wcc68p2

.DEFAULT_GOAL := all
.PHONY: all clean
