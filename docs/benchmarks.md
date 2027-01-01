# Benchmarks

The `bench` workspace member measures the `blenet` engine and codec APIs directly. `blood bench` rejects any matched `bench_*` function that declares `needs`, so these benchmarks do not open sockets through `Host`.

## Scenarios

| Function | What it measures |
|---|---|
| `bench.bench_handshake` | Create two fresh engines (`peer_count: 1`), call `connect`, and pump datagrams until both sides reach `Connected` and drain events. |
| `bench.bench_reliable_small_x100` | Send 100 reliable 32-byte messages over a connected pair and pump delivery, ACKs and events. |
| `bench.bench_reliable_80000` | Send one reliable 80000-byte fragmented message over a connected pair and pump delivery, ACKs and events. |
| `bench.bench_unreliable_1000_peers` | Send one unreliable 16-byte message per peer across 1000 connected peers (one client engine to one server engine) and pump delivery and events. |
| `bench.bench_decode_datagram_32_commands` | Decode a 1392-byte datagram with a sent-time header and 32 `SEND_RELIABLE` commands built once outside the loop. |
| `bench.bench_crc32_1392` | Run `blenet.crc32` over a 1392-byte datagram. |
| `bench.bench_range_coder_1392` | Run `RangeCoder.compress` over 1392 repeating bytes (compresses to 49 bytes) reusing the coder and output buffer. |

`bench/pair_tests.blood` verifies that `pair_connect` and `pair_step` deliver all 100 reliable messages, the 80000-byte fragmented message, and 1000 concurrent peers, that the 32-command datagram is 1392 bytes and decodes into 32 commands with `stop_reason() == .End`, and that the range-coder input compresses below 1392 bytes.

## Commands

```sh
blood test bench
blood test --engine vm bench
blood bench bench --save bench/baselines/macos-arm64
blood bench bench --compare bench/baselines/macos-arm64
```

`blood bench --save PATH` writes a single-line JSON file (`v`, `head`, `target`, `geomean_vs_twin`, `rows` with `batch_ns`, `median_ns`, `p95_ns`, `insts`, `cycles`, `allocs`, `heap_bytes`, `buffer_copies`, `peak_rss_bytes`, and `ck`) alongside an empty `PATH.lock` file. Do not commit the `.lock` file.

## Baselines

### macOS arm64 (`bench/baselines/macos-arm64`)

Recorded on 2026-12-31 with Blood `0.0.28` (`-O3`), macOS `25.6.0`, Apple M4 Pro, on top of commit `26080a4`.

| Benchmark | Median ns/iter | p95 ns/iter | Peak RSS | Instr/iter | Cycles/iter | Allocs/iter | Heap bytes/iter |
|---|---:|---:|---:|---:|---:|---:|---:|
| `bench.bench_crc32_1392` | 2718.6 | 3134.0 | 1.6 MiB | 11159 | 10148 | 0 | 0 |
| `bench.bench_decode_datagram_32_commands` | 220.0 | 236.6 | 1.7 MiB | 4756.7 | 867.3 | 0 | 0 |
| `bench.bench_handshake` | 1010.5 | 1057.0 | 1.8 MiB | 25800 | 4103.9 | 43 | 59280 |
| `bench.bench_range_coder_1392` | 14812 | 15329 | 1.6 MiB | 229799 | 60745 | 0 | 0 |
| `bench.bench_reliable_80000` | 14674 | 15524 | 2.5 MiB | 282212 | 56742 | 4 | 160296 |
| `bench.bench_reliable_small_x100` | 11339 | 11912 | 1.9 MiB | 352377 | 45334 | 200 | 12800 |
| `bench.bench_unreliable_1000_peers` | 139714 | 146408 | 4.6 MiB | 3911839 | 556517 | 2000 | 64000 |

### Linux x86_64

No baseline in the repository yet. Each `bench-linux` run on `main` uploads artifact `bench-linux-x86_64`, for example run `53093305718`; the next section says how it becomes the baseline.

## Regression gate and targets

On macOS arm64, running `blood bench bench --compare bench/baselines/macos-arm64` immediately after saving the baseline exited `0`.

In CI, `bench-linux` runs on pushes to `main` only. It currently saves `$RUNNER_TEMP/linux-x86_64` and uploads it as artifact `bench-linux-x86_64`. Once that artifact is downloaded to `bench/baselines/linux-x86_64` and two consecutive `main` runs pass `--compare` without code changes, the job can switch to `--compare`. If runner noise makes consecutive runs fail, keep `--compare` local and record the reason here.

Per decision D36, no absolute latency or throughput targets are set yet. Any absolute targets wait for user approval after the baselines are recorded.
