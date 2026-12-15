# As CC09-bank16, with blocks filled only to 7,424 bytes (SHORTWIN), as
# when the window is at $E000 (D69). Test build for bank.c's BlkLim.
vpath %.c ../CC09
vpath %.h ../CC09
include ../CC09/GNUmakefile
CFLAGS += -DBANKWIN -DSYMSTATS -DFIELD16 -DSHORTWIN -I../CC09 -UMSGFILE -DMSGFILE=\"$(abspath ../CC09)/wcc68.msg\"
DEPS := $(addprefix ../CC09/,cj.h msgs.h bank.h)
