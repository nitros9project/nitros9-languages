#!/bin/sh
# check/sums.sh - SHA-256 of the F256 tools and C libraries (make check,
# step 33). sha256sum on Linux and cygwin, shasum on macOS. Only the sum
# is taken from their output (cygwin's sha256sum writes "SUM *FILE", the
# others "SUM  FILE"); the line is always "SUM  FILE".
if command -v sha256sum >/dev/null 2>&1; then
    sum="sha256sum"
else
    sum="shasum -a 256"
fi
for f in native/bin/make native/bin/modjoin native/bin/was native/bin/wcc native/bin/wcc68p1 \
         native/bin/wcc68p2 native/bin/wco68 native/bin/wcpp native/bin/wlink \
         wcc/rt/lib/wcstart.r wcc/rt/lib/wcrt.l ncl/lib/n9c.l fpo9/FPO9; do
    h=$($sum "$f") || exit 1
    echo "${h%% *}  $f"
done
