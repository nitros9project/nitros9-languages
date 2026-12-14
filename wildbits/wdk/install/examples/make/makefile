* A C program with one function in C (util.c) and one in RMA-style
* assembly (dbl.a). make's rules in /dd/sys/make.default build the .r
* files; only the link is spelled out. "make" builds it in this directory;
* run it by its path (/dd/dev/wdk/ex/m/mkdemo): the shell runs a bare name
* only from /dd/cmds. "make install" links it there too (wlink replaces a
* file that exists, as copy would not).
OBJS = main.r util.r dbl.r

mkdemo: $(OBJS)
    $(LINK) $(OBJS) -f=mkdemo

install: $(OBJS)
    $(LINK) $(OBJS) -f=/dd/cmds/mkdemo
