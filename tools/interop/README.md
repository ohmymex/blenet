# ENet interop tools

Run the C reference peer against itself on loopback. The build checks out
https://github.com/lsalzman/enet at `5aa1b68` in `$OUT/enet`.

```sh
OUT="$(mktemp -d)"
sh tools/interop/build.sh "$OUT"
blood build blenet_peer.main -o "$OUT/bin/blenet_peer"
sh tools/interop/smoke.sh "$OUT/bin"
sh tools/interop/matrix.sh "$OUT/bin" --require-blenet
sh tools/interop/matrix.sh "$OUT/bin" --require-blenet --faults
```

Set `CC` and `AR` to override the compiler and archiver. On Windows, use Git
Bash. The build compiles `win32.c`, links `ws2_32` and `winmm`, and produces
`enet_peer.exe`, `relay.exe` and `rc_vectors.exe`. Without `ar` or `llvm-ar`
it links the objects directly. Only the Unix build includes `record_vectors`.

## Matrix

```text
sh tools/interop/matrix.sh BIN_DIR [--faults] [--require-blenet] [--only SUBSTR]
```

Each mode (`plain`, `crc`, `rc`, `crc-rc`) runs all client and server
combinations of `enet_peer` and `blenet_peer`. Rows that need a missing
`blenet_peer` or `blenet_peer.exe` print `SKIP`. Use `--require-blenet` to
fail those rows. A failed row prints the peer and relay logs and makes the
script exit 1. When set, `GITHUB_STEP_SUMMARY` receives a Markdown table.

Without faults, the matrix checks both peers' logs for a handshake, all four
messages, their channels and flags, and a disconnect. It also runs `later`
and `now` in plain mode for each pair that includes the C peer. The smoke
script runs just the C pair in plain and combined modes on ports
`PLAIN_PORT` (17191) and `CRC_RC_PORT` (17192).

With `--faults`, the relay drops 5% of incoming datagrams and duplicates 5%
of the survivors. Each copy waits 5 to 25 ms. The client must receive the
two reliable echoes and all 200 burst messages exactly once, in order per
channel. Each run must show drops, duplicates and reordering. The client
waits up to 35000 ms for disconnect. If the final ACK is lost, the server
has already reset the peer, so the client's timeout event also counts.

Row `k` starts at zero. Its server uses `MATRIX_PORT + 2*k` (base 17300),
its relay uses the next port and its seed is `MATRIX_SEED + k` (base 1).
`--only` matches a literal substring of the row name and preserves row
numbers. Use a different base port for concurrent runs.

```sh
MATRIX_PORT=18000 MATRIX_SEED=7 sh tools/interop/matrix.sh "$OUT/bin" \
    --faults --only 'crc-rc enet_peer->enet_peer'
```

## Reference peer

```text
enet_peer server PORT [--crc] [--rc]
enet_peer client HOST PORT [--crc] [--rc] [--burst N] [--wait-ms N] [--disconnect graceful|later|now]
```

Use the same options on both peers for CRC32 (`--crc`) and the range coder
(`--rc`). The server echoes each packet on its original channel, retaining
the reliable and unsequenced flags. The client sends `hello, blenet` and a
5000-byte fragmented packet reliably on channel 0, then `unreliable` and
`unsequenced` on channel 1.

`--burst N` adds N reliable messages. Message `i` starts at zero, uses
channel `i % 2` and contains a big-endian 32-bit index followed by byte
`(i * 31 + k * 7) & 255` at each offset `k >= 4`. Every tenth message is
3000 bytes long. The others are 16 bytes.

The client allows 5000 ms to connect, 5000 ms for reliable echoes and
3000 ms to disconnect. `--wait-ms` overrides the latter two limits. After
the last reliable echo the client listens for another 200 ms. Loss of
unreliable or unsequenced echoes does not change the client exit status.
`graceful` is the default. `later` drains queued sends first and `now`
returns without waiting for a local disconnect event.

## Fault relay

```text
relay LISTEN_PORT TARGET_HOST TARGET_PORT [--seed N] [--drop PERMILLE] [--dup PERMILLE] [--delay-ms N] [--jitter-ms N]
```

Point one client at the relay. A single UDP socket forwards datagrams to
the target and sends replies to the last client. The default seed is 1.
All fault settings default to zero. Drop and duplicate probabilities use
parts per thousand. Each copy draws its own jitter between zero and the
configured maximum, inclusive. The relay sends in deadline order and
breaks ties by arrival order. At 4096 pending datagrams it counts excess
copies as dropped.

The relay prints changed counters at most once every 250 ms. `reordered`
counts sends overtaken by a later arrival in the same direction. The seed
repeats the random draws, but OS scheduling can change datagram arrival
order and retransmissions.

## Regenerate vectors

```sh
"$OUT/bin/record_vectors" testdata/enet-1.3.18
"$OUT/bin/rc_vectors" testdata/range-coder
```
