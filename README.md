# vscpl2drv-parallel

![License](https://img.shields.io/badge/license-MIT-blue.svg)
[![Linux](https://github.com/grodansparadis/vscpl2drv-parallel/actions/workflows/build-linux.yml/badge.svg?branch=master)](https://github.com/grodansparadis/vscpl2drv-parallel/actions/workflows/build-linux.yml?query=branch%3Amaster+is%3Asuccess)
[![Windows](https://github.com/grodansparadis/vscpl2drv-parallel/actions/workflows/build-windows.yml/badge.svg?branch=master)](https://github.com/grodansparadis/vscpl2drv-parallel/actions/workflows/build-windows.yml?query=branch%3Amaster+is%3Asuccess)
[![Project Status: Active](https://www.repostatus.org/badges/latest/active.svg)](https://www.repostatus.org/#active)

<img src="./logo.png" width="100">

**Documentation:** <https://grodansparadis.github.io/vscpl2drv-parallel/>

  * **Available for**: Linux, Windows
  * **Driver Linux**: libvscpl2drv-parallel.so
  * **Driver Windows**: vscpl2drv-parallel.dll

## Introduction

A VSCP Level II driver that sets and clears the eight data pins (D0-D7) of a PC parallel port.

* **CLASS1.CONTROL, TurnOn** sets a pin and **TurnOff** clears it. The index of the event (data byte 0) selects the pin; zone and subzone must match the driver's (255 = all).
* After each change the driver sends **CLASS1.INFORMATION, On** or **Off** for the pin.
* **CLASS2.LEVEL1.CONTROL** with the driver's GUID addresses one driver.
* **Linux**: the kernel's ppdev interface (`/dev/parport0`); no root rights needed, only the `lp` group.
* **Windows**: the free [InpOut32/InpOutx64](https://www.highrez.co.uk/downloads/inpout32/) driver and the port's I/O address (0x378 for LPT1).
* `"device" : "simulate"` gives a port in memory, to try the driver without a parallel port.

Set D3 from a VSCP tcp/ip link connection to the VSCP daemon:

```
send 0,30,5,,,,-,3,0,0
```

## Documentation

The manual is at <https://grodansparadis.github.io/vscpl2drv-parallel> and [as a PDF](https://github.com/grodansparadis/vscpl2drv-parallel/releases/download/docs-latest/vscpl2drv-parallel.pdf). The sources are in the [docs](./docs) folder.

## Build

Linux:

```bash
sudo apt install build-essential cmake libssl-dev libexpat1-dev pandoc
./build-unix.sh
```

Windows (vcpkg with `expat`, `openssl` and `pthreads`): adjust the paths in `build-windows.bat` and run it.

Everything else is fetched by CMake. `ctest --test-dir build` runs the tests. See [docs/build.md](./docs/build.md).

## Other sources of information

 * The VSCP site - https://www.vscp.org
 * The VSCP document site - https://docs.vscp.org/
 * VSCP discussions - https://github.com/grodansparadis/vscp/discussions

## License

The driver code is released under the [MIT license](./LICENSE). The documentation is licensed under Creative Commons BY 4.0.
