# Upstream ENet interop tools

Builds and runs tools linked against upstream `lsalzman/enet` commit `5aa1b68` for wire-level testing and vector generation.

## Files

- `build.sh OUT_DIR`: clones `https://github.com/lsalzman/enet.git` at `5aa1b68` into `OUT_DIR/enet` (if absent), builds `libenet.a`, `enet_peer`, `record_vectors`, and `rc_vectors` into `OUT_DIR/bin`. On Windows (Git Bash), compiles `win32.c`, links `ws2_32` and `winmm`, outputs `.exe` binaries (`enet_peer.exe`, `rc_vectors.exe`), and skips POSIX-only `record_vectors.c`; `libenet.a` is built when `ar` or `llvm-ar` is available.
- `smoke.sh BIN_DIR`: runs `enet_peer` server/client loopback tests in `plain` and `--crc --rc` modes; exits 0 when both report `small=1 big=1` and `disconnected=1`.
- `enet_peer.c`: echo server and client harness (`server PORT [--crc] [--rc]` / `client HOST PORT [--crc] [--rc]`).
- `record_vectors.c`: records bidirectional wire datagrams over a loopback UDP relay into `testdata/enet-1.3.18/`.
- `rc_vectors.c`: generates fixed range coder vectors into `testdata/range-coder/`.

## Usage

```sh
OUT="$(mktemp -d)"
tools/interop/build.sh "$OUT"
tools/interop/smoke.sh "$OUT/bin"
"$OUT/bin/record_vectors" testdata/enet-1.3.18
"$OUT/bin/rc_vectors" testdata/range-coder
```

Override the compiler or archiver with `CC` and `AR`, and smoke ports with `PLAIN_PORT` and `CRC_RC_PORT`.
