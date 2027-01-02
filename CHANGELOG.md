# Changelog

All notable changes to blenet are recorded here. Versions follow semantic versioning; before 1.0, minor versions may break the API.

## 0.1.1 - 2027-01-02

### Fixed

- Moved the toolchain pin to Blood 0.0.30. Blood 0.0.29 and later refuse a checkout pinned below their oldest accepted version, so the 0.0.28 pin in `workspace.blood` and in the README's consumer manifest failed on the first command under a newer toolchain. `blood rewrite --to 0.0.30` changed only the pin.
- With a checksum on (`.Crc32` or `.Custom`) and a peer MTU above 4092, a batch packed up to the MTU plus the 4-byte checksum made a datagram of up to 4100 bytes. Receivers read at most 4096 bytes, so every retry lost the batch again and its reliable sends timed out. Batches now stop at 4092 bytes before the checksum while one is on; the negotiated MTU, the fragment size and packing at MTU 4092 or below are unchanged. Near the limit blenet sends two datagrams where C ENet `5aa1b68` sends one, and a C peer at these settings can still send more than 4096 bytes.

### Changed

- `blenet.crc32` and `Crc32` delegate to `std.hash.crc32` and `std.hash.crc32_from`, which fold with carry-less multiplication on native builds. The public API and the checksum on the wire are unchanged.
- CI, the install scripts and the docs target Blood 0.0.30. A new `consumer-fetch` CI job fetches blenet as a Git dependency at every pushed commit, and `docs/testing.md` lists the steps for moving the pin.
- The interop matrix runs five more CRC32 rows at MTU 4092 and 4096, 27 rows in all. The row where C sends a full batch at MTU 4096 is an expected failure on C's side.
- The docs state that `.Reliable` is always ordered per channel, that reverse DNS (`enet_address_get_host`) is left to the application, and that link-local IPv6 peers are matched without `scope_id`. `docs/upstream-map.md` records where packing differs from C.

### Tests

- Engine tests send every 1- and 2-byte datagram and 3- to 11-byte corner cases, from an unknown address and from a connected peer, in all four checksum and compressor modes, and none traps.
- A fragment set that leaves bytes unwritten delivers zeros there, also after an earlier packet on the same peer.
- Live tests exchange data over IPv6 loopback and from an IPv4 client to a dual-stack server with `set_v6_only(false)`, and check that the same client cannot connect when `set_v6_only(true)`.
- CRC32 is checked against a bitwise reference over 2000 inputs and in the fuzz target.

## 0.1.0 - 2027-01-01

### New

- Added the wire codec (`blenet.wire`), CRC32 (`blenet.crc32`) and the range coder (`blenet.compress.RangeCoder`) ported from `lsalzman/enet` `5aa1b68`, with fuzz targets that passed 100,000 cases each.
- Added the sans-I/O ENet engine with byte-for-byte replay of 21 C sessions and 14 tokio-enet regression tests.
- Added `Host`, which owns one UDP socket and runs the `enet_host_service` loop over `std.sys.Net` and `std.sys.Poll`; a failed send drops that datagram, as C's `enet_socket_send` does on `EWOULDBLOCK`, and is counted in `stats().send_failures` and `last_send_error()` instead of failing `service`. `Host.open` enables broadcast on the socket, as `enet_host_create` does.
- Interoperates with C ENet `5aa1b68` in both directions in plain, CRC32, range coder and combined modes, passing 22/22 matrix rows and 16/16 rows with drops, duplicates and reordering on Linux x86_64, macOS arm64 and Windows x86_64 in CI, and on a Linux x86_64 VPS with `tools/platform/check.sh`. Linux arm64 and WSL are not tested.
- Added the `echo_server` and `echo_client` examples, which the README prints in full.
- Added engine and codec benchmarks with a macOS arm64 baseline in `bench/baselines/`.
