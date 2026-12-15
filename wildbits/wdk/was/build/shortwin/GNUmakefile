# Test build for D69: build/bankwin with blocks filled only to 7,424
# bytes (-DSHORTWIN), as when F$MapBlk puts the window at $E000. Its
# output must not change: regress.py --current was/build/shortwin/las.

include ../unix/GNUmakefile

CFLAGS += -DBANKWIN -DSHORTWIN
