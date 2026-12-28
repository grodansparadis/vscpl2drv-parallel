# Changes in vscpl2drv-parallel

Every change that goes into a release is listed here, newest release first.
Add each change under **Unreleased** when it is made. When a release is
tagged, rename **Unreleased** to the version and date, and start a new
**Unreleased** section above it.

## Unreleased

- Docs: link to the documentation at the top of the README
- vscp library b77097bc: VSCP event dates read from JSON and XML were one month late, and the legacy JSON key `vscpObId` is read
## v2026.12.11 - 2026-12-23

- Docs: install with apt from the VSCP apt repository, https://apt.vscp.org
- Fix: a log file that cannot be opened no longer stops the driver: it is reported, and the driver logs without it. The log file is only opened when file logging is enabled.
- Fix: debug and trace messages reach the log when its level asks for them (the logger itself held them back at info).

## v2026.12.9 - 2026-12-16

- Fix: VSCPRead failed at once with a timeout of four seconds or more (vscp_sem_wait refuses such waits); it now waits in parts.

## v2026.12.7 - 2026-12-15

- Fix (Windows): VSCPOpen hung. The handle map mutex is a pthreads mutex, but it was locked with LOCK_MUTEX, which waits on a Windows HANDLE there (the static initializer is the current process pseudo-handle, so the wait never ended)
- Fix (Windows): VSCPRead took an event from the empty receive queue when the wait timed out (vscp_sem_wait gives ETIMEDOUT, not -1, on Windows), which hung or corrupted the queue. It also never takes from an empty queue now (CANAL_ERROR_FIFO_EMPTY). The test fails after 120 s instead of hanging
- Docs: "Several ports" in the configuration page (one driver instance per port, how to tell the outputs apart)
- New driver, built on vscpl2drv-template: CLASS1.CONTROL TurnOn/TurnOff set and clear the data pins D0-D7 of a PC parallel port (index = pin, from `index-offset`; zone and subzone must match, 255 = all). CLASS2.LEVEL1.CONTROL with the driver's GUID does the same. After each change the driver sends CLASS1.INFORMATION On/Off for the pin (`report-state`), and optionally the state of all pins when it starts (`report-on-start`). `initial-value` and `close-value` set the pins when the driver starts and stops
- Linux: the port is reached through ppdev (`/dev/parportN`), with optional exclusive access; no root rights needed
- Windows: the port is reached through InpOut32/InpOutx64 (loaded when the port is opened) at the port's I/O address, or LPT1-LPT3
- `"device" : "simulate"` gives a port in memory, on both systems
- Test (`ctest`): loads the driver through the Level II driver API with a simulated port and checks the pins and the state events (31 checks)
- VSCPGetVersion gives the version as 26.12.N (the year in two digits), so it fits in 32 bits; the template's packing overflowed
- The handle map mutex is initialised statically, so it is also initialised on Windows
- docsify documentation (install, build, configure, events and pins, FAQ) with a print view and a PDF manual on the docs-latest release and on every release; man page vscpl2drv-parallel(1)
- CI: Linux and Windows builds with tests, packages and SHA256SUMS; the patch version is bumped on every push; PDF manual workflow
- The vscp submodule is replaced by a pinned vscp source tarball (FetchContent); the old parcon.c test program (raw I/O ports, root only) is removed
