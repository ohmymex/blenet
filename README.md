# blenet

ENet for the [Blood](https://blood-lang.org/) language: reliable, ordered UDP networking that speaks the same wire protocol as [C ENet](https://github.com/lsalzman/enet) 1.3.x. It is written in pure Blood, with no C code or FFI.

## Status

Not released. There is no public API yet; the repository currently holds the package scaffold, the interop tooling and the design. The first release, v0.1.0, ships when the acceptance criteria in the design are met and the platform matrix below passes.

| Item | Value |
|---|---|
| Upstream followed | `lsalzman/enet` commit `5aa1b68` (1.3.18 plus later fixes) |
| Blood toolchain | 0.0.28 (pre-alpha, no compatibility promise before 1.0) |
| Platforms to pass before release | macOS arm64, Linux x86_64, Linux on WSL, Windows x86_64 |

## Design

- Wire-compatible with upstream ENet: same header, commands, reliability, fragmentation, throttling and timeouts, proven by interop tests against a real C ENet peer in both directions.
- Universal: no game-specific modes in the core. Extensions plug in through the same hooks upstream has (checksum, compressor, intercept); CRC32 and the range coder are built in.
- The protocol engine performs no I/O, so it can be tested deterministically on a simulated network and fuzzed.

## License

MIT, see [LICENSE](LICENSE). Code ported from ENet carries the ENet license notice in [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md).
