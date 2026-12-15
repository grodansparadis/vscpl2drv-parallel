# Configure the driver

The driver is configured with a JSON file, or a JSON string given to the driver in place of the path to the file. Sample files are in the *resources/* folder of the repository and are installed with the driver: */usr/local/share/vscpl2drv-parallel/parallel.json* on Linux, *share/vscpl2drv-parallel/parallel.json* in the Windows ZIP.

## Adding the driver to the VSCP daemon

Add the driver to the level II driver section of the VSCP daemon configuration file (default */etc/vscp/vscpd.json*):

```json
"drivers" : {
  "level2" : [
    {
      "enable" : true,
      "name" : "parallel",
      "path-driver" : "/var/lib/vscp/drivers/level2/libvscpl2drv-parallel.so",
      "path-config" : "/etc/vscp/parallel.json",
      "guid" : "FF:FF:FF:FF:FF:FF:FF:FC:88:99:AA:BB:CC:DD:EE:FF"
    }
  ]
}
```

| Option | Description |
|--------|-------------|
| `enable` | The driver is loaded if `true`. |
| `name` | A name of your choice for the driver instance. |
| `path-driver` | Path to the driver. |
| `path-config` | Path to the driver configuration file (described below). |
| `guid` | GUID of the driver instance. The driver's state events carry it, and [CLASS2.LEVEL1.CONTROL](./using.md#addressing-the-driver-by-its-guid) events must be addressed to it. |

## Several ports

One driver instance drives one port. For a computer with several parallel ports, load the driver once per port, each with its own configuration file, its own GUID and its own `device`:

```json
"drivers" : {
  "level2" : [
    {
      "enable" : true,
      "name" : "parallel1",
      "path-driver" : "/var/lib/vscp/drivers/level2/libvscpl2drv-parallel.so",
      "path-config" : "/etc/vscp/parallel1.json",
      "guid" : "FF:FF:FF:FF:FF:FF:FF:FC:88:99:AA:BB:CC:DD:00:01"
    },
    {
      "enable" : true,
      "name" : "parallel2",
      "path-driver" : "/var/lib/vscp/drivers/level2/libvscpl2drv-parallel.so",
      "path-config" : "/etc/vscp/parallel2.json",
      "guid" : "FF:FF:FF:FF:FF:FF:FF:FC:88:99:AA:BB:CC:DD:00:02"
    }
  ]
}
```

**The device of each port**

* Linux: `/dev/parport0`, `/dev/parport1` and so on. A PCI/PCIe card usually comes after the built-in port; `dmesg | grep parport` lists the ports the kernel found.
* Windows: the I/O address of each port. A card's address is in Device Manager (the port's properties, *Resources*, the first *I/O Range*); use that number, not LPT1/LPT2.

**Telling the outputs apart**

* `index-offset`: give the first port 0 and the second 8. The sixteen outputs then have the indexes 0-15 in one zone. This is usually the simplest.
* `zone` or `subzone`: the same indexes 0-7 on both ports, but each port in its own zone or subzone.
* The GUID: [CLASS2.LEVEL1.CONTROL](./using.md#addressing-the-driver-by-its-guid) addressed to one instance's GUID.

The state events carry the instance's GUID, index, zone and subzone, so it is always clear which port a pin is on.

For the first example, */etc/vscp/parallel1.json* has `"device" : "/dev/parport0"` and `"index-offset" : 0`, and */etc/vscp/parallel2.json* has `"device" : "/dev/parport1"` and `"index-offset" : 8`. TurnOn with index 10 then sets D2 of the second port.

**Logging.** All instances in one program share one logger: the instance opened last decides the log file and the log levels. Give the instances the same `logging` settings.

## Driver configuration file

Linux:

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
      "console-pattern" : "[vscpl2drv-parallel %c] [%^%l%$] %v",
      "file-enable-log": true,
      "file-log-level" : "info",
      "file-pattern" : "[vscpl2drv-parallel %c] [%^%l%$] %v",
      "file-path" : "/var/log/vscp/vscpl2drv-parallel.log",
      "file-max-size" : 5242880,
      "file-max-files" : 7
    }
}
```

On Windows `device` is the I/O address of the port, and `inpout-dll` takes the place of `exclusive`:

```json
    "device" : "0x378",
    "inpout-dll" : "",
