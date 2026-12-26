# Changelog

## 0.1.0 - 2026-12-26

Initial release.

### Added

- Offline frame codec: `parseFrame` and `formatFrame` for standard 11-bit and
  extended 29-bit ids, remote request frames and strict validation
  (`123#DEADBEEF`, `1A2B3C4D#0102`, `123#R5`, `123#`).
- Candump style log writer and reader with microsecond timestamps and blank
  line tolerance.
- Id and mask filtering shared by log reading and live sniffing.
- Live SocketCAN modes: `send`, `sniff`, `log` and `replay` with a speed
  factor and clean Ctrl-C stop; guarded with exit code 3 when the interface
  cannot be opened.
- Offline analysis modes: `parse`, `decode` (aligned table or JSON) and
  `diff` (sorted, deduplicated id-plus-payload set differences).
- Assert style test suite built as the `runtests` binary through `make check`:
  codec vectors, log round-trips, filter, diff sets, exact decode table text
  and CLI argument parsing; live sockets are not exercised.
