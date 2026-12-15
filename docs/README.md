## Documentation for the vscpl2drv-parallel driver

**Document version:** ${/var/document-version} - ${/var/creation-time}
[HISTORY](./history.md)

The parallel port driver is a VSCP Level II driver that sets and clears the eight data pins (D0-D7) of a PC parallel port. A [CLASS1.CONTROL, TurnOn](https://grodansparadis.github.io/vscp-doc-spec/#/./class1.control?id=type5) event sets a pin and a [CLASS1.CONTROL, TurnOff](https://grodansparadis.github.io/vscp-doc-spec/#/./class1.control?id=type6) event clears it. The index of the event selects the pin. After each change the driver reports the new state of the pin with a [CLASS1.INFORMATION, On](https://grodansparadis.github.io/vscp-doc-spec/#/./class1.information?id=type3) or [Off](https://grodansparadis.github.io/vscp-doc-spec/#/./class1.information?id=type4) event.

With a relay board or a driver chip such as the ULN2803 on the port, this gives eight outputs for lamps, relays, LEDs and the like, controlled from the [VSCP daemon](https://github.com/grodansparadis/vscp), [VSCP Works](https://grodansparadis.github.io/vscp-works-qt/#/) or any other program that uses the VSCP Level II driver API.

* **Available for**: Linux and Windows
* **Driver Linux**: libvscpl2drv-parallel.so. Uses the kernel's `ppdev` interface (`/dev/parport0`); no root rights are needed.
* **Driver Windows**: vscpl2drv-parallel.dll. Uses the free [InpOut32/InpOutx64](https://www.highrez.co.uk/downloads/inpout32/) driver.
* A **simulated port** (`"device" : "simulate"`) lets you try the driver without a parallel port.

The level II driver API is [described here](https://grodansparadis.github.io/vscp-doc-spec/#/./vscp_driver_interfaces). With the simple interface API the VSCP level II driver uses it is also easy to use the driver with other software as a component.

* [Repository for the driver](https://github.com/grodansparadis/${/var/driver-name})
* This manual is available [here](https://grodansparadis.github.io/${/var/driver-name}), and [as a PDF](https://github.com/grodansparadis/vscpl2drv-parallel/releases/download/docs-latest/vscpl2drv-parallel.pdf)


## VSCP - the Very Simple Control Protocol (framework)

![VSCP logo](./images/logo_100.png)

VSCP is a free and open automation protocol for IoT and m2m devices. Visit [the VSCP site](https://www.vscp.org) for more information.

**VSCP is free.** Placed in the **public domain**. Free to use. Free to change. Free to do whatever you want to do with it. VSCP is not owned by anyone. VSCP will stay free and gratis forever.

The specification for the VSCP protocol is [here](https://grodansparadis.github.io/vscp-doc-spec/#/)

VSCP documentation for various parts of the protocol/framework can be found [here](https://docs.vscp.org/).

If you use VSCP please consider contributing resources or time to the project ([https://github.com/sponsors/grodansparadis](https://github.com/sponsors/grodansparadis)).


## Document license

This document is licensed under [Creative Commons BY 4.0](https://creativecommons.org/licenses/by/4.0/) and can be freely copied, redistributed, remixed, transformed, built upon as long as you give credits to the author.


[filename](./bottom-copyright.md ':include')
