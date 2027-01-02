# Tested platforms

CI runs on Ubuntu (`ubuntu-24.04`), macOS (`macos-15`) and Windows (`windows-2025`). The macOS and Windows jobs run on pushes to `main`. All three interop jobs run `matrix.sh --require-blenet` and `matrix.sh --require-blenet --faults`.

Linux VPS (x86_64 and arm64) and WSL are checked manually with `tools/platform/check.sh`.

## Running the manual check

Prerequisites:

- `blood` 0.0.30 in `PATH` (`blood --version` must include `0.0.30`)
- `cc` or `clang` in `PATH` (override with `CC`)
- `git` in `PATH`

`tools/platform/check.sh` does not install anything. If a prerequisite is missing, it prints what is missing and exits 2.

Check out the exact commit requested for testing, then run the script with a label (`vps` or `wsl`):

```sh
git fetch origin
git checkout --detach <commit>
sh tools/platform/check.sh vps
```

For WSL:

```sh
sh tools/platform/check.sh wsl
```

The script detects the architecture with `uname -m` (x86_64, aarch64, arm64) and detects WSL by checking `/proc/version` for `microsoft`. It runs each step in order without stopping on failure:

1. `blood check`
2. `blood lint`
3. `blood test`
4. `blood test --engine vm --skip-tag fs,native,sim,live`
5. `sh tools/interop/build.sh "$OUT"`
6. `blood build blenet_peer.main -o "$OUT/bin/blenet_peer"` (`.exe` on Windows)
7. `sh tools/interop/matrix.sh "$OUT/bin" --require-blenet`
8. `sh tools/interop/matrix.sh "$OUT/bin" --require-blenet --faults`

When finished, it prints the report path:

```text
blenet-report-<label>-<hostname>-<YYYYMMDD>.txt
```

Send that file back. It includes the commit SHA, `uname -a`, `/etc/os-release` when present, WSL status, `blood` and compiler versions, a summary table, and the last 20 lines of output from each step. Exit code is 0 when every step passes, 1 when any step fails, and 2 on invalid arguments or missing prerequisites.

## Optional remote UDP test

The local checks run on loopback. To test across two machines (for example a remote VPS and WSL), pass the optional remote flag to the same script. Both flags use plain mode (no `--crc` or `--rc`).

On the server host, open the UDP port in the firewall for inbound traffic first, then run:

```sh
sh tools/platform/check.sh vps --remote-server 17500
```

After the client finishes, press Ctrl-C to stop the server and finish writing the report.

On the client host:

```sh
sh tools/platform/check.sh wsl --remote-client <server-host> 17500
```

The client run invokes both `enet_peer client` and `blenet_peer client` against `<server-host>:17500` and appends their results to its report.

## Results

| Platform | Source | Commit | Date | Matrix | Faults | Notes |
|---|---|---|---|---|---|---|
| Ubuntu x86_64 | CI (`blood-linux`, `interop-harness`) | `86c65bf` | 2027-01-02 | 26/27, 1 XFAIL | 16/16 | Also runs VM tests (226/226) and 20 s fuzz per target; `blood test` 284/284 |
| macOS arm64 | CI (`blood-macos`, `interop-harness-macos`) | `86c65bf` | 2027-01-02 | 26/27, 1 XFAIL | 16/16 | Runs on `main`; `blood test` 284/284 |
| Windows x86_64 | CI (`blood-windows`, `interop-harness-windows`) | `86c65bf` | 2027-01-02 | 26/27, 1 XFAIL | 16/16 | Runs on `main`; a failure fails the run; `blood test` 284/284 |
| Linux VPS x86_64 | `blenet-report-vps-*.txt` | `7caaaf2` | 2027-01-01 | 22/22 | 16/16 | v0.1.0 on Blood 0.0.28, not rerun for v0.1.1. Kali GNU/Linux Rolling 2026.3, kernel 7.0.0-43, clang 21.1.8; `blood test` 268/268, VM 214/214; no remote UDP test. The report names `a3622087`, which became `7caaaf2` when history was rewritten on 2027-01-01 without code changes |
| Linux VPS arm64 | none | none | none | not tested | not tested | No report for v0.1.0 |
| WSL | none | none | none | not tested | not tested | Skipped for v0.1.0 |

History was rewritten on 2027-01-01 without code changes, so the commits in this table are renamed copies of the ones CI and the VPS check ran on.
