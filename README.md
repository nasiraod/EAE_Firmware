# EAE Firmware

> This README file is AI-generated.

A cooling-loop controller: a 7-state state machine (`INIT`, `SELF_TEST`, `IDLE`,
`STARTING`, `RUNNING`, `POST_COOL`, `FAULT`) drives a PID controller that
commands a cooling actuator to track a setpoint. A TCP server on port `5656`
simulates the CAN interface a real vehicle controller would use to send
setpoint/measurement/command updates.

**Note on CAN simulation**: this project doesn't have access to real CAN
hardware/bus, so TCP communication (`IPC_THREAD` in `main.cpp`, listening on
port `5656`) is used to simulate CAN network communication — sending and
receiving the same kind of setpoint/measurement/command traffic a real CAN
interface would carry, over TCP instead.

## Building

### Option 1: CMake (recommended)

```bash
cmake -B build
cmake --build build
./build/main
```

### Option 2: VS Code task

Open the project in VS Code and run **Cmd+Shift+B** (or run the
**"C/C++: g++ build EAE firmware"** task from the task picker). This compiles
`main.cpp` + `pid.c` together and produces `./main` in the project root.

Do **not** use the debugger's default "C/C++: g++ build active file" task —
it only compiles `main.cpp` alone and will fail to link with
`PIDController_Init`/`PIDController_Update` undefined.

## Running

```bash
./build/main        # or ./main, depending on how you built it
```

On startup it prints:
```
Server listening on port 5656...
```

The state machine ticks every 100ms. With no commands sent, it starts in
`IDLE` with `setpoint = 5.0` and `measurement = 0.0`, and stays there
(`measurement` never exceeds `setpoint`, so nothing happens) until you drive
it via the command interface below.

## Command interface

Connect to `127.0.0.1:5656` over TCP and send one command per line (ASCII
text, newline-terminated). The server responds with either `OK: ...` or an
error plus usage text.

| Command | Effect |
|---|---|
| `SP, <value>` | Set the setpoint, e.g. `SP, 25` |
| `MEAS, <value>` | Set the measurement, e.g. `MEAS, 28` |
| `FR0` / `FR1` | Set fault recovery to false / true |
| `IGN0` / `IGN1` | Set ignition to false / true |
| `help` | Show usage (also shown for any unrecognized input) |

### From a terminal

```bash
printf 'SP, 25\n' | nc -w 1 127.0.0.1 5656
printf 'MEAS, 30\n' | nc -w 1 127.0.0.1 5656
```

(On Ubuntu, install `netcat-openbsd` first if `nc` isn't present:
`sudo apt install netcat-openbsd`.)

### Using tcp_client

`tcp_client.c` is a minimal C client built alongside `main` (see
[Building](#building) above — `cmake --build build` produces
`build/tcp_client`). It connects to `127.0.0.1:5656`, sends one command
given as its argument, prints the response, and exits.

```bash
./build/tcp_client "SP, 25"
./build/tcp_client "MEAS, 30"
./build/tcp_client IGN0
./build/tcp_client            # no argument -> sends "help"
```

Like `nc`, each invocation opens a new connection, sends one line, reads the
reply, and closes — so run it once per command.

### Driving a full state cycle

The state machine only leaves `IDLE` once `measurement > setpoint + 2.0`
(the `START_MARGIN`), and only leaves `POST_COOL` once `measurement <
setpoint - 2.0` (the `STOP_MARGIN`) **and** at least 3 seconds
(`postCoolDurationMs`) have passed since `RUNNING` was left. `RUNNING` itself
only transitions to `POST_COOL` once `ignition` is set false.

A full cycle:
```bash
printf 'SP, 25\n'   | nc -w 1 127.0.0.1 5656   # set target
printf 'MEAS, 30\n' | nc -w 1 127.0.0.1 5656   # IDLE -> STARTING -> RUNNING
printf 'IGN0\n'     | nc -w 1 127.0.0.1 5656   # RUNNING -> POST_COOL
printf 'MEAS, 20\n' | nc -w 1 127.0.0.1 5656   # let POST_COOL's condition pass
# wait 3+ seconds for the POST_COOL dwell timer
printf 'IGN1\n'     | nc -w 1 127.0.0.1 5656   # re-arm for the next cycle
```

Watch the server's own console output — `Setting cooling level to: X` — to
see the PID output track the error and settle, then return to `0` once
`IDLE` is reached again.

## Using Packet Sender

[Packet Sender](https://packetsender.com/download) is a free GUI tool for
sending TCP/UDP packets, useful if you'd rather click than type `nc`
commands.

1. Download and open Packet Sender.
2. In the send panel, set:
   - **Address**: `127.0.0.1`
   - **Port**: `5656`
   - **Protocol**: `TCP` (not UDP)
3. In the ASCII/text field, type a command, e.g. `SP, 25`.
4. Before sending, enable Packet Sender's **TCP Server** option so it's
   actively listening for the reply on that connection — without it, the
   firmware's response can arrive and simply not be captured/displayed even
   though the command itself was applied.
5. Click **Send**.
6. The response (`OK: setpoint set to 25.000000`, or an error/usage message)
   appears in Packet Sender's packet log at the bottom of the window.

Each send opens a new TCP connection, sends the line, and the server closes
that connection after replying — this matches the server's current
one-client-at-a-time design, so there's no need to keep a connection open
between commands.

## Project layout

- `main.cpp` — state machine, PID wiring, and the TCP command server
  (`IPC_THREAD`)
- `pid.c` / `headers/pid.h` — the PID controller module, adapted from
  [Phil's Lab #6 (Philip Salmony)](https://www.youtube.com/watch?v=zOByx3Izf5U)
  and its [reference code](https://github.com/pms67/PID)
- `tcp_client.c` — minimal command-line client for the TCP interface
- `CMakeLists.txt` — CMake build (no external dependencies currently)
- `.vscode/tasks.json` — VS Code build tasks

## Requirements checklist

- [x] Simulate sending and receiving data over CANBUS
    - `IPC_THREAD`'s TCP command interface stands in for CAN
- [x] Use a PID loop
    - `pid.c` / `headers/pid.h`, driven from `RUNNING`
- [x] Create a state machine
    - `INIT` / `SELF_TEST` / `IDLE` / `STARTING` / `RUNNING` / `POST_COOL` /
      `FAULT` in `main.cpp`
- [x] Pass command line arguments for setpoints
    - `./main "SP,25"` sets the initial setpoint at launch; falls back to
      the default on missing/bad input
- [x] Use external dependencies managed by CMake or Vcpkg
    - GoogleTest, fetched and built via CMake's `FetchContent` (pinned to
      tag `v1.18.0`)
- [x] Build on Linux, use a shell script to launch and pass params at
      runtime (or MSYS2 + Python)
    - `run_me.sh` builds, runs the test suite, launches `main` with a CLI
      setpoint, and drives it via `tcp_client` at runtime; verified building
      and running on Ubuntu
- [x] Use GTest to implement unit testing
    - `tests/test_pid.cpp`; run via `./build/test_pid` or
      `ctest --test-dir build`
- [x] Do not ship dependencies; static-link or use the build system
    - GoogleTest is fetched at configure time by CMake and statically linked
      (`libgtest_main.a`, `libgtest.a`); nothing vendored into the repo
