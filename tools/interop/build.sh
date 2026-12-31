#!/bin/sh
set -eu

if [ "$#" -ne 1 ]; then
    echo "usage: $0 OUT_DIR" >&2
    exit 2
fi

OUT_DIR="$1"
SCRIPT_DIR=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
ENET_REPO="https://github.com/lsalzman/enet.git"
ENET_COMMIT="5aa1b68"
CC="${CC:-clang}"
AR="${AR:-ar}"

mkdir -p "$OUT_DIR/obj" "$OUT_DIR/bin"

if [ ! -d "$OUT_DIR/enet/.git" ]; then
    git clone "$ENET_REPO" "$OUT_DIR/enet"
fi
git -C "$OUT_DIR/enet" checkout --detach "$ENET_COMMIT"

INC="$OUT_DIR/enet/include"
CFLAGS="-O2 -Wall -Wextra -DHAS_SOCKLEN_T -DHAS_POLL -DHAS_GETADDRINFO -DHAS_GETNAMEINFO -DHAS_FCNTL"

OBJS=""
for src in callbacks compress host list packet peer protocol unix; do
    obj="$OUT_DIR/obj/$src.o"
    # shellcheck disable=SC2086
    "$CC" $CFLAGS -I"$INC" -c "$OUT_DIR/enet/$src.c" -o "$obj"
    OBJS="$OBJS $obj"
done

LIB="$OUT_DIR/bin/libenet.a"
rm -f "$LIB"
# shellcheck disable=SC2086
"$AR" rcs "$LIB" $OBJS

for tool in enet_peer record_vectors rc_vectors; do
    # shellcheck disable=SC2086
    "$CC" $CFLAGS -I"$INC" "$SCRIPT_DIR/$tool.c" "$LIB" -o "$OUT_DIR/bin/$tool"
done

echo "built libenet.a, enet_peer, record_vectors, rc_vectors in $OUT_DIR/bin"
