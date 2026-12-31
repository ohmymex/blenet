# ENet 1.3.18 byte-level test vectors

Recorded from unmodified upstream `lsalzman/enet` `1.3.18` (master commit `5aa1b68`) using `tools/interop/record_vectors.c`.

The recorder runs client and server in one process through a lossless non-blocking loopback UDP relay to capture every raw datagram in both directions (`C->S` and `S->C`). Inbound count is cross-checked against `host->intercept` on the server (`c2s == server_intercept` on all 21 files). For compressed datagrams (`C` flag), the recorder calls `enet_range_coder_decompress` read-only solely to print the decode column; the logged hex is always the untouched wire bytes.

## Layout

Three modes (`plain/`, `crc/`, `crc-rc/`), each with seven scenarios (21 files, 150 datagrams total):

| File | Scenario | Notes |
|---|---|---|
| `handshake.txt` | `CONNECT` / `VERIFY_CONNECT` + `ACK` | Upstream coalesces `ACK` + `PING` in datagram 2 |
| `reliable_small.txt` | Reliable 13B `"hello, blenet"` on ch 0 | Echoed + ACKed |
| `reliable_frag_5000.txt` | Reliable 5000B (`i * 31 + 7` mod 256) on ch 0 | Fragmented (4 fragments at MTU 1392), echoed + ACKed |
| `unreliable.txt` | Unreliable 10B `"unreliable"` on ch 1 | Echoed |
| `unsequenced.txt` | Unsequenced 11B `"unsequenced"` on ch 1 | Echoed |
| `ping.txt` | Explicit `enet_peer_ping` + `ACK` | Triggered after handshake drain |
| `disconnect.txt` | `enet_peer_disconnect(peer, 0x42)` + `ACK` | Non-zero `data=0x42` in `DISCONNECT` |

Every file starts with the handshake (`phase=handshake`) so it is self-contained and replayable from byte 0.

## Reproduction

```sh
OUT="$(mktemp -d)"
tools/interop/build.sh "$OUT"
"$OUT/bin/record_vectors" testdata/enet-1.3.18
```

## Format

Lines starting with `#` are metadata (`enet-upstream`, `scenario`, `mode`, `crc`, `rc`, `format`, `nondeterministic`, `summary`). Each datagram line is:

```text
seq dir phase t_ms len hex | decode
```

- `seq`: 0-based datagram index within the scenario.
- `dir`: `C->S` or `S->C`.
- `phase`: `handshake` or the scenario name.
- `t_ms`: monotonic milliseconds relative to scenario start.
- `len`: raw datagram byte length.
- `hex`: exact lowercase wire bytes.
- `decode`: `peer=0x... flags=S|C|SC|- sess=N [sent=0x....] [crc=0x........] [raw_body=N] cmds=[...]`. Command flags: `A` = `ACKNOWLEDGE` (`0x80`), `U` = `UNSEQUENCED` (`0x40`). `crc` is printed in wire (big-endian/network) byte order, matching `enet_crc32`'s output.

## Nondeterministic fields (normalize before byte-exact diffing)

1. `connectID` (`cid` in `CONNECT` and `VERIFY_CONNECT`, 4 bytes at command offset 40, stored in native little-endian order). In `--crc` and `--crc --rc` modes, `connectID` is temporarily placed into the checksum slot when computing CRC32 for post-`CONNECT` peer datagrams, so all `crc` bytes change when `connectID` changes.
2. `sentTime` (2 bytes in the packet header when `S` flag is set, and echoed in `ACK` commands). Also affects `crc` and compressed bytes in `crc-rc`.
3. `session` (2 bits in `rawPeerID` bits 12..13). In these single-connect captures it happened to be `0`, but ENet increments it per peer slot reuse.
4. `t_ms` (monotonic arrival timestamp).
5. In `crc-rc`, any change to `connectID` or `sentTime` changes the compressed command body (when `C` flag is set) and datagram length by 0-2 bytes.
6. `crc` mode reduces effective fragment payload by 4 bytes (MTU 1392 leaves 1360B/fragment vs 1364B/fragment in `plain`).

Recommended test strategy: verify exact decoded fields (ignoring `connectID`, `sentTime`, `t_ms`, and `session` when normalized), verify CRC32 by recomputing against the recorded `hex` plus recorded `connectID`, and verify range coder byte-exactness by compressing the decompressed command body from the same recorded `hex`.
