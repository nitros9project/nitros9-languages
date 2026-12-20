#!/bin/sh
# statics.sh - a C `static` stays local to its file under the lwasm/lwlink
# back end.  c3 marks a global label with a trailing colon, as RMA does, and
# c3lw.awk must export only those.  When it exported every label, a library
# file's `static parse` (pwent.c) bound c3optx's calls to its own `parse`.
# Runs on the host with the c3 unix build and the runtime from this tree.
set -u
here=$(CDPATH= cd -- "$(dirname "$0")" && pwd)
c3lw=$here/../c3lw
dir=$(mktemp -d)
trap 'rm -rf "$dir"' EXIT
cd "$dir" || exit 2
fails=0

pass() { echo "ok   $1"; }
fail() { echo "FAIL $1"; fails=$((fails + 1)); }

cat > lib.c <<'EOF'
static int which() { return 1; }
static int count;
int gcount;
int libfunc() { count++; gcount++; return which(); }
EOF
cat > user.c <<'EOF'
extern int which();
main() { exit(which()); }
EOF

"$c3lw" -S -o lib.s lib.c >/dev/null || exit 2
exports=$(awk '$1 == "export" { print $2 }' lib.s | sort | tr '\n' ' ')
if [ "$exports" = "gcount libfunc " ]; then
	pass "only the globals are exported"
else
	fail "exports are '$exports', wanted 'gcount libfunc '"
fi

"$c3lw" -c -o lib.o lib.c >/dev/null || exit 2
"$c3lw" -c -o user.o user.c >/dev/null || exit 2
if lwlink --format=os9 -s "$here/../os9c3.ld" -o user "$here/../crt0.o" \
	user.o lib.o "$here/../fpdummy.o" "-L$here/.." -lc3 -lc3lw >link.log 2>&1; then
	fail "another file's static resolved a reference to its name"
else
	pass "another file cannot reach a static"
fi
[ "$fails" -eq 0 ]
