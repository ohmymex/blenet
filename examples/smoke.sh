#!/bin/sh
# Run echo_server and echo_client against each other over loopback.
set -eu

if [ "$#" -ne 1 ]; then
    echo "usage: $0 BIN_DIR" >&2
    exit 2
fi

BIN_DIR="$1"
PORT="${EXAMPLE_PORT:-17400}"
LOG_DIR=$(mktemp -d)
SRV_LOG="$LOG_DIR/server.log"
CLI_LOG="$LOG_DIR/client.log"
SRV_PID=""
cleanup() {
    if [ -n "$SRV_PID" ]; then
        kill "$SRV_PID" 2>/dev/null || true
        wait "$SRV_PID" 2>/dev/null || true
    fi
    rm -rf "$LOG_DIR"
}
trap cleanup EXIT

# Wait up to 5 seconds for a line in the server log.
wait_for_server() {
    for _ in $(seq 1 50); do
        if grep -q "$1" "$SRV_LOG" 2>/dev/null; then
            return 0
        fi
        sleep 0.1
    done
    echo "server never printed: $1" >&2
    cat "$SRV_LOG" >&2
    return 1
}

"$BIN_DIR/echo_server" "$PORT" >"$SRV_LOG" 2>&1 &
SRV_PID=$!
wait_for_server "^listening on "

status=0
"$BIN_DIR/echo_client" 127.0.0.1 "$PORT" hello >"$CLI_LOG" 2>&1 || status=$?
cat "$CLI_LOG"
if [ "$status" -ne 0 ]; then
    echo "echo_client exited with $status" >&2
    cat "$SRV_LOG" >&2
    exit 1
fi
if ! grep -qx "echo hello" "$CLI_LOG"; then
    echo "echo_client did not print: echo hello" >&2
    exit 1
fi

# The server sends its ACK for the disconnect before it reports the event,
# so the client can exit before the last server line is written.
wait_for_server "^connected 127\.0\.0\.1:"
wait_for_server "^received 5 bytes on channel 0$"
wait_for_server "^disconnected 127\.0\.0\.1:"
cat "$SRV_LOG"
echo "smoke passed"
