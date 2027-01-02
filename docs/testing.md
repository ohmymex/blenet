# Testing blenet

Run from the repository root with Blood 0.0.30. The root is a workspace: the `blenet` library plus the `examples`, `bench` and `tools/interop/blenet_peer` members. Commands without a path cover all of them. The default runner uses the VM for tape tests and native code for tests that read fixtures.

```sh
blood check
blood lint
blood test
blood test --engine vm --skip-tag fs,native,sim,live
```

The Linux CI job runs these four commands and the [20-second fuzz pass](#fuzzing). The macOS and Windows jobs run the first three.

## Test tags

| Tag | Selects | Runner |
|---|---|---|
| `fs` | Tests that read fixtures, including the 21 recorded C sessions | native |
| `native` | The 300-trial range coder property and the 2000-input bitwise CRC reference test, which exceed the VM byte or step cap | native |
| `sim` | `Host` tests on `std.sim` SimNet | native |
| `live` | `Host` tests on real UDP sockets | native |

The VM refuses host effects, so `sim` and `live` tests run only natively. Untagged tests must pass on both runners. These two commands split the full suite by runner:

```sh
blood test --engine native --tag fs,native,sim,live
blood test --engine vm --skip-tag fs,native,sim,live
```

## Engine

```sh
blood test src/engine
blood test --engine vm --skip-tag fs src/engine
```

The last two commands split the full package by runner. Tests tagged `fs` read fixtures, including the 21 recorded C sessions. The `native` tag selects the 300-trial range coder property (which exceeds the VM byte cap), the 2000-input bitwise CRC reference test (which exceeds the VM step cap) and Host tests that require host effects (`sim` and `live`).

## Host

```sh
blood test src/host_tests.blood
blood test src/host_live_tests.blood
blood test --engine vm --skip-tag fs,native,sim,live
```

Host SimNet tests are tagged `sim, native` and real-socket tests are tagged `live, native`. The untagged tests in `src/host_tests.blood` cover the pure helpers (`now_ms_from_ns`, `host_random`, `wait_ms`, `send_action`, `recv_action`) and also run in the VM command above.

The [Host tests](../src/host_tests.blood) force `WouldBlock` with `eagain_one_in: 1`. The client has a 16-byte quota. In each of 100 iterations it queues a 16-byte unreliable payload and calls `disconnect_now` on a second peer. Each disconnect flushes both peers. The test checks that all 200 sends fail, that none of the 1600 payload bytes reach the server after the socket recovers, and that a fresh reliable send succeeds.

Two tests drop the first CONNECT. After `reset_peer` the socket stays silent past the retransmission deadline. With the peer still active, the first retry arrives at 500 ms. A separate test injects `ENOBUFS` on port 40999 and checks that the next datagram in the same flush reaches port 40001. Only successful sends count toward `sent_datagrams` and `sent_bytes`.

C ENet also discards a datagram on `EWOULDBLOCK`. Its [Unix socket code](https://github.com/lsalzman/enet/blob/5aa1b68/unix.c#L468-L474) returns 0, so the [send loop](https://github.com/lsalzman/enet/blob/5aa1b68/protocol.c#L1729-L1737) increments `totalSentPackets`. On `ENOBUFS` the C loop returns -1. [blenet](../src/host_loop.blood) counts both errors in `send_failures` and keeps serving the other peers.

Each SimNet test provides `std.sim.SimTapeStore`, `std.sim.SimClockStore`, `std.sim.SimNetStore`, `std.sim.NetEnv` and `std.sim.SimRandom`, then calls `sim_start`, which moves the virtual clock to 1000 ms because ENet treats time 0 as unset. The helpers are in [host_fixtures_tests.blood](../src/host_fixtures_tests.blood):

| Helper | Use |
|---|---|
| `pump(mut a, mut b, until_ms)` | Calls `service(0)` on both hosts until each returns `.None`, advances the virtual clock 1 ms, and repeats until `until_ms`. Returns the events of each host. |
| `advance_ms(ms)` | Advances the virtual clock. |
| `sim_addr(port)` | `127.0.0.1:port` on SimNet. |
| `sink_open(port)`, `sink_read(fd)` | A raw socket that only the test reads, standing in for a peer that never answers. |
| `emit_all` | An intercept hook that returns `.Emit` for every datagram. |
| `received_payloads(events, channel)` | The payloads of the `Received` events on one channel. |
| `connect_id_of(datagram)` | The connect ID in a CONNECT datagram. |

On 2026-12-31 on macOS arm64 with Blood 0.0.28, three [live loopback tests](../src/host_live_tests.blood) passed: a 5000-byte reliable exchange and disconnect completed over `127.0.0.1`, connecting to a closed port kept the active peer connected, and a 5000-byte datagram sent to a real UDP socket was discarded while the following 4-byte datagram arrived intact.

[TestNet](../src/engine/net_tests.blood) runs engines on a virtual clock. It advances to the next packet arrival or engine deadline. Its wire log records the time, direction and bytes of each send before the link applies loss, duplication and jitter.

[Fourteen regression tests](../src/engine/regression_tests.blood) cover tokio-enet 0.2.1 and 0.3.0 behavior. The [scenario tests](../src/engine/scenario_tests.blood) compare two wire logs for seed 7 and check ordered delivery of 200 reliable packets per channel for seeds 0-7. A separate run for each seed sends 80000 bytes, matches BANDWIDTH_LIMIT acknowledgements in both directions by sequence and sent time, and checks that both peers remain connected at 10000 ms.

```sh
blood test --engine vm --fuzz 20000 -k 'fuzz: hostile' src/engine/scenario_tests.blood
```

On 2026-12-31 the engine target passed 20000 cases on macOS arm64 with Blood 0.0.28. The filter keeps the other seeded scenarios out of the fuzz run. Each case alternates raw bytes with a peer 0 header and a command numbered 1-12 for up to 20 datagrams of 0-1400 bytes. After each receive, the test checks the waiting data bound, ticks the engine and drains events. ENet checks the waiting limit before reserving a packet, so the bound includes one extra maximum-size packet.

## Wire format and CRC32

```sh
blood test --engine vm src/wire/header_tests.blood src/wire/command_tests.blood
blood test --engine vm --skip-tag fs,native src/crc32_tests.blood
blood test --engine native src/wire/vectors_tests.blood src/crc32_tests.blood
```

`--skip-tag fs,native` skips the fixture test and the 2000-input bitwise reference test (which hits the VM step budget), leaving the two small CRC tests. The native tests read [ENet captures](../testdata/enet-1.3.18/README.md) from upstream commit `5aa1b68`. For checksum verification, CONNECT uses a zero seed. Subsequent packets use the four connectID bytes captured in CONNECT.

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
| CRC32 | Compare both one-shot and split updates with a private bitwise IEEE reference (the 2026-12-31 run compared against `std.hash.crc32`, before `blenet.crc32` delegated to it). | 100000 |
| Range decoder | Stay within the output limit. On success, report the number of bytes written. On failure, roll back the output. | 100000 |

The wire targets ran together in 2 min 47 s. The range decoder ran separately in 23 min 44 s. Both runs used Blood 0.0.28 on macOS arm64.

CI gives each fuzz target 20 seconds on the VM:

```sh
blood test --engine vm --fuzz 20s -k fuzz
```

The filter selects five targets. On 2026-12-31 the pass took 1 min 41 s on macOS arm64 with Blood 0.0.28 and ran these cases:

| Target | Cases in 20 s |
|---|---:|
| Header and cursor | 10714 |
| Command round trip | 11882 |
| CRC32 | 46626 |
| Range decoder | 2306 |
| Hostile datagrams (engine) | 1847 |

## Replay a failure

Copy the full `bt1_` token from the runner's `reduced` line, or `original` if shrinking found no smaller input. Keep spaces in the test name. Run the replay on the failing revision without paths, tags or `-k`.

```sh
blood test --engine vm --replay "$token"
```

Save the failing bytes or fields in a regression test before changing the generator. A token depends on the test name and the order of tape draws.

## Fetch check

```sh
sh tools/ci/fetch-check.sh "file://$PWD" --rev "$(git rev-parse HEAD)"
```

The script writes a consumer package to a temporary directory and runs `blood pkg lock` and `blood check` there. The consumer depends on `Dep { name: "blenet", source: .Git { url: URL, rev: SHA }, caps: [.Net, .Clock, .Random] }`, reads `blenet.UPSTREAM_COMMIT`, and has a function that calls `Host.open` and `service`. Nothing runs that function, but `blood check` type-checks it, which shows that the fetched Host API resolves and that the consumer's caps cover `std.sys.Poll`. Use `--tag TAG` instead of `--rev SHA` for a release tag. Run it after changing `workspace.blood` or `package.blood`: a consumer reads the root `package.blood` as the library, and only a fetch from outside the workspace shows that it still loads. On 2026-12-31 it passed against a `file://` URL at commit `f70f75c`, the first workspace commit, and again at `ae355c3` with the Host function.

On 2026-12-31, `sh tools/ci/fetch-check.sh https://github.com/ohmymex/blenet --rev 02ddc9582f68ddae04653ff25c20abe7f16bcac0` passed on macOS arm64 with Blood 0.0.28 (the repository was private, so `gh auth setup-git` supplied the credentials): the consumer locked one dependency and `blood check` passed.

`blood pkg add` needs the caps on the command line. Without `--caps`, it stops with "authority approval required" and prints the flag to add. On 2026-12-31, run from a consumer package with `BLENET` set to a blenet checkout, this dry run printed the `Dep` entry above with `caps: [.Clock, .Net, .Random]`:

```sh
blood pkg add "file://$BLENET" --name blenet --rev "$(git -C "$BLENET" rev-parse HEAD)" --caps Net,Clock,Random --dry-run
```

`--name blenet` is needed when the checkout directory has another name, and `--rev` needs the full 40-character SHA. On 2027-01-01, after the `v0.1.0` tag was pushed, `blood pkg add github:ohmymex/blenet@v0.1.0 --caps Net,Clock,Random --dry-run` resolved `blenet 0.1.0` at `0ba8872`, and `sh tools/ci/fetch-check.sh https://github.com/ohmymex/blenet --tag v0.1.0` passed, both on macOS arm64 while the repository was private.

## Interop matrix

```sh
OUT="$(mktemp -d)"
sh tools/interop/build.sh "$OUT"
blood build blenet_peer.main -o "$OUT/bin/blenet_peer"
sh tools/interop/matrix.sh "$OUT/bin" --require-blenet
sh tools/interop/matrix.sh "$OUT/bin" --require-blenet --faults
```

`build.sh` checks out C ENet `5aa1b68` in `$OUT/enet` and builds the reference peer `enet_peer` and the fault relay. The matrix runs every client and server pairing of `enet_peer` and `blenet_peer` in the plain, crc, rc and crc-rc modes, `later` and `now` disconnect rows in plain mode for each pairing with the C peer, and five CRC MTU rows at 4092 and 4096 (`crc-mtu4096` from `enet_peer` to `blenet`, plus `crc-mtu4092-full` and `crc-mtu4096-full` in both directions): 27 rows, including 1 expected failure (`XFAIL`) where `enet_peer` sends a 4100-byte datagram into a 4096-byte buffer in `crc-mtu4096-full`. `--faults` sends the same plain, crc, rc and crc-rc pairings through the relay with 5% drops, 5% duplicates and 5 to 25 ms of delay: 16 rows. [tools/interop/README.md](../tools/interop/README.md) describes what each row checks. The `interop-harness`, `interop-harness-macos` and `interop-harness-windows` CI jobs run these commands; [platforms.md](platforms.md) records the results.

## Documentation checks

```sh
sh tools/ci/readme-snippets.sh
sh tools/interop/upstream-map-check.sh "$OUT/enet"
```

`readme-snippets.sh` compares each `blood` code block in `README.md` whose first line is `// examples/<file>.blood` with that file, byte for byte after removing the marker line. It fails on a difference, a missing file or a README without any marked block. The `blood-linux` CI job runs it.

`upstream-map-check.sh` takes the ENet checkout that `build.sh` creates and refuses one at any commit other than `blenet.UPSTREAM_COMMIT`. It fails when an `ENET_API` function in `include/enet/enet.h` has no row in [upstream-map.md](upstream-map.md), when a `/// Port of` comment in `src/` has no row naming its C identifier, the item below it and its file, or when a row names a Blood file that does not exist. The `interop-harness` CI job runs it.

## Platform check

```sh
sh tools/platform/check.sh LABEL
```

The script runs the Blood gates, `build.sh` and both matrices on a machine that CI does not cover, such as a Linux VPS or WSL, and writes a report file. [platforms.md](platforms.md) has the prerequisites, the optional two-machine test and the results.

## Moving the toolchain pin

Blood's toolchain version is pinned in `workspace.blood` and echoed in CI, scripts and docs. When moving from version `Y` to `X`:

1. Install `X` and run `pkg update` and `rewrite` with the `X` binary directly (`BLOOD_TOOLCHAIN=local` runs whichever binary you invoke, so calling `blood` while `Y` is the default would run `Y`). `rewrite --to X` updates the `workspace.blood` pin itself and refuses a dirty tree without `--allow-dirty`, so pass `--allow-dirty` after `pkg update` writes `package.lock` (or commit `package.lock` first):

   ```sh
   blood toolchain install X
   BLOOD_TOOLCHAIN=local ~/.blood/toolchains/vX/blood pkg update
   BLOOD_TOOLCHAIN=local ~/.blood/toolchains/vX/blood rewrite --to X --from Y --apply --allow-dirty
   blood load .
   ```

2. Run the gates:

   ```sh
   blood check
   blood lint
   blood test
   blood test --engine vm --skip-tag fs,native,sim,live
   sh tools/ci/readme-snippets.sh
   ```

3. Re-check any stdlib caveats (such as `std.sys.Net` socket buffer setters and `std.sim.NetEnv.set_broadcast` returning `ENOTSUP`), then update the active toolchain version in:
   - `.github/workflows/ci.yml` (`BLOOD_VERSION`)
   - `tools/ci/install-blood.sh` (usage example)
   - `tools/ci/install-blood.ps1` (error example)
   - `tools/ci/fetch-check.sh` (default `BLOOD_VERSION`)
   - `tools/platform/check.sh` (version check)
   - `README.md` (status table, stdlib caveats, consumer snippet `toolchain` line)
   - `docs/platforms.md` (prerequisite line)
   - `docs/testing.md` (opening version line)
   - `docs/upstream-map.md` (`ENET_SOCKOPT_RCVBUF`/`ENET_SOCKOPT_SNDBUF` row)

   Leave dated historical results on the version they ran on.
4. Verify a consumer fetch from outside the workspace with `sh tools/ci/fetch-check.sh "file://$PWD" --rev "$(git rev-parse HEAD)"` (CI runs the `consumer-fetch` job against GitHub on every push).
