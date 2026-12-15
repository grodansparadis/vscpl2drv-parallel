# FAQ

## The driver does not start: "Failed to open /dev/parport0: Permission denied"

The user that runs the driver is not in the group that owns the device. Add it (normally to `lp`) and log in again, or restart the daemon:

```bash
sudo usermod -aG lp vscp
```

## "Failed to open /dev/parport0: No such file or directory"

The ppdev module is not loaded, or the computer has no parallel port the kernel found. Try `sudo modprobe parport_pc ppdev` and look in the kernel log (`dmesg | grep parport`). A PCI/PCIe card shows up as `/dev/parport1` or later when the computer also has a built-in port.

## "Failed to claim /dev/parport0"

Another program has the port. With `exclusive` set, also the printer driver `lp` must not be using it.

## Windows: "Failed to load inpoutx64.dll"

Install InpOut (see [Install the driver](./install.md#windows)) and put the DLL next to *vscpl2drv-parallel.dll*, or set `inpout-dll` to its full path.

## Windows: "The InpOut kernel driver could not be started"

Run the program that loads the driver as administrator once, so InpOut can install its kernel driver.

## Do USB to parallel adapters work?

Mostly not. Most USB adapters are printer adapters: they appear as a printer (`/dev/usb/lp0`, or a USB printer port on Windows) and cannot set the data pins. Use a built-in port or a PCI/PCIe parallel port card.

## Can the driver read the input pins?

Not yet: it drives the data pins only.

## Where do I find the VSCP level II driver API specification?

[Here](https://grodansparadis.github.io/vscp-doc-spec/#/./vscp_driver_interfaces).

## Which license is used?

The driver code is released under the MIT license. The documentation is licensed under Creative Commons BY 4.0.

[filename](./bottom-copyright.md ':include')
