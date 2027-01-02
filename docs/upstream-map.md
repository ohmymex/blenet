# Upstream map

blenet follows `lsalzman/enet` commit `5aa1b68` (2026-12-21, version 1.3.18 plus later fixes). When upstream changes, read the C diff, find the matching Blood function below, and port the change the same way.

`sh tools/interop/upstream-map-check.sh ENET_DIR` checks this file against an ENet checkout at `5aa1b68` (`tools/interop/build.sh OUT` creates one in `OUT/enet`). Every `ENET_API` function in `include/enet/enet.h` must be named in the first column of a row, here or under [Not ported](#not-ported). Every `/// Port of` comment in `src/` must have a row that names its C identifier, the Blood item below the comment and that item's file. The `interop-harness` CI job runs the check.

| C function or struct | C file | Blood item | Blood file |
|---|---|---|---|
| `enet_protocol_command_size` | `protocol.c` | `blenet.wire.command_size` | `src/wire/constants.blood` |
| `ENetProtocolHeader` | `include/enet/protocol.h` | `blenet.wire.Header` | `src/wire/header.blood` |
| `ENetProtocolCommandHeader` | `include/enet/protocol.h` | `blenet.wire.CommandHeader` | `src/wire/command.blood` |
| `ENetProtocolConnect`, `ENetProtocolVerifyConnect` | `include/enet/protocol.h` | `blenet.wire.Connect` | `src/wire/command.blood` |
| `ENetProtocolSendFragment` | `include/enet/protocol.h` | `blenet.wire.Fragment` | `src/wire/command.blood` |
| `ENetProtocol` (12 commands) | `include/enet/protocol.h` | `blenet.wire.Body` | `src/wire/command.blood` |
| `enet_protocol_handle_incoming_commands` (header parse) | `protocol.c` | `blenet.wire.read_header` | `src/wire/header.blood` |
| `enet_protocol_handle_incoming_commands` (command parse loop) | `protocol.c` | `blenet.wire.CommandCursor.next` | `src/wire/command.blood` |
| `ENetSymbol` | `compress.c` | `blenet.compress.Symbol` | `src/compress/range_coder.blood` |
| `ENetRangeCoder` | `compress.c` | `blenet.compress.RangeCoder` | `src/compress/range_coder.blood` |
| `enet_range_coder_create` | `compress.c` | `blenet.compress.RangeCoder.new` | `src/compress/range_coder.blood` |
| `enet_symbol_rescale` | `compress.c` | `blenet.compress.RangeCoder.symbol_rescale` | `src/compress/range_coder.blood` |
| `enet_range_coder_compress` | `compress.c` | `blenet.compress.RangeCoder.compress` | `src/compress/range_coder.blood` |
| `enet_range_coder_decompress` | `compress.c` | `blenet.compress.RangeCoder.decompress` | `src/compress/range_coder.blood` |
| `enet_crc32` | `packet.c:142-161` | `blenet.crc32`, `Crc32.new`, `Crc32.update`, `Crc32.finish` (delegates to `std.hash.crc32` / `std.hash.crc32_from`) | `src/crc32.blood` |
| `ENET_TIME_LESS` | `include/enet/time.h` | `blenet.time_less` | `src/engine/time.blood` |
| `ENET_TIME_GREATER` | `include/enet/time.h` | `blenet.time_greater` | `src/engine/time.blood` |
| `ENET_TIME_LESS_EQUAL` | `include/enet/time.h` | `blenet.time_less_equal` | `src/engine/time.blood` |
| `ENET_TIME_GREATER_EQUAL` | `include/enet/time.h` | `blenet.time_greater_equal` | `src/engine/time.blood` |
| `ENET_TIME_DIFFERENCE` | `include/enet/time.h` | `blenet.time_difference` | `src/engine/time.blood` |
| `enet_list_begin` | `include/enet/list.h` | `blenet.list_begin` | `src/engine/list.blood` |
| `enet_list_empty` | `include/enet/list.h` | `blenet.list_is_empty` | `src/engine/list.blood` |
| `enet_list_next` | `include/enet/list.h` | `blenet.list_next` | `src/engine/list.blood` |
| `enet_list_previous` | `include/enet/list.h` | `blenet.list_prev` | `src/engine/list.blood` |
| `enet_list_insert` | `list.c` | `blenet.list_insert_before` | `src/engine/list.blood` |
| `enet_list_remove` | `list.c` | `blenet.list_remove` | `src/engine/list.blood` |
| `enet_list_move` | `list.c` | `blenet.list_move_to_end` | `src/engine/list.blood` |
| `ENetPeerState` | `include/enet/enet.h` | `blenet.PeerState` | `src/engine/types.blood` |
| `enet_host_create` | `host.c` | `blenet.Engine.new` | `src/engine/engine.blood` |
| `enet_peer_timeout` | `peer.c` | `blenet.Engine.set_timeout` | `src/engine/engine.blood` |
| `enet_peer_ping_interval` | `peer.c` | `blenet.Engine.set_ping_interval` | `src/engine/engine.blood` |
| `ENetChannel` | `include/enet/enet.h` | `blenet.Channel` | `src/engine/peer.blood` |
| `ENetOutgoingCommand` | `include/enet/enet.h` | `blenet.OutgoingCommand` | `src/engine/peer.blood` |
| `ENetIncomingCommand` | `include/enet/enet.h` | `blenet.IncomingCommand` | `src/engine/peer.blood` |
| `ENetPacket` | `include/enet/enet.h` | `blenet.Packet` | `src/engine/peer.blood` |
| `ENetAcknowledgement` | `include/enet/enet.h` | `blenet.Acknowledgement` | `src/engine/peer.blood` |
| `ENetPeer` | `include/enet/enet.h` | `blenet.Peer` | `src/engine/peer.blood` |
| `enet_packet_create` | `packet.c` | `blenet.packet_create` | `src/engine/peer.blood` |
| `enet_packet_destroy` | `packet.c` | `blenet.packet_destroy` | `src/engine/peer.blood` |
| `enet_peer_remove_incoming_commands` | `peer.c` | `blenet.remove_incoming_commands` | `src/engine/peer.blood` |
| `enet_peer_reset_incoming_commands` | `peer.c` | `blenet.reset_incoming_commands` | `src/engine/peer.blood` |
| `enet_peer_reset_outgoing_commands` | `peer.c` | `blenet.reset_outgoing_commands` | `src/engine/peer.blood` |
| `enet_peer_reset_queues` | `peer.c` | `blenet.peer_reset_queues` | `src/engine/peer.blood` |
| `enet_peer_on_connect` | `peer.c` | `blenet.peer_on_connect` | `src/engine/peer.blood` |
| `enet_peer_on_disconnect` | `peer.c` | `blenet.peer_on_disconnect` | `src/engine/peer.blood` |
| `enet_peer_reset` | `peer.c` | `blenet.peer_reset` | `src/engine/peer.blood` |
| `enet_peer_setup_outgoing_command` | `peer.c` | `blenet.setup_outgoing_command` | `src/engine/peer.blood` |
| `enet_peer_queue_outgoing_command` | `peer.c` | `blenet.queue_outgoing_command` | `src/engine/peer.blood` |
| `enet_protocol_change_state` | `protocol.c` | `blenet.change_state` | `src/engine/state.blood` |
| `enet_protocol_dispatch_state` | `protocol.c` | `blenet.dispatch_state` | `src/engine/state.blood` |
| `enet_protocol_notify_connect` | `protocol.c` | `blenet.notify_connect` | `src/engine/state.blood` |
| `enet_protocol_notify_disconnect` | `protocol.c` | `blenet.notify_disconnect` | `src/engine/state.blood` |
| `enet_peer_receive` | `peer.c` | `blenet.peer_receive` | `src/engine/state.blood` |
| `enet_protocol_dispatch_incoming_commands` | `protocol.c` | `blenet.dispatch_incoming_commands` | `src/engine/state.blood` |
| `enet_peer_send` | `peer.c` | `blenet.peer_send` | `src/engine/send.blood` |
| `enet_host_broadcast` | `host.c` | `blenet.Engine.broadcast` | `src/engine/send.blood` |
| `enet_protocol_find_sent_reliable_command` | `protocol.c` | `blenet.find_sent_reliable_command` | `src/engine/ack.blood` |
| `enet_protocol_remove_sent_reliable_command` | `protocol.c` | `blenet.remove_sent_reliable_command` | `src/engine/ack.blood` |
| `enet_peer_throttle` | `peer.c` | `blenet.peer_throttle` | `src/engine/ack.blood` |
| `enet_protocol_handle_acknowledge` | `protocol.c` | `blenet.handle_acknowledge` | `src/engine/ack.blood` |
| `enet_host_connect` | `host.c` | `blenet.Engine.connect` | `src/engine/connect.blood` |
| `enet_protocol_handle_connect` | `protocol.c` | `blenet.handle_connect` | `src/engine/connect.blood` |
| `enet_protocol_handle_verify_connect` | `protocol.c` | `blenet.handle_verify_connect` | `src/engine/connect.blood` |
| `enet_peer_queue_acknowledgement` | `peer.c` | `blenet.queue_acknowledgement` | `src/engine/receive.blood` |
| `enet_protocol_handle_ping` | `protocol.c` | `blenet.handle_ping` | `src/engine/receive.blood` |
| `enet_peer_dispatch_incoming_unreliable_commands` | `peer.c` | `blenet.dispatch_incoming_unreliable_commands` | `src/engine/incoming.blood` |
| `enet_peer_dispatch_incoming_reliable_commands` | `peer.c` | `blenet.dispatch_incoming_reliable_commands` | `src/engine/incoming.blood` |
| `enet_peer_queue_incoming_command` | `peer.c` | `blenet.queue_incoming_command` | `src/engine/incoming.blood` |
| `enet_protocol_handle_send_fragment` | `protocol.c` | `blenet.handle_send_fragment` | `src/engine/fragment.blood` |
| `enet_protocol_handle_send_unreliable_fragment` | `protocol.c` | `blenet.handle_send_unreliable_fragment` | `src/engine/fragment.blood` |
| `enet_protocol_handle_send_reliable` | `protocol.c` | `blenet.handle_send_reliable` | `src/engine/incoming.blood` |
| `enet_protocol_handle_send_unreliable` | `protocol.c` | `blenet.handle_send_unreliable` | `src/engine/incoming.blood` |
| `enet_protocol_handle_send_unsequenced` | `protocol.c` | `blenet.handle_send_unsequenced` | `src/engine/incoming.blood` |
| `enet_protocol_handle_incoming_commands` | `protocol.c` | `blenet.handle_incoming_commands` | `src/engine/receive.blood` |
| `enet_protocol_receive_incoming_commands` (intercept path) | `protocol.c` | `blenet.Engine.receive` | `src/engine/receive.blood` |
| `enet_peer_ping` | `peer.c` | `blenet.peer_ping` | `src/engine/tick.blood` |
| `enet_protocol_remove_sent_unreliable_commands` | `protocol.c` | `blenet.remove_sent_unreliable_commands` | `src/engine/tick.blood` |
| `enet_protocol_send_acknowledgements` | `protocol.c` | `blenet.send_acknowledgements` | `src/engine/tick.blood` |
| `enet_protocol_check_timeouts` | `protocol.c` | `blenet.check_timeouts` | `src/engine/tick.blood` |
| `enet_protocol_check_outgoing_commands` | `protocol.c` | `blenet.check_outgoing_commands` | `src/engine/tick.blood` |
| `enet_protocol_send_outgoing_commands` | `protocol.c` | `blenet.send_outgoing_commands`. With a checksum enabled and a negotiated peer MTU above 4092, `batch_limit` caps the batch at 4092 bytes before the checksum to fit the [4096-byte receive buffer](../src/engine/batch_limit_tests.blood). C ENet `5aa1b68` packs up to the peer MTU, then adds four checksum bytes (`protocol.c:1488-1490,1715`). | `src/engine/tick.blood` |
| `enet_host_flush` | `protocol.c` | `blenet.Engine.flush` | `src/engine/tick.blood` |
| `enet_peer_has_outgoing_commands` | `peer.c` | `blenet.peer_has_outgoing_commands` | `src/engine/disconnect.blood` |
| `enet_peer_disconnect` | `peer.c` | `blenet.peer_disconnect` | `src/engine/disconnect.blood` |
| `enet_peer_disconnect_now` | `peer.c` | `blenet.Engine.disconnect_now` | `src/engine/disconnect.blood` |
| `enet_peer_disconnect_later` | `peer.c` | `blenet.Engine.disconnect_later` | `src/engine/disconnect.blood` |
| `enet_protocol_handle_disconnect` | `protocol.c` | `blenet.handle_disconnect` | `src/engine/disconnect.blood` |
| `enet_host_bandwidth_throttle` | `host.c` | `blenet.bandwidth_throttle` | `src/engine/bandwidth.blood` |
| `enet_host_bandwidth_limit` | `host.c` | `blenet.Engine.bandwidth_limit` | `src/engine/bandwidth.blood` |
| `enet_peer_throttle_configure` | `peer.c` | `blenet.peer_throttle_configure` | `src/engine/bandwidth.blood` |
| `enet_protocol_handle_bandwidth_limit` | `protocol.c` | `blenet.handle_bandwidth_limit` | `src/engine/bandwidth.blood` |
| `enet_protocol_handle_throttle_configure` | `protocol.c` | `blenet.handle_throttle_configure` | `src/engine/bandwidth.blood` |
| `enet_host_service` (send phase) | `protocol.c` | `blenet.Engine.tick` | `src/engine/tick.blood` |
| `enet_host_service` | `protocol.c` | `blenet.Host.service` | `src/host_loop.blood` |
| `enet_host_check_events` | `protocol.c` | `blenet.Host.check_events` | `src/host.blood` |
| `enet_host_flush` (socket send) | `protocol.c` | `blenet.Host.flush` | `src/host_loop.blood` |
| `enet_host_create` (socket, poller, seed) | `host.c` | `blenet.Host.open` | `src/host.blood` |
| `enet_host_destroy` | `host.c` | `blenet.Host.close` | `src/host.blood` |
| `enet_host_random` | `host.c` | `blenet.host_random` | `src/host_loop.blood` |
| `enet_protocol_receive_incoming_commands` (receive loop) | `protocol.c` | `blenet.drain_rx` | `src/host_loop.blood` |
| `enet_time_get` | `unix.c`, `win32.c` | `blenet.now_ms_from_ns`, `blenet.host_now_ms` | `src/host_loop.blood` |
| `enet_socket_send` | `unix.c`, `win32.c` | `std.sys.Net.send_to` via `blenet.send_tx` | `src/host_loop.blood` |
| `enet_socket_receive` | `unix.c`, `win32.c` | `std.sys.Net.recv_from` via `blenet.drain_rx` | `src/host_loop.blood` |
| `enet_socket_wait` | `unix.c`, `win32.c` | `std.sys.Poll.wait` via `blenet.Host.service` | `src/host_loop.blood` |
| `enet_socket_create`, `enet_socket_bind` | `unix.c`, `win32.c` | `std.sys.bind_udp` via `blenet.Host.open` | `src/host.blood` |
| `enet_socket_set_option` (`ENET_SOCKOPT_NONBLOCK`) | `unix.c`, `win32.c` | `std.sys.Net.set_nonblocking` via `blenet.Host.open` | `src/host.blood` |
| `enet_socket_get_address` | `unix.c`, `win32.c` | `std.sys.Net.local_port` via `blenet.Host.open`, read back with `blenet.Host.local_addr` | `src/host.blood` |
| `enet_socket_destroy` | `unix.c`, `win32.c` | `std.sys.Net.close_quiet` via `blenet.Host.close` | `src/host.blood` |
| `ENetHost` (protocol fields) | `include/enet/enet.h` | `blenet.Engine` | `src/engine/engine.blood` |

## Not ported

| C function or field | C file | Reason |
|---|---|---|
| `enet_initialize`, `enet_initialize_with_callbacks`, `enet_deinitialize` | `unix.c`, `win32.c`, `callbacks.c` | blenet keeps no global state and allocates through Blood, so there is nothing to set up or tear down. |
| `enet_linked_version` | `callbacks.c` | `blenet.UPSTREAM_COMMIT` names the upstream commit; the package version is in `package.blood`. |
| `enet_time_set` | `unix.c`, `win32.c` | The Host reads `std.sys.Clock`; tests provide a test or simulated clock layer instead of setting the time. |
| `enet_socket_set_option` (`ENET_SOCKOPT_RCVBUF`, `ENET_SOCKOPT_SNDBUF`) | `unix.c`, `win32.c` | `Host.open` leaves the system defaults because `std.sys.Net` in Blood 0.0.30 has no setter for buffer sizes. `ENET_SOCKOPT_BROADCAST` is set via `std.sys.Net.set_broadcast` in `Host.open` (ignoring `ENOTSUP` for `std.sim.NetEnv`). |
| `enet_socket_get_option` | `unix.c`, `win32.c` | The ENet host never calls it. `std.sys.Net` reports socket errors as `std.sys.IoError`. |
| `enet_socket_listen`, `enet_socket_accept`, `enet_socket_connect`, `enet_socket_shutdown` | `unix.c`, `win32.c` | Socket helpers for applications; the ENet host never calls them on its UDP socket. |
| `enet_socketset_select` | `unix.c`, `win32.c` | The Host waits on its one socket with `std.sys.Poll`. |
| `enet_address_set_host_ip`, `enet_address_get_host_ip` | `unix.c`, `win32.c` | Addresses are `std.sys.SocketAddr`: `parse_ip(ip, port)` parses an IP literal with a port, and `addr.ip().text()` formats the IP without the port (`addr.text()` includes it). |
| `enet_address_set_host` | `unix.c`, `win32.c` | Forward name lookup is `std.sys.Dns.resolve` followed by `std.sys.SocketAddr.parse_ip`; keep it outside the `service` loop (neither example calls DNS). |
| `enet_address_get_host` | `unix.c`, `win32.c` | C runs a reverse DNS lookup and falls back to the numeric IP. `std.sys.Dns.resolve` is forward-only, so reverse DNS is left to the application. |
| `enet_packet_resize` | `packet.c` | Packets cross the API as bytes: `send` copies a `[u8]` and `Event.Received` carries a `Vec<u8>`. |
| `enet_host_compress`, `enet_host_compress_with_range_coder` | `host.c`, `compress.c` | Set `Config.compressor` (`.RangeCoder` or `.Custom`) before `Host.open`; it cannot change afterwards. |
| `enet_host_channel_limit` | `host.c` | Set `Config.channel_limit` before `Host.open`. |
| `enet_range_coder_destroy` | `compress.c` | Blood frees a `RangeCoder` with its owner. |
| `packetLoss`, `packetLossVariance`, `packetLossEpoch` | `include/enet/enet.h` | Upstream packet loss statistics are a v0.1 non-goal in the design. |
