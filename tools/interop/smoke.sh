#!/bin/sh
set -eu

if [ "$#" -ne 1 ]; then
    echo "usage: $0 BIN_DIR" >&2
    exit 2
fi

BIN_DIR="$1"
if [ -x "$BIN_DIR/enet_peer" ]; then
    PEER="$BIN_DIR/enet_peer"
elif [ -x "$BIN_DIR/enet_peer.exe" ]; then
    PEER="$BIN_DIR/enet_peer.exe"
else
    echo "missing executable: $BIN_DIR/enet_peer (or .exe)" >&2
    exit 2
fi

LOG_DIR=$(mktemp -d)
SRV_PID=""
cleanup() {
    if [ -n "$SRV_PID" ]; then
        kill "$SRV_PID" 2>/dev/null || true
        wait "$SRV_PID" 2>/dev/null || true
        SRV_PID=""
    fi
    rm -rf "$LOG_DIR"
}
trap cleanup EXIT

run_mode() {
    mode="$1"
    port="$2"
    shift 2

    srv_log="$LOG_DIR/server-$mode.log"
    cli_log="$LOG_DIR/client-$mode.log"

    "$PEER" server "$port" "$@" >"$srv_log" 2>&1 &
    SRV_PID="$!"

    ready=0
    for _ in $(seq 1 50); do
        if grep -q "listening $port" "$srv_log" 2>/dev/null; then
            ready=1
            break
        fi
        sleep 0.1
    done
    if [ "$ready" -ne 1 ]; then
        echo "[$mode] server failed to listen on $port" >&2
        cat "$srv_log" >&2 || true
        return 1
    fi

    "$PEER" client 127.0.0.1 "$port" "$@" >"$cli_log" 2>&1
    kill "$SRV_PID" 2>/dev/null || true
    wait "$SRV_PID" 2>/dev/null || true
    SRV_PID=""

    cat "$cli_log"
    grep -q "small=1 big=1" "$cli_log"
    grep -q "disconnected=1" "$cli_log"
}

echo "=== smoke: plain ==="
run_mode plain "${PLAIN_PORT:-17191}"
echo "=== smoke: crc+rc ==="
run_mode crc-rc "${CRC_RC_PORT:-17192}" --crc --rc
echo "smoke passed"
