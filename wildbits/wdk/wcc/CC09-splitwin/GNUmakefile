# The split wcc68 (../CC09-split) with the 6809's single window emulated
# (bank.c BANKWIN), as CC09-bankwin is for the one-pass wcc68: a pointer
# kept across another record's access reads the wrong block here too.
# Step 34: pass 2's label map and symbols are banked (ir2.c).
vpath %.c ../CC09
vpath %.h ../CC09
include ../CC09-split/GNUmakefile
CFLAGS += -DBANKWIN -DSYMSTATS
