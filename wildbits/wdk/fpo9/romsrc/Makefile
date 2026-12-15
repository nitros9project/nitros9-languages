TARGET = fp09.bin
REFERENCE = ../ROM/Float09.bin
LISTING = fp09.lst
SRCS = frnbak.s equates.s macros.s getput.s procs.s \
       check.s notrap.s rndexep.s outs.s intflt.s comp.s \
       compare.s dispat.s fmuldv.s frmsqt.s ins.s utilio.s \
       fads.s util.s mvabsneg.s endit.s

all: $(TARGET)

$(TARGET): $(SRCS) Makefile
	lwasm --6809 --format=rawrel --listcol=0,10,20,40 --list=$(LISTING) --output=$(TARGET) frnbak.s

verify: $(TARGET)
	cmp $(TARGET) $(REFERENCE) && echo "MATCH: Binary identical to ROM" || \
	(echo "MISMATCH: Differences found"; \
	 xxd $(TARGET) > /tmp/fp09_new.hex; \
	 xxd $(REFERENCE) > /tmp/fp09_ref.hex; \
	 diff /tmp/fp09_new.hex /tmp/fp09_ref.hex | head -40)

hexdiff: $(TARGET)
	@xxd $(TARGET) > /tmp/fp09_new.hex
	@xxd $(REFERENCE) > /tmp/fp09_ref.hex
	diff /tmp/fp09_new.hex /tmp/fp09_ref.hex | head -80

clean:
	rm -f $(TARGET) $(LISTING)

.PHONY: all verify hexdiff clean
