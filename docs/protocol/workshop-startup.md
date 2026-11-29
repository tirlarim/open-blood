# WorkShop 8 startup on Windows ARM64

[Protocol contents](../../PROTOCOL.md)

Captured on 2026-11-23 with the 32-bit WorkShop 8 process and firmware
`0x13`. Windows used 64-byte buffers with `HidD_SetFeature` and
`HidD_GetFeature`. The API returned success for the transactions below.
All offsets include the report ID.

* `07 1f` followed by 62 zero bytes returned a header beginning
  `07 1f 00 00 00 00 00 00 00 22 ec 04 13`. This confirms the
  configuration usage and firmware version fields on the recovered unit.
* The application sent `07 11 00 00 80 00 00 00 03` with zero padding,
  then `07 0a` with zero padding. The first report matches the brightness
  write format documented for related Bloody mice. The startup trace alone
  does not establish the effect of `0x0a` or persistence after unplugging.
* The application requested `07 2f 00 24` and `07 2f 00 26`, both with
  zero padding. Their responses echoed the first four bytes and began
  their payload with `a4 a4 ff ff` and `a4 a4 a4 a4`, respectively.
  The data behind these headers and its relationship to button assignments
  remain to be verified.
* Startup also sent opcode `0x0d`. See the [CPI notes](cpi.md) for the fields
  confirmed by a controlled sensitivity change.
