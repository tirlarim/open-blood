# Device identities and HID reads

[Protocol contents](../../PROTOCOL.md)

## Verified device identities

| State | VID:PID | Configuration usage | Firmware byte |
| --- | --- | --- | --- |
| Before the recovery | `09da:5575` | `ff32:04ed` | `0x0f` |
| After the recovery | `09da:5575` | `ff32:04ec` | `0x13` |
| After the second recovery | `09da:5575` | `ff32:04ef` | `0x13` |

The Windows guest lists the vendor-defined HID collection at `MI_02&COL05`
after recovery. The same unit previously appeared as `09da:d022` during the
failure. The normal configuration code in the response to `0x02` was `0x04ec`
before the recovery.

Read-only probes verified device identity, brightness 3 and the raw slot
table after the second recovery. The configuration family remained
`0x04ec`. Write and backup behavior on the `ff32:04ef` interface is
unverified.

## Verified reads on macOS

Use feature report ID `0x07` on USB interface 2. The tested macOS report length
is 64 bytes, including the ID. To read a field, send a zero-filled report
starting with the report ID and opcode, then request the reply with the same
report ID. Check the returned length and both header bytes before parsing.
Report offsets in these notes start at zero and include the report ID.

| Opcode | Confirmed response fields on firmware `0x0f` and `0x13` |
| --- | --- |
| `0x1f` | Bytes 10–11 hold the configuration usage in little-endian order. Byte 12 is the firmware version. |
| `0x11` | Byte 8 held the brightness level, which was 3 on the test unit. |
| `0x02` | Bytes 20–21 held the firmware family code in little-endian order. Bytes 24–55 held sixteen slot/value pairs. Physical button mappings and action codes require further verification. |

These are single read transactions. The observed slot pairs do not contain a
restorable profile.
