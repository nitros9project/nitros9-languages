#!/bin/sh
# ncl/fetch.sh DIR - nitros9-c-libs at the commit ncl/ncl.lock pins,
# in DIR (D106). The same clone harness/ncl.py uses (corpus/nitros9-c-libs),
# never edited: clone it if it isn't there, move it to the pinned commit
# if it is elsewhere. Needs git, and the network the first time.
dir=$1
lock=$(dirname "$0")/ncl.lock
set -- $(grep -v '^#' "$lock" | grep . | head -1)
url=$1 commit=$2
if [ ! -d "$dir/.git" ]; then
    git clone -q "$url" "$dir" || exit 1
fi
if [ "$(git -C "$dir" rev-parse HEAD)" != "$commit" ]; then
    git -C "$dir" fetch -q origin
    git -C "$dir" checkout -q --detach "$commit" || exit 1
fi
