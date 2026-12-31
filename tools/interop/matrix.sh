#!/bin/sh
set -eu

usage() {
    echo "usage: $0 BIN_DIR [--faults] [--require-blenet] [--only SUBSTR]"
    exit "$1"
}

[ "$#" -gt 0 ] || usage 2 >&2
case "$1" in -h|--help) usage 0 ;; esac
bin=$1
shift
faults=0
required=0
only=
while [ "$#" -gt 0 ]; do
    case "$1" in
        -h|--help) usage 0 ;;
        --faults) faults=1 ;;
        --require-blenet) required=1 ;;
        --only) [ "$#" -ge 2 ] || usage 2 >&2; shift; only=$1 ;;
        *) usage 2 >&2 ;;
    esac
    shift
done

base=${MATRIX_PORT:-17300}
seed=${MATRIX_SEED:-1}
case "$base" in 0*|*[!0-9]*) usage 2 >&2 ;; esac
case "$seed" in 0?*|*[!0-9]*) usage 2 >&2 ;; esac
[ "$base" -le 65493 ] && [ "$seed" -le 9223372036854775792 ] || usage 2 >&2

executable() {
    if [ -x "$bin/$1" ]; then
        printf '%s\n' "$bin/$1"
    elif [ -x "$bin/$1.exe" ]; then
        printf '%s\n' "$bin/$1.exe"
    fi
}

enet=$(executable enet_peer)
blenet=$(executable blenet_peer)
relay=$(executable relay)
logs=$(mktemp -d)
server_pid=
relay_pid=
stop_row() {
    for pid in $relay_pid $server_pid; do
        kill "$pid" 2>/dev/null || true
        wait "$pid" 2>/dev/null || true
    done
    server_pid=
    relay_pid=
}
trap 'stop_row; rm -rf "$logs"' EXIT
trap 'exit 1' HUP INT TERM

# Native Windows peers write CRLF even when Git Bash redirects stdout.
cr=$(printf '\r')
has_line() {
    grep -Eq "^$2${cr}?$" "$logs/$1"
}

wait_line() {
    attempts=$4
    until has_line "$1" "$2"; do
        [ "$attempts" -gt 0 ] && kill -0 "$3" 2>/dev/null || return 1
        sleep 0.1
        attempts=$((attempts - 1))
    done
}

check_echoes() {
    has_line client 'small=1 big=1 unreliable=1 unsequenced=1 disconnected=1' &&
    wait_line server 'disconnect peer=[0-9]+' "$server_pid" 20 &&
    has_line server 'connect peer=[0-9]+' &&
    has_line server 'recv ch=0 len=13 flags=1' &&
    has_line server 'recv ch=0 len=5000 flags=1' &&
    has_line server 'recv ch=1 len=10 flags=0' &&
    has_line server 'recv ch=1 len=11 flags=2'
}

check_faults() {
    has_line client 'burst=200/200 order=ok dup=0' &&
    has_line client 'small=1 big=1 unreliable=[01] unsequenced=[01] disconnected=1' || return 1
    stats='stats forwarded=[1-9][0-9]* dropped=[1-9][0-9]* duplicated=[1-9][0-9]* reordered=[1-9][0-9]*'
    wait_line relay "$stats" "$relay_pid" 10 || return 1
    grep '^stats ' "$logs/relay" | tail -n 1 | grep -Eq "^${stats}${cr}?$"
}

run_row() {
    if [ -z "$client" ] || [ -z "$server" ]; then
        echo "missing peer in $bin" >&2
        return 1
    fi
    port=$((base + 2 * k))
    "$server" server "$port" "$@" >"$logs/server" 2>&1 &
    server_pid=$!
    wait_line server "listening $port" "$server_pid" 50 || return 1
    if [ "$faults" -eq 1 ]; then
        if [ -z "$relay" ]; then
            echo "missing relay in $bin" >&2
            return 1
        fi
        target=$port
        port=$((port + 1))
        "$relay" "$port" 127.0.0.1 "$target" --seed "$((seed + k))" \
            --drop 50 --dup 50 --delay-ms 5 --jitter-ms 20 >"$logs/relay" 2>&1 &
        relay_pid=$!
        wait_line relay "relay listening $port" "$relay_pid" 50 || return 1
        set -- "$@" --burst 200 --wait-ms 35000
    elif [ -n "$disconnect" ]; then
        set -- "$@" --disconnect "$disconnect"
    fi
    "$client" client 127.0.0.1 "$port" "$@" >"$logs/client" 2>&1 || return 1
    has_line client connected || return 1
    if [ "$faults" -eq 1 ]; then check_faults; else check_echoes; fi
}

passed=0
failed=0
skipped=0
k=-1
summary=${GITHUB_STEP_SUMMARY:-}
if [ -n "$summary" ]; then
    printf '\n| Result | Mode | Client to server | Faults |\n|---|---|---|---|\n' >>"$summary"
fi

row() {
    # Filtering or skipping a row must not change the ports or seeds of later rows.
    k=$((k + 1))
    pair="$1->$2${disconnect:+/$disconnect}"
    label="$mode $pair"
    case "$label" in *"$only"*) ;; *) return 0 ;; esac
    client=$enet
    server=$enet
    if [ "$1" = blenet ]; then client=$blenet; fi
    if [ "$2" = blenet ]; then server=$blenet; fi

    if [ -z "$blenet" ] && [ "$required" -eq 0 ] && { [ "$1" = blenet ] || [ "$2" = blenet ]; }; then
        status=SKIP
        skipped=$((skipped + 1))
    else
        shift 2
        : >"$logs/server"
        : >"$logs/client"
        : >"$logs/relay"
        if run_row "$@"; then
            status=PASS
            passed=$((passed + 1))
        else
            status=FAIL
            failed=$((failed + 1))
        fi
        stop_row
    fi
    echo "$status $label"
    if [ "$status" = FAIL ]; then
        for side in server client relay; do
            if [ -s "$logs/$side" ]; then
                echo "[$side]" >&2
                cat "$logs/$side" >&2
            fi
        done
    fi
    if [ -n "$summary" ]; then
        printf '| %s | %s | %s | %s |\n' "$status" "$mode" "$pair" "$faults" >>"$summary"
    fi
}

pairs() {
    row enet_peer enet_peer "$@"
    row blenet enet_peer "$@"
    row enet_peer blenet "$@"
    if [ -z "$disconnect" ]; then row blenet blenet "$@"; fi
}

disconnect=
mode=plain; pairs
mode=crc; pairs --crc
mode=rc; pairs --rc
mode=crc-rc; pairs --crc --rc
if [ "$faults" -eq 0 ]; then
    mode=plain
    for disconnect in later now; do pairs; done
fi

echo "matrix: $passed passed, $failed failed, $skipped skipped"
if [ "$((passed + failed + skipped))" -eq 0 ]; then
    echo "no rows matched '$only'" >&2
    exit 2
fi
[ "$failed" -eq 0 ]