```

### device

The port.

* **Linux**: the ppdev device, `/dev/parport0` for the first port. Default `/dev/parport0`.
* **Windows**: the I/O address of the port, such as `0x378` (also written `888`), or `LPT1` (0x378), `LPT2` (0x278) or `LPT3` (0x3BC). Default `0x378`.
* `simulate` on both: a port in memory. Nothing is written to any hardware, but the driver acts and reports as with a real port. Use it to try the driver and its configuration.

### exclusive (Linux)

`true` asks the kernel for exclusive access, so no other driver (such as the printer driver `lp`) can use the port while the driver runs. Default `false`.

### inpout-dll (Windows)

Name or path of the InpOut DLL. Empty (the default) is *inpoutx64.dll* for a 64-bit program and *inpout32.dll* for a 32-bit one, searched for next to the driver and in the usual DLL locations.

### zone, subzone

The zone and subzone the outputs belong to (0-255). A TurnOn/TurnOff event acts only when its zone and subzone match; 255 in the event means all zones (or subzones). If the driver's own zone or subzone is 255, events for any zone (or subzone) are accepted. The driver's state events carry its zone and subzone. Default 0 and 0.

### index-offset

The index of pin D0. D0-D7 have the indexes `index-offset` to `index-offset` + 7. With two ports, give the second one offset 8 so the sixteen outputs have the indexes 0-15. 0-248, default 0.

### initial-value

The value (0-255) written to D0-D7 when the driver starts, D0 being bit 0. -1 leaves the pins as they are. Default 0 (all off).

### close-value

The value (0-255) written to D0-D7 when the driver stops. -1 (the default) leaves the pins as they are.

### report-state

`true` (the default): after each TurnOn/TurnOff the driver sends CLASS1.INFORMATION On or Off for the pin. `false`: no state events.

### report-on-start

`true`: when the driver starts it sends On or Off for all eight pins, so the rest of the system knows the state of the outputs. Default `false`.

### debug

`true` logs every event the driver gets (at debug level). Default `false`.

### write

Not used: the driver has no settings that can be changed remotely.

### rx-filter

Filter for the events from the host the driver acts on, on the form

```
priority,class,type,GUID,priority-mask,class-mask,type-mask,GUID-mask
```

`"0,0,0,-,0,0,0,-"` (the default) lets all events through. The driver acts only on TurnOn/TurnOff anyway; a filter can, for example, limit it to events from one GUID. The driver's own state events are not filtered. See the [VSCP specification](https://grodansparadis.github.io/vscp-doc-spec/#/) for VSCP filters.

### max-queue-size

Maximum number of events in the send and receive queues before events are dropped. Default 32000.

### Logging

| Option | Description | Default |
|--------|-------------|---------|
| `console-enable-log` | Log to the console. | `true` |
| `console-log-level` | One of `off`, `critical`, `error`, `warn`, `info`, `debug`, `trace`. | `info` |
| `console-pattern` | [spdlog pattern](https://github.com/gabime/spdlog/wiki/3.-Custom-formatting) for console log lines. | see above |
| `file-enable-log` | Log to a rotating log file. | `false` |
| `file-log-level` | One of `off`, `critical`, `error`, `warn`, `info`, `debug`, `trace`. | `info` |
| `file-pattern` | spdlog pattern for file log lines. | see above |
| `file-path` | Path to the log file. | `/tmp/vscpl2drv-parallel.log` (Linux), `vscpl2drv-parallel.log` (Windows) |
| `file-max-size` | Size in bytes at which the log file is rotated. | `5242880` |
| `file-max-files` | Number of rotated log files to keep. | `7` |

[filename](./bottom-copyright.md ':include')
