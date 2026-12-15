% VSCPL2DRV-PARALLEL(1) VSCP Level II driver
% Åke Hedman, Grodans Paradis AB
% December 2026

# NAME

vscpl2drv-parallel - VSCP Level II driver for the data pins of a PC parallel port

# SYNOPSIS

**libvscpl2drv-parallel.so** (Linux), **vscpl2drv-parallel.dll** (Windows)

A VSCP Level II driver. It is loaded by the VSCP daemon (**vscpd**(8)), VSCP Works or any other program that uses the VSCP Level II driver API, and is configured with the JSON configuration file described below. The path of the configuration file is given to the driver when it is opened (**path-config** in the daemon's driver configuration).

# DESCRIPTION

The driver sets and clears the eight data pins D0-D7 of a PC parallel port. A CLASS1.CONTROL TurnOn event (class 30, type 5) sets a pin and a TurnOff event (type 6) clears it. Data byte 0 of the event is the index, which selects the pin: **index-offset** is D0 and **index-offset** + 7 is D7. Data bytes 1 and 2 are the zone and subzone, which must match the driver's (255 matches all). CLASS2.LEVEL1.CONTROL (class 542) with the driver's GUID in data bytes 0-15 does the same.

After each change the driver sends CLASS1.INFORMATION On (class 20, type 3) or Off (type 4) with the index of the pin and its zone and subzone.

On Linux the port is reached through the kernel's ppdev interface (*/dev/parport0*); the user needs read/write access to the device (normally the **lp** group). On Windows the free InpOut32/InpOutx64 driver is used, with the port's I/O address (such as 0x378). The device **simulate** gives a port in memory on both.

# CONFIGURATION

```json
{
    "debug" : false,
    "write" : false,
    "rx-filter" : "0,0,0,-,0,0,0,-",
    "max-queue-size" : 32000,
    "device" : "/dev/parport0",
    "exclusive" : false,
    "zone" : 0,
    "subzone" : 0,
    "index-offset" : 0,
    "initial-value" : 0,
    "close-value" : -1,
    "report-state" : true,
    "report-on-start" : false,
    "logging" : {
      "console-enable-log": false,
      "console-log-level" : "info",
      "file-enable-log": true,
      "file-log-level" : "info",
      "file-path" : "/var/log/vscp/vscpl2drv-parallel.log",
      "file-max-size" : 5242880,
      "file-max-files" : 7
    }
}
```

**device**
:   Linux: the ppdev device (default */dev/parport0*). Windows: the I/O address (default 0x378) or LPT1, LPT2, LPT3. **simulate**: a port in memory.

**exclusive**
:   Linux: ask for exclusive access to the port. Default false.

**inpout-dll**
:   Windows: name or path of the InpOut DLL. Empty: inpoutx64.dll (64-bit) or inpout32.dll (32-bit).

**zone**, **subzone**
:   Zone and subzone of the outputs (0-255, 255 = all). Default 0.

**index-offset**
:   Index of D0 (0-248). Default 0.

**initial-value**
:   Value written to D0-D7 when the driver starts (0-255, D0 is bit 0), or -1 to leave the pins. Default 0.

**close-value**
:   Value written to D0-D7 when the driver stops, or -1 (default) to leave the pins.

**report-state**
:   Send CLASS1.INFORMATION On/Off after each change. Default true.

**report-on-start**
:   Send On/Off for all eight pins when the driver starts. Default false.

**debug**
:   Log every event the driver gets. Default false.

**rx-filter**
:   VSCP filter for the events from the host the driver acts on. Default: all events.

**max-queue-size**
:   Maximum number of events in the send and receive queues. Default 32000.

**logging**
:   Console and rotating file logging: **console-enable-log**, **console-log-level**, **console-pattern**, **file-enable-log**, **file-log-level**, **file-pattern**, **file-path**, **file-max-size**, **file-max-files**. Levels: off, critical, error, warn, info, debug, trace.

# EXAMPLES

Set D3 from a VSCP tcp/ip link connection to the daemon:

    send 0,30,5,,,,-,3,0,0

Clear it:

    send 0,30,6,,,,-,3,0,0

# FILES

*/var/lib/vscp/drivers/level2/libvscpl2drv-parallel.so*
:   The driver (Linux).

*/usr/local/share/vscpl2drv-parallel/parallel.json*
:   Sample configuration (Linux).

*/dev/parport0*
:   The first parallel port (Linux, ppdev).

# SEE ALSO

**vscpd**(8), **vscp-send**(1), **vscpl2drv-template**(1)

The source code and the full documentation: <https://github.com/grodansparadis/vscpl2drv-parallel> and <https://grodansparadis.github.io/vscpl2drv-parallel>

The VSCP specification: <https://grodansparadis.github.io/vscp-doc-spec>

# COPYRIGHT

Copyright 2000-2026 Åke Hedman, Grodans Paradis AB. See the LICENSE file of the driver.
