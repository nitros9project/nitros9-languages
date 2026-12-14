#	makefile for 6809 C compiler
RDIR    =
ODIR    = ...../Source/Compiler/driver
CFLAGS  = -s2
LFLAGS  = -e1 -n=$(PROG) -ls
PROG    = wcc
FILES   = wcc.c
HELPDIR = /DD/SYS/HELP

$(PROG): $(FILES) wcc.h Makefile
    $(CC) $(FILES) $(CFLAGS) $(LFLAGS) -f=$(ODIR/)$(PROG)

install: $(PROG)
    attr $(PROG) e
    copy -rw=/DD/CMDS $(PROG)

clean:
    -:del $(RDIR/)*.r cstr.* ctmp.* $(PROG)
