<p align="center">
  <img alt="blenet: ENet for Blood, reliable UDP networking. Diagram shows a Blood Host exchanging CONNECT, VERIFY_CONNECT, SEND_RELIABLE and ACKNOWLEDGE commands over UDP with the C enet_peer from lsalzman/enet 5aa1b68." src="docs/assets/banner.png" width="100%">
</p>

<p align="center">
  <a href="https://github.com/ohmymex/blenet/actions/workflows/ci.yml"><img alt="CI" src="https://github.com/ohmymex/blenet/actions/workflows/ci.yml/badge.svg"></a>
  <a href="https://github.com/ohmymex/blenet/releases/latest"><img alt="Latest release" src="https://img.shields.io/github/v/release/ohmymex/blenet?color=b0122d&amp;label=release"></a>
  <a href="LICENSE"><img alt="MIT License" src="https://img.shields.io/badge/license-MIT-57606a"></a>
</p>

<p align="center">
  <a href="#install">Install</a> ·
  <a href="#quick-start">Quick start</a> ·
  <a href="#api">API</a> ·
  <a href="#testing">Testing</a> ·
  <a href="CHANGELOG.md">Changelog</a>
</p>

blenet is ENet for the [Blood](https://blood-lang.org/) language: reliable, ordered UDP networking that speaks the wire protocol of [C ENet](https://github.com/lsalzman/enet). It is written in Blood, with no C code and no `ffi` block. The port follows upstream function by function, and each ported function names its C original in a `/// Port of` comment listed in [docs/upstream-map.md](docs/upstream-map.md). A `Host` owns one UDP socket and drives a protocol engine that performs no I/O itself, so the same engine also runs in tests on a virtual clock and under the fuzzer.

## Status

v0.1.1 is the current release; [CHANGELOG.md](CHANGELOG.md) lists what changed. Blood is pre-alpha and makes no compatibility promise before 1.0, so a new toolchain can force changes to blenet; the toolchain is pinned in `workspace.blood`.

| Item | Value |
|---|---|
| Upstream followed | `lsalzman/enet` commit `5aa1b68` (1.3.18 plus later fixes), also exported as `blenet.UPSTREAM_COMMIT` |
| Blood toolchain | 0.0.30 |
| Codec modes in the interop matrix | plain, CRC32, range coder, CRC32 with range coder |
| Package version | 0.1.1, tag `v0.1.1` |

### Interop with C ENet

[`tools/interop/matrix.sh`](tools/interop/README.md) runs every client and server pairing of blenet's `blenet_peer` and the C reference peer `enet_peer`, built from `5aa1b68`, on loopback in each codec mode, so blenet talks to C in both directions. A row passes when the server logs a small reliable message, a 5000-byte fragmented reliable message, an unreliable message and an unsequenced message with their channels and flags, the client gets all four echoes, and both sides see the disconnect. Plain mode adds `disconnect_later` and `disconnect_now` rows for each pairing that includes the C peer. Five CRC32 rows at MTU 4092 and 4096 fill a batch up to the checksum (one expects C to send an oversized datagram, see [tools/interop/README.md](tools/interop/README.md)), for 27 rows in total. With `--faults`, a relay drops 5% of datagrams, duplicates 5% of the rest and delays each copy by 5 to 25 ms; the client sends 200 more reliable messages and must get each echo exactly once, in order per channel (16 rows).

| Platform | Evidence | Matrix | Faults | Commit, date |
|---|---|---|---|---|
| Linux x86_64 | CI `ubuntu-24.04`: `blood-linux`, `interop-harness` | 26/27, 1 XFAIL | 16/16 | `86c65bf`, 2027-01-02 |
| macOS arm64 | CI `macos-15`: `blood-macos`, `interop-harness-macos` | 26/27, 1 XFAIL | 16/16 | `86c65bf`, 2027-01-02 |
| Windows x86_64 | CI `windows-2025`: `blood-windows`, `interop-harness-windows` | 26/27, 1 XFAIL | 16/16 | `86c65bf`, 2027-01-02 |
| Linux x86_64 VPS, Kali rolling 2026.3 | `tools/platform/check.sh vps` report for v0.1.0 on Blood 0.0.28 | 22/22 | 16/16 | `7caaaf2`, 2027-01-01 |
| Linux arm64 | none | not tested | not tested | none |
| WSL | none | not tested | not tested | none |

Each CI platform also runs `blood check`, `blood lint` and `blood test`; Linux adds the VM suite and a 20-second fuzz pass per target. The v0.1.0 VPS run on Blood 0.0.28 passed `blood check`, `blood lint`, 268 native tests and 214 VM tests. Blood's own Windows support is experimental in 0.0.30. [docs/platforms.md](docs/platforms.md) has the manual check and the results.

### Other evidence

- 21 sessions recorded from C ENet (150 datagrams) replay byte for byte through two blenet engines ([golden tests](src/engine/golden_tests.blood)).
- 14 regression tests reproduce behavior from the tokio-enet 0.2.1 and 0.3.0 changelogs ([regression tests](src/engine/regression_tests.blood)).
- With the default timeouts, a reliable command to a peer that stops answering goes out at 0, 0.5, 1.5, 3.5, 7.5 and 15.5 s, and the peer is dropped at 31.5 s without a datagram ([flush tests](src/engine/flush_tests.blood)).
- The four codec fuzz targets (header and command cursor, command round trip, CRC32, range decoder) each passed 100,000 cases, and the hostile-datagram engine target passed 20,000, on macOS arm64 ([docs/testing.md](docs/testing.md)).
- `Host` tests run on `std.sim` SimNet and on real loopback sockets ([src/host_tests.blood](src/host_tests.blood), [src/host_live_tests.blood](src/host_live_tests.blood)).

### Not tested or not ported

- IPv6. [src/host_live_tests.blood](src/host_live_tests.blood) tests IPv6 loopback (`::1` to `::1`) and a dual-stack `[::]` server with `set_v6_only(false)` accepting an IPv4 client (handshake, 5000-byte reliable exchange, disconnect). OS default `V6ONLY` behavior is not tested (wrap `std.sys.Net.bind` to call `set_v6_only` when you need a fixed policy). The C interop matrix remains IPv4 only.
- Link-local IPv6 `scope_id`. Datagrams for a connected peer are matched by peer ID, session, IP and port without `scope_id`, and the stored remote `scope_id` follows the latest datagram (`src/engine/receive.blood`). The duplicate-peer limit counts IP only, and a `CONNECT` with a different `connect_id` still gets its own slot (`src/engine/connect.blood`). Observed in engine simulation; not tested on two physical interfaces.
- Big-endian machines: no test has run on one.
- C ENet versions other than `5aa1b68` as the remote peer.
- Socket buffer sizes. `enet_host_create` sets `SO_RCVBUF` and `SO_SNDBUF` to 256 KiB; `Host.open` leaves the system defaults because `std.sys.Net` in Blood 0.0.30 has no setter for them.
- Broadcast. `Host.open` calls `std.sys.Net.set_broadcast(socket, true)` (ignoring `ENOTSUP` because `std.sim.NetEnv` in Blood 0.0.30 returns it). [src/host_live_tests.blood](src/host_live_tests.blood) checks that sending to `255.255.255.255:19999` is not refused with permission denied (it accepts unreachable or address errors on hosts without a broadcast route); LAN broadcast delivery and replies are untested.
- Upstream packet loss statistics (`packetLoss`, `packetLossVariance`) are not ported, so `PeerInfo` has no loss figure.
- Custom checksum and compressor hooks are covered by engine tests only; the C peer in the matrix knows only CRC32 and the range coder.

## Install

Add blenet `v0.1.1` to your package:

```sh
blood pkg add github:ohmymex/blenet@v0.1.1 --caps Net,Clock,Random
```

Or write the dependency into `package.blood` by hand. [`tools/ci/fetch-check.sh`](tools/ci/fetch-check.sh) writes this manifest, with the URL and tag it is given, into a new consumer package and runs `blood pkg lock` and `blood check` there:

```text
Package {
    name: "consumer"
    toolchain: "0.0.30"
    caps: [.Net, .Clock, .Random]
    deps: [Dep { name: "blenet", source: .Git { url: "https://github.com/ohmymex/blenet", tag: "v0.1.1" }, caps: [.Net, .Clock, .Random] }]
}
```

To pin a commit instead of a tag, write `rev: "<sha>"` with the full 40-character SHA.

Grant blenet all three caps it declares, `.Net`, `.Clock` and `.Random`, and list them in your package's own `caps`: Blood refuses a grant that is missing one of them or that exceeds your package's caps. `std.sys.Poll` needs no cap of its own, because `.Net` covers it. Add `.Env` and `.Stdio` if your program reads arguments or prints, as the examples do.

Functions that use a `Host` name the services in `needs`: `std.sys.Net`, `std.sys.Poll`, `std.sys.Clock` and `std.sys.Random` (see the API table for which call needs which). A `main` that declares them runs on Blood's default live layers for these services, so neither example has a `provide` block. Tests can provide the `std.sim` layers instead, as `src/host_tests.blood` does.

## Quick start

The two programs below are [`examples/echo_server.blood`](examples/echo_server.blood) and [`examples/echo_client.blood`](examples/echo_client.blood) as they are; `tools/ci/readme-snippets.sh` fails CI when this README and the files differ. From a checkout:

```sh
blood build examples.echo_server.main -o out/echo_server
blood build examples.echo_client.main -o out/echo_client
out/echo_server 7777 &
out/echo_client 127.0.0.1 7777 hello
```

The client prints `echo hello` and exits with 0. The server prints `connected`, `received 5 bytes on channel 0` and `disconnected` lines and keeps serving until you stop it. In CI, `blood-linux` runs the same exchange with [`examples/smoke.sh`](examples/smoke.sh).

```blood
// examples/echo_server.blood
namespace examples.echo_server

pub fn main() -> u8
    needs { std.sys.Net, std.sys.Poll, std.sys.Clock, std.sys.Random, std.sys.Env, std.sys.Stdio }
{
    let args = std.os.args()
    let usage = "usage: echo_server [PORT]"
    if args.len() > 1 {
        std.sys.Stdio.eprintln(usage)
        return 2
    }
    let port = try {
        if args.is_empty() { 7777u16 } else { std.num.parse_u16(args[0])? }
    } catch {
        std.Malformed { .. } | std.Overflow { .. } => {
            std.sys.Stdio.eprintln(usage)
            return 2
        },
    }
    try {
        serve(port)?
        0
    } catch {
        std.sys.IoError { kind, path } => {
            std.sys.Stdio.eprintln("echo_server: $path: ${kind.message()}")
            1
        },
        e => {
            std.sys.Stdio.eprintln("echo_server: $e")
            1
        },
    }
}

priv fn serve(port: u16)
    needs { std.sys.Net, std.sys.Poll, std.sys.Clock, std.sys.Random, std.sys.Stdio }
    fails { blenet.Error, std.sys.IoError }
{
    let bind = std.sys.SocketAddr.unspecified(port)
    let host = blenet.Host.open(bind, blenet.Config { peer_count: 32 })?
    defer { let _ = try host.close() }
    std.sys.Stdio.write_out("listening on ${host.local_addr().text()}\n")?
    loop {
        match host.service(1000)? {
            .Some(.Connected { remote, .. }) => {
                std.sys.Stdio.write_out("connected ${remote.text()}\n")?
            },
            .Some(.Received { peer, channel, bytes, delivery }) => {
                std.sys.Stdio.write_out("received ${bytes.len()} bytes on channel $channel\n")?
                // Fails when the peer has gone since the packet arrived or the outgoing
                // queue is full: drop this echo and keep serving the other peers.
                if (try host.send(peer, channel, bytes, delivery)) is .Err(e) {
                    std.sys.Stdio.eprintln("echo_server: echo failed: $e")
                }
            },
            .Some(.Disconnected { remote, .. }) => {
                std.sys.Stdio.write_out("disconnected ${remote.text()}\n")?
            },
            _ => {},
        }
    }
}
```

```blood
// examples/echo_client.blood
namespace examples.echo_client

priv struct Timeout { waiting_for: str }

pub fn main() -> u8
    needs { std.sys.Net, std.sys.Poll, std.sys.Clock, std.sys.Random, std.sys.Env, std.sys.Stdio }
{
    let args = std.os.args()
    let usage = "usage: echo_client IP PORT MESSAGE"
    if args.len() != 3 {
        std.sys.Stdio.eprintln(usage)
        return 2
    }
    let server = try {
        std.sys.SocketAddr.parse_ip(args[0], std.num.parse_u16(args[1])?)?
    } catch {
        std.Malformed { .. } | std.Overflow { .. } => {
            std.sys.Stdio.eprintln(usage)
            return 2
        },
    }
    try {
        echo(server, args[2])?
        0
    } catch {
        Timeout { waiting_for } => {
            std.sys.Stdio.eprintln("echo_client: timed out waiting for $waiting_for")
            1
        },
        std.sys.IoError { kind, path } => {
            std.sys.Stdio.eprintln("echo_client: $path: ${kind.message()}")
            1
        },
        e => {
            std.sys.Stdio.eprintln("echo_client: $e")
            1
        },
    }
}

priv fn echo(server: std.sys.SocketAddr, message: str)
    needs { std.sys.Net, std.sys.Poll, std.sys.Clock, std.sys.Random, std.sys.Stdio }
    fails { blenet.Error, std.sys.IoError, Timeout }
{
    let bind = std.sys.SocketAddr.unspecified(0)
    if server.is_v6() { bind = std.sys.SocketAddr.unspecified_v6(0) }
    let host = blenet.Host.open(bind, blenet.Config { peer_count: 1 })?
    defer { let _ = try host.close() }

    let peer = host.connect(server, 1, 0)?
    let .Some(.Connected { .. }) = host.service(5000)? else {
        fail Timeout { waiting_for: "the connection" }
    }

    host.send(peer, 0, std.bytes.of_str(message), .Reliable)?
    let .Some(.Received { bytes, .. }) = host.service(5000)? else {
        fail Timeout { waiting_for: "the echo" }
    }
    std.sys.Stdio.write_out("echo ${std.text.from_utf8_lossy(bytes)}\n")?

    host.disconnect(peer, 0)?
    let .Some(.Disconnected { .. }) = host.service(3000)? else {
        fail Timeout { waiting_for: "the disconnect" }
    }
}
```

## API

Everything below is in the `blenet` namespace. In the tables, `needs` lists services from `std.sys`, `IoError` is `std.sys.IoError` and `Error` is `blenet.Error`.

### Host

| Function | `needs` | `fails` | C ENet |
|---|---|---|---|
| `Host.open(bind: SocketAddr, config: Config) -> Host` | `Net`, `Poll`, `Random` | `Error`, `IoError` | `enet_host_create` |
| `Host.close(move h: Host)` | `Net`, `Poll` | `IoError` | `enet_host_destroy` |
| `Host.service(mut h, timeout_ms: u32) -> Option<Event>` | `Net`, `Poll`, `Clock` | `IoError` | `enet_host_service` |
| `Host.check_events(mut h) -> Option<Event>` | | | `enet_host_check_events` |
| `Host.flush(mut h)` | `Net`, `Clock` | | `enet_host_flush` |
| `Host.connect(mut h, remote: SocketAddr, channels: u8, data: u32) -> PeerId` | | `Error` | `enet_host_connect` |
| `Host.send(mut h, peer: PeerId, channel: u8, bytes: [u8], delivery: Delivery)` | | `Error` | `enet_peer_send` |
| `Host.broadcast(mut h, channel: u8, bytes: [u8], delivery: Delivery) -> u64` | | `Error` | `enet_host_broadcast` |
| `Host.disconnect(mut h, peer: PeerId, data: u32)` | `Net`, `Clock` | `Error` | `enet_peer_disconnect` |
| `Host.disconnect_later(mut h, peer: PeerId, data: u32)` | `Net`, `Clock` | `Error` | `enet_peer_disconnect_later` |
| `Host.disconnect_now(mut h, peer: PeerId, data: u32)` | `Net`, `Clock` | `Error` | `enet_peer_disconnect_now` |
| `Host.reset_peer(mut h, peer: PeerId)` | | `Error` | `enet_peer_reset` |
| `Host.ping(mut h, peer: PeerId)` | | `Error` | `enet_peer_ping` |
| `Host.set_timeout(mut h, peer: PeerId, limit: u32, min_ms: u32, max_ms: u32)` | | `Error` | `enet_peer_timeout` |
| `Host.set_ping_interval(mut h, peer: PeerId, ms: u32)` | | `Error` | `enet_peer_ping_interval` |
| `Host.throttle_configure(mut h, peer: PeerId, interval: u32, acceleration: u32, deceleration: u32)` | | `Error` | `enet_peer_throttle_configure` |
| `Host.bandwidth_limit(mut h, incoming: u32, outgoing: u32)` | | | `enet_host_bandwidth_limit` |
| `Host.peer_info(h, peer: PeerId) -> PeerInfo` | | `Error` | fields of `ENetPeer` |
| `Host.stats(h) -> HostStats` | | | counters of `ENetHost` |
| `Host.local_addr(h) -> SocketAddr` | | | `enet_socket_get_address` |
| `Host.last_send_error(h) -> Option<IoError>` | | | none |

- `connect` returns the new peer's ID at once; `Connected` arrives from `service` when the handshake completes. `channels` is clamped to 1-255. The connect ID comes from a generator that `open` seeds, so `connect` needs no `std.sys.Random`.
- `send` and `broadcast` copy `bytes`; changing the buffer afterwards does not change what goes on the wire. `broadcast` returns how many connected peers queued the packet.
- `disconnect_now` sends its DISCONNECT before it returns and resets the peer. `disconnect` and `disconnect_later` queue the DISCONNECT for the next `service` or `flush` (`disconnect_later` after the peer's queued packets), and `Disconnected` arrives once the peer acknowledges it, or with `.Timeout` if it never does. On a peer that is still connecting, `disconnect` sends at once and resets it, as in C. `disconnect_now` and `reset_peer` produce no local event.
- `set_timeout` and `set_ping_interval` take 0 for the ENet default: limit 32, 5000 ms minimum, 30000 ms maximum, 500 ms ping interval.
- `bandwidth_limit` takes bytes per second; 0 means unlimited.
- `PeerInfo` has `state`, `remote`, `rtt_ms`, `rtt_variance_ms`, `packet_throttle`, `mtu`, `channel_count`, `incoming_bandwidth` and `outgoing_bandwidth`.
- `HostStats` has `sent_datagrams`, `sent_bytes`, `received_datagrams`, `received_bytes`, `connected_peers`, `dropped_events` and `send_failures`. The sent counters include only datagrams the socket accepted.

### Event

| Variant | Meaning |
|---|---|
| `Connected { peer, remote, data }` | A handshake completed. On the accepting side, `data` is the value the remote passed to `connect`. |
| `Received { peer, channel, bytes, delivery }` | A packet arrived. `bytes` is a `Vec<u8>` the caller owns. |
| `Disconnected { peer, remote, data, reason }` | The peer is gone. `reason` is `.Remote`, `.Local` or `.Timeout`. With `.Remote`, `data` is the value the remote passed to its disconnect call; otherwise it is 0. Calls with this `PeerId` now fail with `StalePeer`. |
| `Intercepted { remote, bytes }` | `Config.intercept` returned `.Emit` for a datagram. |

### Delivery

| Variant | C packet flag | Behavior |
|---|---|---|
| `.Reliable` | `ENET_PACKET_FLAG_RELIABLE` | Retransmitted until acknowledged, delivered once and in order per channel. |
| `.Unreliable { unreliable_fragments: bool }` | none | Not retransmitted. A packet older than one already delivered on its channel is dropped. |
| `.Unsequenced { unreliable_fragments: bool }` | `ENET_PACKET_FLAG_UNSEQUENCED` | Not retransmitted and not ordered. |

A packet larger than one fragment is sent as reliable fragments unless `unreliable_fragments` is `true`, which matches `ENET_PACKET_FLAG_UNRELIABLE_FRAGMENT`.

`.Reliable` is always ordered per channel. ENet 1.3.x has no unordered reliable delivery; in `5aa1b68`, combining `ENET_PACKET_FLAG_RELIABLE | ENET_PACKET_FLAG_UNSEQUENCED` (as suggested in upstream issue #255) is still sent as ordered `SEND_RELIABLE` if it fits in one fragment, or ordered `SEND_FRAGMENT` otherwise (`peer.c:124-151,202-211`).

### Config

`Config { peer_count: 32 }` takes the defaults for every other field. `Host.open` fails with `Error.InvalidConfig { field }` when a value is out of range.

| Field | Default | Accepted | Meaning |
|---|---|---|---|
| `peer_count` | required | 1-4095 | Peer slots. `connect` fails with `NoFreePeer` when all are in use. |
| `channel_limit` | 255 | 1-255 | Most channels granted to an incoming connection. |
| `incoming_bandwidth`, `outgoing_bandwidth` | 0 | any | Bytes per second; 0 means unlimited. |
| `mtu` | 1392 | 576-4096 | MTU offered in the handshake; each connection uses the smaller of the two peers' values. |
| `maximum_packet_size` | 32 MiB | > 0 | Largest packet `send` accepts and largest packet accepted from a peer. |
| `maximum_waiting_data` | 32 MiB | > 0 | Received data held per peer before more is dropped. |
| `duplicate_peers` | 4095 | 1-4095 | Connections accepted from one IP address. |
| `checksum` | `.Off` | `.Off`, `.Crc32`, `.Custom(fn([u8]) -> u32)` | Datagram checksum. Both peers must agree. |
| `compressor` | `.Off` | `.Off`, `.RangeCoder`, `.Custom { compress, decompress }` | Datagram compression. Both peers must agree. |
| `intercept` | `.None` | `.Some(fn(SocketAddr, mut Bytes) -> Verdict)` | Sees each received datagram of 1-4096 bytes before blenet parses it and returns `.Pass`, `.Rewritten`, `.Drop` or `.Emit`. |
| `outgoing_quota` | 32 MiB | > 0 | Packet bytes the host holds until they are sent or acknowledged. `send` and `broadcast` fail with `QueueFull` above it. |
| `event_quota` | 4096 | > 0 | `Intercepted` events waiting to be returned. Extra ones are dropped and counted in `stats().dropped_events`. |
| `instance_tag` | 0 | any | Ignored by `Host.open`, which picks a random tag so that IDs from another host fail with `WrongHost`. |

Hooks are plain functions (`fn`), which Blood does not let capture variables, so they cannot keep state.

### Error

| Variant | Returned when |
|---|---|
| `InvalidConfig { field }` | `Host.open` got a `Config` value out of range; `field` names it. |
| `WrongHost` | The `PeerId` belongs to another host. |
| `StalePeer` | The peer behind the `PeerId` has disconnected or was reset. |
| `NotConnected` | `send` targets a peer that has not finished connecting or is disconnecting. |
| `InvalidChannel` | `send` names a channel the peer does not have. |
| `PacketTooLarge` | The packet exceeds `maximum_packet_size` or needs more than 1,048,576 fragments. |
| `NoFreePeer` | `connect` found every peer slot in use. |
| `QueueFull` | The packet would take the host above `outgoing_quota`. |

`std.sys.IoError` comes from the system: `open` when the socket, the poller or the random source fails (a port already in use, for example), `service` for receive and poll errors other than those listed under Behavior to know, and `close` when the poller fails to close.

## Behavior to know

- One `service` call returns at most one event. Call it in a loop, with timeout 0 to collect the rest without waiting, until it returns `.None`. As in C, `service` returns as soon as a received datagram produces an event, and the acknowledgements for that datagram go out on the next call, so a program that stops calling `service` also stops acknowledging.
- `service(timeout_ms)` wakes up during the wait for retransmissions and pings that fall due, then keeps waiting until the timeout or the next event. C sleeps through the whole timeout instead. Timeouts of 86,400,000 ms (one day) or more are cut to 86,399,999 ms. C returns at once for timeouts close to `0xFFFFFFFF`, because the end time wraps.
- `Host` retries an interrupted send immediately. On any other send error, including `WouldBlock` and `ENOBUFS`, it drops that datagram, increments `stats().send_failures`, records the error in `last_send_error()` and continues with the next datagram. `service` keeps running. The engine retransmits reliable commands when their timers expire. Unreliable data is lost. See the [Host tests](src/host_tests.blood).
- Each `service` round reads at most 256 datagrams. Datagrams over 4096 bytes are skipped instead of truncated, a zero-byte datagram or `ECONNRESET`/`ECONNREFUSED` ends the round, and other receive errors fail `service` with `std.sys.IoError`.
- `Host` owns its socket, so it is linear: Blood rejects code that lets a `Host` go out of scope without passing it to `close`. One `Host` has one owner at a time.
- `close` sends nothing, like `enet_host_destroy`. To notify peers first, call `disconnect_now` for each one. It attempts to send DISCONNECT before returning and follows the same [send policy](src/host_loop.blood).
- A peer that stops answering is reset and reported as `Disconnected { reason: .Timeout }` with `data` 0. No datagram goes out for a timeout.

## Testing

```sh
blood check
blood lint
blood test
blood test --engine vm --skip-tag fs,native,sim,live
```

The `blood-linux` CI job runs all four on every push and pull request; the macOS and Windows jobs run the first three on `main`. [docs/testing.md](docs/testing.md) explains the test tags, the fuzz targets and how to replay a failure, [tools/interop/README.md](tools/interop/README.md) the C peer, the fault relay and the matrix, [docs/platforms.md](docs/platforms.md) the manual platform check, and [docs/benchmarks.md](docs/benchmarks.md) the engine benchmarks and their macOS arm64 baseline. `sh tools/ci/readme-snippets.sh` checks the Quick start code against `examples/`, and `sh tools/interop/upstream-map-check.sh ENET_DIR` checks that every `ENET_API` function and every `/// Port of` comment has a row in the upstream map.

## License

MIT, see [LICENSE](LICENSE). Code ported from ENet carries the ENet license notice in [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md).
