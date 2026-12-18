# Install the driver

## Install with apt

Released packages (`vscpl2drv-parallel`) are served by the signed VSCP apt repository
[apt.vscp.org](https://apt.vscp.org), for Debian and Raspberry Pi OS (bookworm and trixie) and Ubuntu (jammy and noble).
Add the repository once:

```bash
curl -fsSL https://apt.vscp.org/vscp-archive-keyring.gpg \
  | sudo tee /usr/share/keyrings/vscp-archive-keyring.gpg >/dev/null
. /etc/os-release
echo "deb [signed-by=/usr/share/keyrings/vscp-archive-keyring.gpg] https://apt.vscp.org/ $VERSION_CODENAME main" \
  | sudo tee /etc/apt/sources.list.d/vscp.list
sudo apt update
```

then install with

```bash
sudo apt install vscpl2drv-parallel
```

and `sudo apt upgrade` brings new releases. Not every release is built for
every distribution and architecture: if apt does not find the package or the
newest version, take it from the
[releases page](https://github.com/grodansparadis/vscpl2drv-parallel/releases). See the
[VSCP apt repository](https://github.com/grodansparadis/vscp/wiki/VSCP-apt-repository) wiki page for more.

## Linux

Install the Debian package from the [releases](https://github.com/grodansparadis/vscpl2drv-parallel/releases) with

```bash
sudo apt install ./vscpl2drv-parallel_x.y.z.deb
```

The driver is installed to */var/lib/vscp/drivers/level2/libvscpl2drv-parallel.so* and a sample configuration file to */usr/local/share/vscpl2drv-parallel/parallel.json*.

### Access to the port

The driver uses the kernel's **ppdev** interface. Load the modules (most distributions load them when a parallel port is found):

```bash
sudo modprobe parport_pc
sudo modprobe ppdev
ls -l /dev/parport*
```

To load them at every boot, add `parport_pc` and `ppdev` to */etc/modules*.

`/dev/parport0` normally belongs to the group **lp**. The user that runs the driver (the *vscp* user for the VSCP daemon) must be a member of that group:

```bash
sudo usermod -aG lp vscp
```

No root rights and no raw I/O port access are needed.

If the printer driver `lp` has the port, the driver can still use it: ppdev shares the port between drivers. Set `exclusive` to `true` in the configuration to keep other drivers away while the driver runs.

### Use with the VSCP daemon

Add the driver to the daemon's configuration file (*/etc/vscp/vscpd.json*), see [Configure the driver](./configure.md), and put the driver's own configuration file in */etc/vscp/* (for example */etc/vscp/parallel.json*). Restart the daemon:

```bash
sudo systemctl restart vscpd
```

## Windows

Download the Windows ZIP from the [releases](https://github.com/grodansparadis/vscpl2drv-parallel/releases) and unpack it. It has *vscpl2drv-parallel.dll*, the DLLs it needs and a sample configuration file (*share/vscpl2drv-parallel/parallel.json*).

### Access to the port

Programs cannot reach I/O ports on Windows, so the driver uses the free **InpOut32/InpOutx64** driver:

1. Download InpOut from [highrez.co.uk](https://www.highrez.co.uk/downloads/inpout32/) (the "binaries only" package).
2. Put *inpoutx64.dll* (64-bit programs) or *inpout32.dll* (32-bit programs) next to *vscpl2drv-parallel.dll*, or give its path in `inpout-dll` in the configuration.
3. Run the program that loads the driver **as administrator once**: InpOut installs its kernel driver then. Later runs need no administrator rights.

Set `device` to the I/O address of the port. LPT1 is normally `0x378`; a PCI or PCIe parallel port card has another address, which Device Manager shows (the port's properties, *Resources*, the first *I/O Range*).

## Build from source

See [Build the driver from source](./build.md).

[filename](./bottom-copyright.md ':include')
