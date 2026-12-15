# fpo9 - FPO9, Motorola's MC6839 floating-point package as an OS-9 module
# (README.md), assembled from src/ with devsys's own was: no Python, no
# lwasm, no network. The top-level GNUmakefile runs it after the Linux
# tools; check/sums holds FPO9's SHA-256 (make check).
#
#   make -f GNUmakefile          fpo9/FPO9 (8,192 bytes, the ROM's image)
#   make -f GNUmakefile verify   also compare it with the ROM's SHA-256
#
# src/ is generated from romsrc/ by expand.py; the build never runs it.

WAS	?= ../was/build/unix/was
# Float09.bin, the MC6839 ROM (nfp09's ROM/Float09.bin at 637ae13)
ROMSUM	= c5332caac4cda960d240b059b6fccc9f450140ce94a0ebf5893c1f8f0fb83813

FPO9: $(wildcard src/*.s) GNUmakefile
	cd src && $(abspath $(WAS)) frnbak.s --lwasm -o=../FPO9

verify: FPO9
	@if command -v sha256sum >/dev/null 2>&1; then s=sha256sum; \
	 else s="shasum -a 256"; fi; \
	 h=$$($$s FPO9); h=$${h%% *}; \
	 if [ "$$h" = "$(ROMSUM)" ]; then echo "FPO9: identical to the MC6839 ROM"; \
	 else echo "FPO9: DIFFERENT from the MC6839 ROM ($$h)"; exit 1; fi

clean:
	-rm -f FPO9

.PHONY: verify clean
