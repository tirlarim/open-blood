# Memory backup on firmware `0x13`

[Protocol contents](../../PROTOCOL.md)

The feature reports below are 64 bytes with zero padding. Addresses count
16-bit words. The reply echoes the eight-byte header, followed by 56 bytes of
little-endian memory words.

| Purpose | Request prefix |
| --- | --- |
| Read a memory window | `07 02 00 <address-hi> <address-lo> 60 00 00` |
| Temporarily open reads | `07 25 00 00 52 49 18 22 01` |
| Close reads | `07 25 00 00 52 49 18 22 00` |

Read address `0x0200` before opening reads and after closing them. Its
payload is all zero when closed and contains firmware bytes when open.
The CLI advances 24 words per request, verifies the eight overlapping bytes
where present, and compares two readings of the full range
`0x0000–0x3fff`. It saves 32,768 bytes with no report headers. This format
captures the memory exposed by HID. Restoration is unverified.
