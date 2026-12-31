#!/bin/sh
set -u

usage() {
    echo "usage: $0 LABEL [--remote-server PORT | --remote-client HOST PORT]" >&2
    exit 2
}

is_port() {
    case "$1" in
        ''|0*|*[!0-9]*) return 1 ;;
    esac
    [ "$1" -le 65535 ]
}

if [ "$#" -lt 1 ]; then
    usage
fi

LABEL="$1"
shift
case "$LABEL" in
    ''|*[!A-Za-z0-9._-]*) usage ;;
esac

REMOTE_MODE=""
REMOTE_HOST=""
REMOTE_PORT=""

if [ "$#" -gt 0 ]; then
    case "$1" in
        --remote-server)
            [ "$#" -eq 2 ] || usage
            is_port "$2" || usage
            REMOTE_MODE="server"
            REMOTE_PORT="$2"
            ;;
        --remote-client)
            [ "$#" -eq 3 ] || usage
            [ -n "$2" ] || usage
            is_port "$3" || usage
            REMOTE_MODE="client"
            REMOTE_HOST="$2"
            REMOTE_PORT="$3"
            ;;
        *)
            usage
            ;;
    esac
fi

# Check prerequisites without installing anything.
MISSING=""
BLOOD_VER=""
CC_BIN="${CC:-}"
CC_VER=""

if ! command -v git >/dev/null 2>&1; then
    MISSING="${MISSING} git"
fi

if [ -n "$CC_BIN" ]; then
    if ! command -v "$CC_BIN" >/dev/null 2>&1; then
        MISSING="${MISSING} ${CC_BIN}"
    fi
elif command -v clang >/dev/null 2>&1; then
    CC_BIN="clang"
elif command -v cc >/dev/null 2>&1; then
    CC_BIN="cc"
else
    MISSING="${MISSING} cc"
fi

if ! command -v blood >/dev/null 2>&1; then
    MISSING="${MISSING} blood(0.0.28)"
else
    BLOOD_VER=$(blood --version 2>&1 || true)
    case "$BLOOD_VER" in
        *0.0.28*) ;;
        *) MISSING="${MISSING} blood(0.0.28,found:${BLOOD_VER})" ;;
    esac
fi

if [ -n "$MISSING" ]; then
    echo "missing prerequisites:${MISSING}" >&2
    exit 2
fi

CC_VER=$("$CC_BIN" --version 2>&1 | head -n 1 || true)
ARCH=$(uname -m 2>/dev/null || echo "unknown")
OS_NAME=$(uname -s 2>/dev/null || echo "unknown")
case "$OS_NAME" in
    MINGW*|MSYS*|CYGWIN*|Windows_NT) EXE=".exe" ;;
    *) EXE="" ;;
esac

WSL="no"
if [ -r /proc/version ] && grep -qi microsoft /proc/version 2>/dev/null; then
    WSL="yes"
fi

HOST_RAW=$(hostname -s 2>/dev/null || hostname 2>/dev/null || echo "unknown")
HOST_SAFE=$(printf '%s' "$HOST_RAW" | tr -c 'A-Za-z0-9._-' '_' | sed 's/_*$//')
[ -n "$HOST_SAFE" ] || HOST_SAFE="unknown"
DATE_STAMP=$(date -u +%Y%m%d)
TIMESTAMP=$(date -u +%Y-%m-%dT%H:%M:%SZ)
COMMIT=$(git rev-parse HEAD 2>/dev/null || echo "unknown")
UNAME_ALL=$(uname -a 2>/dev/null || echo "unknown")

REPORT="$PWD/blenet-report-${LABEL}-${HOST_SAFE}-${DATE_STAMP}.txt"
OUT=$(mktemp -d)
LOGS=$(mktemp -d)
SUMMARY="$LOGS/summary.tsv"
DETAILS="$LOGS/details.txt"
: > "$SUMMARY"
: > "$DETAILS"

STEP_INDEX=0
OVERALL_RC=0
SRV_PID=""
TAIL_PID=""
INTERRUPTED=0

cleanup() {
    if [ -n "$TAIL_PID" ]; then
        kill "$TAIL_PID" 2>/dev/null || true
        wait "$TAIL_PID" 2>/dev/null || true
    fi
    if [ -n "$SRV_PID" ]; then
        kill "$SRV_PID" 2>/dev/null || true
        wait "$SRV_PID" 2>/dev/null || true
    fi
    rm -rf "$OUT" "$LOGS"
}

on_int() {
    INTERRUPTED=1
    if [ -n "$SRV_PID" ]; then
        kill "$SRV_PID" 2>/dev/null || true
    fi
}

trap cleanup EXIT
trap on_int INT TERM

record_result() {
    name="$1"
    status="$2"
    rc="$3"
    log_file="$4"
    printf '%s\t%s\t%s\n' "$name" "$status" "$rc" >> "$SUMMARY"
    {
        echo ""
        echo "== $name ($status, exit $rc) =="
        if [ -f "$log_file" ]; then
            tail -n 20 "$log_file"
        fi
    } >> "$DETAILS"
    printf '%-4s %s (exit %s)\n' "$status" "$name" "$rc"
    if [ "$status" != "PASS" ]; then
        OVERALL_RC=1
    fi
}

run_step() {
    name="$1"
    shift
    STEP_INDEX=$((STEP_INDEX + 1))
    step_log="$LOGS/step-${STEP_INDEX}.log"
    if "$@" >"$step_log" 2>&1; then
        record_result "$name" "PASS" 0 "$step_log"
        return 0
    else
        rc=$?
        record_result "$name" "FAIL" "$rc" "$step_log"
        return "$rc"
    fi
}

