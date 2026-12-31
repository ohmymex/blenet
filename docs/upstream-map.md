# Upstream map

blenet follows `lsalzman/enet` commit `5aa1b68` (2026-12-21, version 1.3.18 plus later fixes). When upstream changes, read the C diff, find the matching Blood function below, and port the change the same way.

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
| `enet_crc32` | `packet.c:142-161` | `blenet.crc32`, `Crc32.new`, `Crc32.update`, `Crc32.finish` | `src/crc32.blood` |
| `crcTable` | `packet.c:106-140` | `CRC_TABLE` | `src/crc32.blood` |
| `ENET_TIME_LESS` | `include/enet/time.h` | `blenet.time_less` | `src/engine/time.blood` |
| `ENET_TIME_GREATER` | `include/enet/time.h` | `blenet.time_greater` | `src/engine/time.blood` |
| `ENET_TIME_LESS_EQUAL` | `include/enet/time.h` | `blenet.time_less_equal` | `src/engine/time.blood` |
| `ENET_TIME_GREATER_EQUAL` | `include/enet/time.h` | `blenet.time_greater_equal` | `src/engine/time.blood` |
| `ENET_TIME_DIFFERENCE` | `include/enet/time.h` | `blenet.time_difference` | `src/engine/time.blood` |
