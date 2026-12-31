# Testing blenet

Run from the package root with Blood 0.0.28. The default runner uses the VM for tape tests and native code for tests that read fixtures.

```sh
blood check
blood lint
blood test
```

## Engine

```sh
blood test src/engine
blood test --engine vm --skip-tag fs src/engine
blood test --engine native --tag fs,native
blood test --engine vm --skip-tag fs,native
```

The last two commands split the full package by runner. Tests tagged `fs` read fixtures, including the 21 recorded C sessions. The `native` tag selects the 300-trial range coder property (which exceeds the VM byte cap) and Host tests that require host effects (`sim` and `live`).

## Host

```sh
blood test src/host_tests.blood
blood test src/host_live_tests.blood
blood test --engine vm --skip-tag fs,native
```

Host SimNet tests are tagged `sim, native` and real-socket tests are tagged `live, native`. On 2026-12-31 on macOS arm64 with Blood 0.0.28, all three live loopback tests passed without changing `send_action` or `recv_action`: a 5000-byte reliable exchange and disconnect completed over `127.0.0.1`, connecting to a closed port kept the active peer connected, and a 5000-byte datagram sent to a real UDP socket was discarded while the following 4-byte datagram arrived intact.

[TestNet](../src/engine/net_tests.blood) runs engines on a virtual clock. It advances to the next packet arrival or engine deadline. Its wire log records the time, direction and bytes of each send before the link applies loss, duplication and jitter.

[Fourteen regression tests](../src/engine/regression_tests.blood) cover tokio-enet 0.2.1 and 0.3.0 behavior. The [scenario tests](../src/engine/scenario_tests.blood) compare two wire logs for seed 7 and check ordered delivery of 200 reliable packets per channel for seeds 0-7. A separate run for each seed sends 80000 bytes, matches BANDWIDTH_LIMIT acknowledgements in both directions by sequence and sent time, and checks that both peers remain connected at 10000 ms.

```sh
blood test --engine vm --fuzz 20000 -k 'fuzz: hostile' src/engine/scenario_tests.blood
```

On 2026-12-31 the engine target passed 20000 cases on macOS arm64 with Blood 0.0.28. The filter keeps the other seeded scenarios out of the fuzz run. Each case alternates raw bytes with a peer 0 header and a command numbered 1-12 for up to 20 datagrams of 0-1400 bytes. After each receive, the test checks the waiting data bound, ticks the engine and drains events. ENet checks the waiting limit before reserving a packet, so the bound includes one extra maximum-size packet.

## Wire format and CRC32

```sh
blood test --engine vm src/wire/header_tests.blood src/wire/command_tests.blood
blood test --engine vm src/crc32_tests.blood -k 'blenet.crc32'
blood test --engine native src/wire/vectors_tests.blood src/crc32_tests.blood
```

The `blenet.crc32` filter selects the two pure CRC tests. The native tests read [ENet captures](../testdata/enet-1.3.18/README.md) from upstream commit `5aa1b68`. For checksum verification, CONNECT uses a zero seed. Subsequent packets use the four connectID bytes captured in CONNECT.

## Range coder

```sh
blood test --engine native src/compress/range_coder_tests.blood src/compress/fuzz_tests.blood
blood test --engine vm src/compress/fuzz_tests.blood
```

Keep the round-trip property on the native engine. Its 300 trials (seed 7, up to 2000 bytes per input) hit `VM byte cap spent (67108864)` on Blood 0.0.28. The VM fuzz target takes at most 512 input bytes per case and draws an output limit from 0 through 8192 bytes.

The boundary test uses the eight compressed bytes from [repeat.txt](../testdata/range-coder/repeat.txt). With limits of 0 and 511, the decoder must leave the existing output intact. With a limit of 512, it must append all 512 zero bytes to that same buffer.

## Allocation budget

```sh
blood test --engine native -k 'header decode and cursor do not allocate'
blood test --engine vm -k 'header decode and cursor do not allocate'
```

The test passes a PING and a checksummed PING plus SEND_RELIABLE through `scan_datagram`. Its `@budget(max_heap_allocs: 0)` covers header parsing and command iteration. Input generation runs outside the budget. Run this test separately because `--fuzz` skips tests without a seed.

## Fuzzing

```sh
blood test --engine vm --fuzz 100000 src/wire/fuzz_tests.blood src/compress/fuzz_tests.blood
blood test
```

Blood applies the candidate count to each target. Add `-k 'fuzz: encode'` to run just the command round trip. For a quick check, replace `--fuzz 100000` with `--fuzz 10s` to spend ten seconds per target. Use the runner's `cases=` values for the full run and exclude timed checks and retries.

The wire generator favors inputs up to 64 bytes so that short headers and truncated commands recur. It also draws inputs up to 4096 bytes.

| Target | Property | Cases passed on 2026-12-31 (macOS arm64) |
|---|---|---:|
| Header and cursor | Read with and without a checksum. Scan the raw bytes too, even when the header is short. Each command consumes at least four bytes and payload spans stay in bounds. | 100000 |
| Command round trip | Draw one of 12 variants, encode it and compare the decoded fields, payload span and payload bytes. VERIFY_CONNECT omits the data field. | 100000 |
| CRC32 | Compare both one-shot and split updates with `std.hash.crc32`. | 100000 |
| Range decoder | Stay within the output limit. On success, report the number of bytes written. On failure, roll back the output. | 100000 |

The wire targets ran together in 2 min 47 s. The range decoder ran separately in 23 min 44 s. Both runs used Blood 0.0.28 on macOS arm64.

## Replay a failure

Copy the full `bt1_` token from the runner's `reduced` line, or `original` if shrinking found no smaller input. Keep spaces in the test name. Run the replay on the failing revision without paths, tags or `-k`.

```sh
blood test --engine vm --replay "$token"
```

Save the failing bytes or fields in a regression test before changing the generator. A token depends on the test name and the order of tape draws.
