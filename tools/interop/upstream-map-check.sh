#!/bin/sh
# Checks that docs/upstream-map.md covers upstream ENet and the Blood port.
#
# 1. Every ENET_API function in ENET_DIR/include/enet/enet.h is named in the
#    first cell of a row: a Blood item, or a "Not ported" row with its reason.
# 2. Every `/// Port of` comment under src/ has a row whose first cell names
#    the first C identifier in the comment, whose Blood item cell names the
#    item declared below the comment, and whose Blood file cell is that file.
# 3. Every Blood file named in the map exists.
#
# ENET_DIR must be a git checkout of lsalzman/enet at the commit in
# blenet.UPSTREAM_COMMIT (src/lib.blood); tools/interop/build.sh OUT creates
# one in OUT/enet.
#
# Usage: sh tools/interop/upstream-map-check.sh ENET_DIR
# Exit 0 when the map is complete, 1 when rows are missing, 2 on bad usage or
# a wrong checkout.
set -eu

[ "$#" -eq 1 ] || { echo "usage: $0 ENET_DIR" >&2; exit 2; }
enet_dir="$1"
root=$(CDPATH= cd -- "$(dirname -- "$0")/../.." && pwd)
header="$enet_dir/include/enet/enet.h"
map=docs/upstream-map.md

[ -f "$header" ] || { echo "$0: $header not found" >&2; exit 2; }

pinned=$(sed -n 's/^pub const UPSTREAM_COMMIT: str = "\([0-9a-f]*\)"$/\1/p' "$root/src/lib.blood")
[ -n "$pinned" ] || { echo "$0: no UPSTREAM_COMMIT in src/lib.blood" >&2; exit 2; }
head=$(git -C "$enet_dir" rev-parse HEAD 2>/dev/null) || {
    echo "$0: $enet_dir is not a git checkout, so its commit cannot be checked" >&2
    exit 2
}
case "$head" in
    "$pinned"*) ;;
    *)
        echo "$0: $enet_dir is at $head, but the map follows $pinned" >&2
        exit 2
        ;;
esac

cd "$root"
grep -q "\`$pinned\`" "$map" || {
    echo "$map: does not name upstream commit \`$pinned\`" >&2
    exit 1
}

tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT

# Function name of each one-line `ENET_API <type> <name> (...)` declaration.
awk '
    /^[ \t]*ENET_API[ \t]/ {
        p = index($0, "(")
        if (p == 0) { print "unparsed " FNR; next }
        decl = substr($0, 1, p - 1)
        sub(/[ \t*]+$/, "", decl)
        n = split(decl, words, /[ \t*]+/)
        print words[n]
    }
' "$header" > "$tmp/api"

if grep -q '^unparsed ' "$tmp/api"; then
    sed -n 's/^unparsed \(.*\)/enet.h:\1: ENET_API declaration without "(" on the same line/p' "$tmp/api" >&2
    exit 1
fi
api_count=$(wc -l < "$tmp/api" | tr -d ' ')
[ "$api_count" -gt 0 ] || { echo "$0: no ENET_API declarations in $header" >&2; exit 1; }

find src -name '*.blood' | sort > "$tmp/sources"

awk -v map="$map" -v api="$tmp/api" '
    function fail(msg) { print msg > "/dev/stderr"; failed = 1 }

    # Table rows of the map. Cells: 2 C name, 3 C file, 4 Blood item or
    # reason, 5 Blood file.
    FILENAME == map {
        if ($0 !~ /^\|/ || $0 ~ /^\|[ \t]*-/) next
        rows++
        n = split($0, cell, "|")
        c_name[rows] = cell[2]
        item[rows] = (n >= 4) ? cell[4] : ""
        file[rows] = (n >= 5) ? cell[5] : ""
        line[rows] = FNR
        next
    }

    # Sources: a `/// Port of` comment, then doc lines and attributes, then
    # the item it documents.
    FILENAME != map && pending != "" && FILENAME != pending_file {
        fail(pending_file ":" pending_line ": no item after the Port of comment")
        pending = ""
    }
    FILENAME != map && pending == "" && /^[ \t]*\/\/\/ Port of / {
        pending = $0
        pending_line = FNR
        pending_file = FILENAME
        next
    }
    FILENAME != map && pending != "" && /^[ \t]*(\/\/\/|@)/ { next }
    FILENAME != map && pending != "" {
        check_port(pending, pending_file, pending_line, $0)
        pending = ""
        next
    }

    function check_port(comment, src, at, decl,    text, c, name, i) {
        ports++
        text = substr(comment, index(comment, "Port of ") + 8)
        if (!match(text, /(enet_[a-z0-9_]+|ENet[A-Za-z0-9]+|ENET_[A-Z0-9_]+)/)) {
            fail(src ":" at ": no C identifier in the Port of comment")
            return
        }
        c = substr(text, RSTART, RLENGTH)

        sub(/^[ \t]*/, "", decl)
        sub(/^(pub|priv)[ \t]+/, "", decl)
        sub(/^linear[ \t]+/, "", decl)
        if (!match(decl, /^(fn|struct|enum|const|type|trait)[ \t]+/)) {
            fail(src ":" at ": no item after the Port of comment")
            return
        }
        decl = substr(decl, RLENGTH + 1)
        if (!match(decl, /^[A-Za-z0-9_.]+/)) {
            fail(src ":" at ": cannot read the name of the item after the Port of comment")
            return
        }
        name = substr(decl, 1, RLENGTH)

        for (i = 1; i <= rows; i++) {
            if (index(c_name[i], "`" c "`") == 0) continue
            if (index(file[i], "`" src "`") == 0) continue
            if (index(item[i], "." name "`") == 0 && index(item[i], "`" name "`") == 0) continue
            return
        }
        fail(src ":" at ": no row for " c " -> " name " in " src)
    }

    END {
        if (pending != "") fail(pending_file ":" pending_line ": no item after the Port of comment")

        while ((getline api_name < api) > 0) {
            apis++
            found = 0
            for (i = 1; i <= rows; i++) {
                if (index(c_name[i], "`" api_name "`") > 0) { found = 1; break }
            }
            if (!found) fail(map ": no row for ENET_API function " api_name)
        }
        close(api)

        for (i = 1; i <= rows; i++) {
            if (!match(file[i], /`src\/[^`]+`/)) continue
            path = substr(file[i], RSTART + 1, RLENGTH - 2)
            if ((getline probe < path) < 0) fail(map ":" line[i] ": " path " does not exist")
            close(path)
        }

        if (failed) exit 1
        printf "ok: %d ENET_API functions and %d Port of comments have rows in %s\n", apis, ports, map
    }
' "$map" $(cat "$tmp/sources")
