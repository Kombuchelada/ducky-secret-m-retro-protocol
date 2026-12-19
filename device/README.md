# The device

A Ducky Secret M Retro, USB `3233:000b`, firmware `V1.00.07`, on its cable. Everything
here was read on Linux from what the kernel had already cached. Nothing was sent to the
mouse to get it.

| File | What it is |
| --- | --- |
| [lsusb.txt](lsusb.txt) | `lsusb -v` for the mouse: device, configuration, three HID interfaces and their endpoints. It shows the report descriptors as unavailable; they are in the `.bin` files |
| `interface-0-report-descriptor.bin` | Raw report descriptor of interface 0, the mouse (67 bytes) |
| `interface-1-report-descriptor.bin` | Raw report descriptor of interface 1, the command interface (34 bytes) |
| `interface-2-report-descriptor.bin` | Raw report descriptor of interface 2, system, consumer and keyboard keys (134 bytes) |
| [hid-report-descriptors.txt](hid-report-descriptors.txt) | The three descriptors decoded item by item |

What matters for lighting:

- **Interface 1** takes the commands. Vendor usage page `0xFF00`, usage `0x01`, HID class
  with no subclass or protocol, string index 2.
- It has two interrupt endpoints, `0x04` OUT and `0x83` IN, 64 bytes each, `bInterval` 1.
  Reports are 64 bytes with no report ID in both directions.
- The device has no serial number string (`iSerial` 0).
- `bcdDevice` is `0.10`. The firmware version the mouse reports about itself, `V1.00.07`,
  comes from the `12 20` command ([PROTOCOL.md](../PROTOCOL.md#device-queries)).

To decode a descriptor again:

```sh
tools/decode-report-descriptor.py device/interface-1-report-descriptor.bin
```