run_step "blood check" blood check
run_step "blood lint" blood lint
run_step "blood test" blood test
run_step "blood test --engine vm" blood test --engine vm --skip-tag fs,native,sim,live

BUILD_OK=0
if run_step "interop build" env CC="$CC_BIN" sh tools/interop/build.sh "$OUT"; then
    BUILD_OK=1
fi

PEER_OK=0
if run_step "build blenet_peer" blood build blenet_peer.main -o "$OUT/bin/blenet_peer$EXE"; then
    PEER_OK=1
fi

if [ "$BUILD_OK" -eq 1 ] && [ "$PEER_OK" -eq 1 ]; then
    run_step "matrix --require-blenet" sh tools/interop/matrix.sh "$OUT/bin" --require-blenet
    run_step "matrix --require-blenet --faults" sh tools/interop/matrix.sh "$OUT/bin" --require-blenet --faults
else
    STEP_INDEX=$((STEP_INDEX + 1))
    skip_log="$LOGS/step-${STEP_INDEX}.log"
    echo "skipped: interop build or blenet_peer build failed" > "$skip_log"
    record_result "matrix --require-blenet" "FAIL" 1 "$skip_log"
    record_result "matrix --require-blenet --faults" "FAIL" 1 "$skip_log"
fi

if [ "$REMOTE_MODE" = "server" ]; then
    STEP_INDEX=$((STEP_INDEX + 1))
    srv_log="$LOGS/step-${STEP_INDEX}.log"
    if [ "$PEER_OK" -ne 1 ]; then
        echo "skipped: blenet_peer build failed" > "$srv_log"
        record_result "remote server port=$REMOTE_PORT" "FAIL" 1 "$srv_log"
    else
        echo "Open UDP port $REMOTE_PORT in the firewall before connecting a remote client."
        echo "Running blenet_peer server on UDP port $REMOTE_PORT (plain mode). Press Ctrl-C to stop."
        : > "$srv_log"
        "$OUT/bin/blenet_peer$EXE" server "$REMOTE_PORT" >>"$srv_log" 2>&1 &
        SRV_PID=$!
        tail -n +1 -f "$srv_log" &
        TAIL_PID=$!
        wait "$SRV_PID"
        srv_rc=$?
        if [ "$INTERRUPTED" -eq 1 ]; then
            wait "$SRV_PID" 2>/dev/null || true
        fi
        SRV_PID=""
        kill "$TAIL_PID" 2>/dev/null || true
        wait "$TAIL_PID" 2>/dev/null || true
        TAIL_PID=""
        if [ "$INTERRUPTED" -eq 1 ] && grep -q "^listening ${REMOTE_PORT}" "$srv_log" 2>/dev/null; then
            record_result "remote server port=$REMOTE_PORT" "PASS" 0 "$srv_log"
        elif [ "$srv_rc" -eq 0 ]; then
            record_result "remote server port=$REMOTE_PORT" "PASS" 0 "$srv_log"
        else
            record_result "remote server port=$REMOTE_PORT" "FAIL" "$srv_rc" "$srv_log"
        fi
    fi
elif [ "$REMOTE_MODE" = "client" ]; then
    if [ "$BUILD_OK" -eq 1 ]; then
        run_step "remote enet_peer client $REMOTE_HOST:$REMOTE_PORT" \
            "$OUT/bin/enet_peer$EXE" client "$REMOTE_HOST" "$REMOTE_PORT"
    else
        STEP_INDEX=$((STEP_INDEX + 1))
        skip_log="$LOGS/step-${STEP_INDEX}.log"
        echo "skipped: interop build failed" > "$skip_log"
        record_result "remote enet_peer client $REMOTE_HOST:$REMOTE_PORT" "FAIL" 1 "$skip_log"
    fi
    if [ "$PEER_OK" -eq 1 ]; then
        run_step "remote blenet_peer client $REMOTE_HOST:$REMOTE_PORT" \
            "$OUT/bin/blenet_peer$EXE" client "$REMOTE_HOST" "$REMOTE_PORT"
    else
        STEP_INDEX=$((STEP_INDEX + 1))
        skip_log="$LOGS/step-${STEP_INDEX}.log"
        echo "skipped: blenet_peer build failed" > "$skip_log"
        record_result "remote blenet_peer client $REMOTE_HOST:$REMOTE_PORT" "FAIL" 1 "$skip_log"
    fi
fi

{
    echo "blenet platform check report"
    echo "label: $LABEL"
    echo "date: $TIMESTAMP"
    echo "commit: $COMMIT"
    echo "host: $HOST_RAW"
    echo "os: $OS_NAME"
    echo "arch: $ARCH"
    echo "wsl: $WSL"
    echo "uname: $UNAME_ALL"
    echo "blood: $BLOOD_VER"
    echo "cc: $CC_BIN ($CC_VER)"
    if [ -n "$REMOTE_MODE" ]; then
        if [ "$REMOTE_MODE" = "server" ]; then
            echo "remote: server port=$REMOTE_PORT"
        else
            echo "remote: client host=$REMOTE_HOST port=$REMOTE_PORT"
        fi
    else
        echo "remote: none"
    fi
    echo ""
    echo "== /etc/os-release =="
    if [ -r /etc/os-release ]; then
        cat /etc/os-release
    else
        echo "(not present)"
    fi
    echo ""
    echo "== summary =="
    printf '%-44s %-6s %s\n' "STEP" "STATUS" "EXIT"
    while IFS='	' read -r s_name s_status s_rc; do
        printf '%-44s %-6s %s\n' "$s_name" "$s_status" "$s_rc"
    done < "$SUMMARY"
    cat "$DETAILS"
} > "$REPORT"

echo "report: $REPORT"
exit "$OVERALL_RC"
