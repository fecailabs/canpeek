# canpeek

CAN bus frame codec, logger and player with SocketCAN live mode for authorised
vehicle and industrial lab testing (C).

canpeek works on classic CAN frames in two worlds: an offline side that parses,
formats, logs, decodes and diffs frames from files, and a live side that sends
and captures frames on Linux SocketCAN interfaces such as `vcan0` or a real
CAN adapter.

## Install

```bash
git clone https://github.com/fecailabs/canpeek && cd canpeek
make
```

Requires a C11 compiler and Linux with SocketCAN support (the `linux/can.h`
header). The offline modes (`parse`, `decode`, `diff`) work on any system that
compiles the offline sources; live modes are Linux only.

## Scope

canpeek is for authorised security testing and research. Only use it against
systems you own or are explicitly permitted to assess. Live modes assume a lab
setup, for example a `vcan0` loopback or an isolated bench bus.

## Frame text format

Frames are written `ID#PAYLOAD`:

| Example | Meaning |
| --- | --- |
| `123#DEADBEEF` | standard id, 4 data bytes `DE AD BE EF` |
| `1A2B3C4D#0102` | extended 29-bit id, 2 data bytes |
| `123#R` | remote request frame, dlc 0 |
| `123#R5` | remote request frame, dlc 5 |
| `123#` | standard id, empty payload |

Validation rules:

- 1 to 3 hex id digits are standard (11 bit, must be <= `7FF`);
  4 to 8 digits are extended (29 bit, must be <= `1FFFFFFF`).
- Payload is up to 16 hex characters (dlc <= 8), always an even count.
- `R` marks a remote request; an optional digit `0` to `8` sets its dlc.
- Lowercase hex input is accepted; all output is uppercase and canonical,
  so `parse 1a2b3c4d#01` prints `1A2B3C4D#01`.

## Log file format

Log files are candump style lines:

```
(1700000000.123456) vcan0 123#DEADBEEF
(1700000000.223456) vcan1 1A2B3C4D#0102
(1700000000.323456) vcan0 456#R
```

Each line is `(seconds.microseconds) interface frame`. Timestamps are
microsecond resolution; blank lines are skipped when reading. Files written by
`log` round-trip through `replay`, `decode` and `diff` exactly.

## Modes

```
canpeek <mode> [flags]
```

- `parse FRAMESPEC [--json]` - offline. Parse one frame and print it
  canonically, or as one JSON object with `--json`.

  ```bash
  canpeek parse 123#DEADBEEF
  123#DEADBEEF
  canpeek parse --json 1a2b3c4d#01
  {"id":"1A2B3C4D","dlc":1,"data":"01","extended":true,"rtr":false}
  ```

- `send -i IFACE FRAMESPEC` - live. Send one frame on the interface.
- `sniff -i IFACE [--filter ID] [--mask M] [--count N] [--json] [-q]` - live.
  Print captured frames as `iface frame` lines (or JSON objects). Stops after
  `--count` frames or on Ctrl-C (exit 0).
- `log -i IFACE -o FILE [--count N] [--filter ID] [--mask M] [-q]` - live.
  Capture frames with kernel receive timestamps into a log file.
- `replay -f FILE -i IFACE [--speed S] [-q]` - live. Read a log file and send
  its frames with the original inter-frame timing divided by `S`
  (`--speed 2.0` plays twice as fast). Stops cleanly on Ctrl-C.
- `decode -f FILE [--filter ID] [--mask M] [--json]` - offline. Render a log
  file as a table:

  ```
   seq time              iface    id       dlc data
     1 1700000000.123456 vcan0    123        4 DE AD BE EF
     2 1700000001.654321 vcan0    1A2B3C4D   2 01 02
  ```

- `diff -a FILE -b FILE` - offline. Set difference on id plus payload.
  Prints `+ frame` lines for frames only in `-b` and `- frame` lines for
  frames only in `-a`, each set deduplicated and sorted.

## Flags

| Flag | Meaning |
| --- | --- |
| `-i IFACE` | SocketCAN interface name |
| `-f FILE` | input log file (`replay`, `decode`) |
| `-o FILE` | output log file (`log`) |
| `-a FILE` / `-b FILE` | diff inputs |
| `--filter ID` | hex id filter, applies to `sniff`, `log`, `decode` |
| `--mask M` | hex id mask; defaults to `7FF` (or `1FFFFFFF` for extended filters) |
| `--count N` | stop after N captured or replayed frames |
| `--speed S` | replay time factor, must be > 0 |
| `--json` | one JSON object per frame where supported |
| `-q` | quiet: suppress frame printing (`sniff`) and summaries (`log`, `replay`) |
| `-version` | print version |
| `-h` | help |

A filter matches when `(id & mask) == (filter & mask)`; `--mask 700` with
`--filter 100` matches every id in the `100`-`1FF` range.

## Exit codes

- `0` success, including a clean stop on Ctrl-C.
- `1` runtime error: bad frame spec, unreadable or malformed log file, write
  or read failure after the interface was opened.
- `2` command line usage error.
- `3` the live CAN path is unavailable: creating, resolving or binding the
  SocketCAN socket failed (interface does not exist, or permission denied,
  for example without `CAP_NET_ADMIN`).

Exit 3 only ever comes from live modes (`send`, `sniff`, `log`, `replay`);
offline modes never exit 3. The absence of exit 3 means the interface was
opened successfully, not that any frame was sent or received: `sniff -i
vcan0 --count 5` can block forever on a quiet bus.

## Live lab setup

```bash
modprobe vcan
ip link add dev vcan0 type vcan
ip link set up vcan0
canpeek send -i vcan0 123#DEADBEEF
canpeek sniff -i vcan0 --filter 123 --count 4
canpeek log -i vcan0 -o capture.log --count 100
canpeek replay -f capture.log -i vcan0 --speed 2.0
```

Creating and raising a `vcan` interface requires root or `CAP_NET_ADMIN`;
opening an existing interface only requires read/write access to it.

## Build and test

```bash
make check
```

`make check` builds the tool and the `runtests` binary, an assert-style
runner that exits non-zero on any failure. It covers codec vectors, log
round-trips, id filtering, diff sets, the exact decode table text and the CLI
argument parser. Live sockets are deliberately not exercised by tests: they
run offline only. The CI workflow runs the same checks again under
AddressSanitizer and UndefinedBehaviorSanitizer.

## Limitations

- Classic CAN only: 8 data bytes, no CAN FD, no ISO-TP reassembly.
- No bus error statistics; a read failure aborts with exit 1.
- `log` timestamps use the kernel receive stamp at microsecond resolution.
- `diff` compares frames as id plus payload sets; timing and interface
  differences are ignored.

## License

MIT, see [LICENSE](LICENSE).
