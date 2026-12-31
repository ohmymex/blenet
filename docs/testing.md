# Codec tests

Run from the package root with Blood 0.0.28. The default runner uses the VM for tape tests and native code for tests that read fixtures.

```sh
blood check
blood lint
blood test
```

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
