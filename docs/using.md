# Events and pins

## The pins

The driver drives the eight data pins of the port. On the usual 25-pin D-sub connector (DB-25) of a PC:

| Pin | Index (offset 0) | Connector pin |
|-----|------------------|---------------|
| D0 | 0 | 2 |
| D1 | 1 | 3 |
| D2 | 2 | 4 |
| D3 | 3 | 5 |
| D4 | 4 | 6 |
| D5 | 5 | 7 |
| D6 | 6 | 8 |
| D7 | 7 | 9 |
| Ground | | 18-25 |

With `index-offset` set, D0 has that index and D7 the index + 7.

A data pin is high (on) at about 3.3 or 5 V, depending on the port, and can give only a few mA. Use a buffer, a transistor or a driver chip such as the ULN2803 (eight outputs, up to 500 mA each) for relays, lamps and other loads; an LED with a 1 kΩ resistor to ground can be connected directly.

## Events the driver acts on

### CLASS1.CONTROL, TurnOn and TurnOff

[CLASS1.CONTROL, Type=5, TurnOn](https://grodansparadis.github.io/vscp-doc-spec/#/./class1.control?id=type5) sets a pin (high) and [CLASS1.CONTROL, Type=6, TurnOff](https://grodansparadis.github.io/vscp-doc-spec/#/./class1.control?id=type6) clears it (low).

| Data byte | Description |
|-----------|-------------|
| 0 | Index: the pin. `index-offset` is D0, `index-offset` + 7 is D7. |
| 1 | Zone (255 = all zones). Optional: a missing zone counts as 255. |
| 2 | Subzone (255 = all subzones). Optional: a missing subzone counts as 255. |

The event is ignored if the index is not one of the pins, or the zone or subzone does not match (see [zone, subzone](./configure.md#zone-subzone)). Other events are ignored.

### Addressing the driver by its GUID

[CLASS2.LEVEL1.CONTROL](https://grodansparadis.github.io/vscp-doc-spec/#/./class2.level1.control) (class 542) with the same types does the same, for an event addressed to one driver: data bytes 0-15 are the driver's GUID (`guid` in the daemon's configuration), followed by index, zone and subzone. An event with another GUID is ignored.

## Events the driver sends

After each TurnOn/TurnOff it acted on the driver sends the new state of the pin, unless `report-state` is `false`:

* [CLASS1.INFORMATION, Type=3, On](https://grodansparadis.github.io/vscp-doc-spec/#/./class1.information?id=type3) when the pin is set,
* [CLASS1.INFORMATION, Type=4, Off](https://grodansparadis.github.io/vscp-doc-spec/#/./class1.information?id=type4) when it is cleared,

with the index of the pin in data byte 0 and the driver's zone and subzone in bytes 1 and 2. The GUID of the event is the driver's GUID.

With `report-on-start` the driver sends On or Off for each of the eight pins when it starts.

## Examples

With the default configuration (index offset 0, zone 0, subzone 0), in the event string format of the [VSCP tcp/ip link protocol](https://grodansparadis.github.io/vscp-doc-spec/#/./vscp_tcpiplink) (`head,class,type,obid,datetime,timestamp,GUID,data`):

Set D3 (connector pin 5):

```
send 0,30,5,,,,-,3,0,0
```

The driver answers with `CLASS1.INFORMATION, On` and the data `3,0,0`.

Clear D3:

```
send 0,30,6,,,,-,3,0,0
```

Set D7 whatever zone the driver is in:

```
send 0,30,5,,,,-,7,255,255
```

In [VSCP Works](https://grodansparadis.github.io/vscp-works-qt/#/) send CLASS1.CONTROL, TurnOn with the data `3,0,0` from a session window to the daemon, and watch the On event come back.

## Try it without a parallel port

Set `"device" : "simulate"` in the configuration. The driver then keeps the pins in memory and answers exactly as with a port. With `"debug" : true` and the log level `debug` the log shows every change:

```
[vscpl2drv-parallel] D3 on (index 3), D0-D7 = 0x08.
```

## Decision matrix and automation

The driver has no decision matrix of its own. Send TurnOn/TurnOff from whatever should control the outputs: another node's decision matrix, the VSCP daemon's automation, a script, Node-RED or Home Assistant through MQTT. Because the events use zone and subzone, a switch node that sends TurnOn/TurnOff for a zone controls the driver's outputs in that zone as it would any other VSCP output node.

[filename](./bottom-copyright.md ':include')
