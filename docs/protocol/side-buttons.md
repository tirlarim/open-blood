# Side buttons on firmware `0x13`

[Protocol contents](../../PROTOCOL.md)

Changing the Back side button to F8 uploaded a 1,504-byte block starting
at word address `0x2600`, with the same 16-word chunk format as the
[CPI record](cpi.md). The two checksum words were `8dbe e99c` and matched
the DPI checksum formula.
WorkShop sent two end reports, `07 2f 01 26 00 00 00 00 a4 a4` and
`07 2f 01 26 01 00 00 00 a4 a4`, before leaving write mode. The default
profile later read from flash was 1,280 bytes and verified with the same
checksums. In both profiles the last indexed section plus ten words,
rounded up to a multiple of 16 words, gave the verified block length.
The uploaded profile contained the following paired action words:

| Location in the F8 profile | Words | Action |
| --- | --- | --- |
| `0x26db–0x26dc` | `2141 2041` | F8 |
| `0x26dd–0x26de` | `2510 2410` | Mouse Forward |
| `0x273b–0x273c` | `2508 2408` | Mouse Back in the other table |

In the later default button profile, the first table moved by 12 words
and held `2508 2408` for Back and `2510 2410` for Forward. The first
table starts 36 words after the index stored at word 11 of the block.
Its first six words are the left, right and middle mouse action pairs.
The inspector checks this prefix before decoding the next two pairs.

The first table in the verified 640-word A70 backup also contains
`2627 262e`, `2625 262e`, and `262a 262e` at zero-based slots 8, 9,
and 10. These pairs match the [Bloodless button table](https://github.com/jmcjm/Bloodless/blob/d0e5d55/PROTOCOL.md#button-table)
and the A70 WorkShop labels `CPI+`, `CPI-`, and `Mouse specific key` for
the top buttons. `3` was reserved as the mouse trigger for profile switching
in this configuration. The documented Back-to-F8 capture provides a keyboard
binding example on the A70. Bloodless also documents modifier and key
sequences for copy and paste on V7/V7M. Their execution on the A70 remains
unverified.

The [A60cir protocol notes](https://github.com/Vakarux12/bloody-sn8encode-re/blob/master/PROTOCOL.md)
describe comparable reports. [Bloodless](https://github.com/jmcjm/Bloodless)
documents the configuration of a different Bloody family.
