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

case "$(uname -s)" in
    MINGW*|MSYS*|CYGWIN*|Windows_NT)
        IS_WINDOWS=1
        ;;
    *)
        IS_WINDOWS=0
        ;;
esac

# Pass mixed-style paths (C:/...) to native Windows clang when running under Git Bash.
to_cc_path() {
    if [ "$IS_WINDOWS" -eq 1 ] && command -v cygpath >/dev/null 2>&1; then
        cygpath -m "$1"
    else
        printf '%s\n' "$1"
    fi
}

mkdir -p "$OUT_DIR/obj" "$OUT_DIR/bin"

if [ ! -d "$OUT_DIR/enet/.git" ]; then
    git clone "$ENET_REPO" "$OUT_DIR/enet"
fi
git -C "$OUT_DIR/enet" checkout --detach "$ENET_COMMIT"

CC_OUT_DIR=$(to_cc_path "$OUT_DIR")
CC_SCRIPT_DIR=$(to_cc_path "$SCRIPT_DIR")
INC="$CC_OUT_DIR/enet/include"

if [ "$IS_WINDOWS" -eq 1 ]; then
    PLAT_SRC="win32"
    CFLAGS="-O2 -Wall -Wextra -D_CRT_SECURE_NO_WARNINGS -D_WINSOCK_DEPRECATED_NO_WARNINGS"
    LDFLAGS="-lws2_32 -lwinmm"
    EXE=".exe"
    TOOLS="enet_peer rc_vectors"
    if [ -z "${AR:-}" ]; then
        if command -v ar >/dev/null 2>&1; then
            AR="ar"
        elif command -v llvm-ar >/dev/null 2>&1; then
            AR="llvm-ar"
        else
            AR=""
        fi
    fi
else
    PLAT_SRC="unix"
    CFLAGS="-O2 -Wall -Wextra -DHAS_SOCKLEN_T -DHAS_POLL -DHAS_GETADDRINFO -DHAS_GETNAMEINFO -DHAS_FCNTL"
    LDFLAGS=""
    EXE=""
    TOOLS="enet_peer record_vectors rc_vectors"
    AR="${AR:-ar}"
fi

OBJS=""
for src in callbacks compress host list packet peer protocol "$PLAT_SRC"; do
    obj="$CC_OUT_DIR/obj/$src.o"
    # shellcheck disable=SC2086
    "$CC" $CFLAGS -I"$INC" -c "$CC_OUT_DIR/enet/$src.c" -o "$obj"
    OBJS="$OBJS $obj"
done

LIB=""
if [ -n "$AR" ]; then
    LIB="$CC_OUT_DIR/bin/libenet.a"
    rm -f "$OUT_DIR/bin/libenet.a"
    # shellcheck disable=SC2086
    "$AR" rcs "$LIB" $OBJS
    LINK_INPUTS="$LIB"
else
    LINK_INPUTS="$OBJS"
fi

for tool in $TOOLS; do
    # shellcheck disable=SC2086
    "$CC" $CFLAGS -I"$INC" "$CC_SCRIPT_DIR/$tool.c" $LINK_INPUTS $LDFLAGS -o "$CC_OUT_DIR/bin/$tool$EXE"
done

if [ "$IS_WINDOWS" -eq 1 ]; then
    if [ -n "$LIB" ]; then
        echo "built libenet.a, enet_peer.exe, rc_vectors.exe in $OUT_DIR/bin"
    else
        echo "built enet_peer.exe, rc_vectors.exe in $OUT_DIR/bin (no ar/llvm-ar found; skipped libenet.a)"
    fi
else
    echo "built libenet.a, enet_peer, record_vectors, rc_vectors in $OUT_DIR/bin"
fi
