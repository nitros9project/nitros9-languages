# Languages and tools for the Wildbits computers only

# wdk (the Wild Development Kit) isn't built by default: it needs the
# nitros9-c-libs checkout beside nitros9-languages. Build it with
# make -C wdk; NitrOS9's l2_next recipe installs it with make -C wdk install.
dirs = basic09-l2
clean_dirs = $(addprefix clean-,$(dirs))

all: $(dirs)

$(dirs):
	$(MAKE) -C $@

clean: $(clean_dirs)

$(clean_dirs):
	$(MAKE) -C $(patsubst clean-%,%,$@) clean

.PHONY: all clean $(dirs) $(clean_dirs)
