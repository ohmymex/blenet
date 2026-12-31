#!/bin/sh
# Checks that the example code printed in README.md is the code CI builds.
# A ```blood block whose first line is `// examples/<file>.blood` must equal
# that file byte for byte once the marker line is removed. Other ```blood
# blocks are not checked. The README must hold at least one marked block, so
# deleting the examples from it fails too.
#
# Usage: sh tools/ci/readme-snippets.sh [README]
# Exit 0 when every marked block matches, 1 on a mismatch, a missing file, an
# unclosed block or no marked block, 2 on bad usage.
set -eu

root=$(CDPATH= cd -- "$(dirname -- "$0")/../.." && pwd)
[ "$#" -le 1 ] || { echo "usage: $0 [README]" >&2; exit 2; }
readme="${1:-$root/README.md}"
[ -f "$readme" ] || { echo "$0: $readme not found" >&2; exit 2; }

tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT

# Writes marked block N to $tmp/N without its marker and prints "N PATH" at
# its closing fence, or "unclosed PATH" if the README ends first. State 1 is
# the first line of a ```blood block, 2 a marked block, 3 an unmarked one.
awk -v dir="$tmp" '
    state == 0 && $0 == "```blood" { state = 1; next }
    state == 1 && $0 ~ /^\/\/ examples\/[A-Za-z0-9_\/-]+\.blood$/ {
        n++
        out = dir "/" n
        path = substr($0, 4)
        printf "" > out
        state = 2
        next
    }
    state == 1 && $0 == "```" { state = 0; next }
    state == 1 { state = 3; next }
    state == 2 && $0 == "```" { close(out); print n, path; state = 0; next }
    state == 2 { print > out; next }
    state == 3 && $0 == "```" { state = 0; next }
    END { if (state == 2) print "unclosed", path }
' "$readme" > "$tmp/blocks"

status=0
count=0
while read -r n path; do
    if [ "$n" = unclosed ]; then
        echo "$readme: the block for $path has no closing fence" >&2
        status=1
        continue
    fi
    count=$((count + 1))
    if [ ! -f "$root/$path" ]; then
        echo "$readme: block $n names $path, which does not exist" >&2
        status=1
    elif cmp -s "$tmp/$n" "$root/$path"; then
        echo "ok: $path"
    else
        echo "$readme: block $n differs from $path:" >&2
        diff -u "$root/$path" "$tmp/$n" >&2 || true
        status=1
    fi
done < "$tmp/blocks"

if [ "$count" -eq 0 ]; then
    echo "$readme: no \`\`\`blood block starts with a // examples/<file>.blood line" >&2
    exit 1
fi
exit "$status"
