# Changelog

All notable changes to blenet are recorded here. Versions follow semantic versioning; before 1.0, minor versions may break the API.

## Unreleased

### New

- Added the wire codec (`blenet.wire`), CRC32 (`blenet.crc32`) and the range coder (`blenet.compress.RangeCoder`) ported from `lsalzman/enet` `5aa1b68`, with fuzz targets that passed 100,000 cases each.
- Added the sans-I/O ENet engine with byte-for-byte replay of 21 C sessions and 14 tokio-enet regression tests.
- Added `Host`, which owns one UDP socket and runs the `enet_host_service` loop over `std.sys.Net` and `std.sys.Poll`; a failed send is counted in `stats().send_failures` and `last_send_error()` instead of failing `service`.
- Interoperates with C ENet `5aa1b68` in both directions in plain, CRC32, range coder and combined modes, passing 22/22 matrix rows and 16/16 rows with drops, duplicates and reordering on Linux x86_64, macOS arm64 and Windows x86_64 in CI; Linux VPS and WSL results are pending.
- Added the `echo_server` and `echo_client` examples, which the README prints in full.
- Added engine and codec benchmarks with a macOS arm64 baseline in `bench/baselines/`.
