# Upstream map

blenet follows `lsalzman/enet` commit `5aa1b68` (2026-12-21, version 1.3.18 plus later fixes). When upstream changes, read the C diff, find the matching Blood function below, and port the change the same way.

| C function or struct | C file | Blood item | Blood file |
|---|---|---|---|
| `enet_crc32` | `packet.c:142-161` | `blenet.crc32`, `Crc32.new`, `Crc32.update`, `Crc32.finish` | `src/crc32.blood` |
| `crcTable` | `packet.c:106-140` | `CRC_TABLE` | `src/crc32.blood` |
