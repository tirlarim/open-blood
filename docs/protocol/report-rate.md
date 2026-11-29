# Reporting Rate on firmware `0x13`

[Protocol contents](../../PROTOCOL.md)

A WorkShop 8 capture covered all five slider positions on the A70.
Each Apply used the same code in byte 13 of the `07 0d` report and in
word 30 of the custom CPI block at `0x2400`.

| WorkShop rate | Device code |
| ---: | --- |
| 125 Hz | `0x08` |
| 250 Hz | `0x04` |
| 500 Hz | `0x02` |
| 1000 Hz | `0x01` |
| 2000 Hz | `0x11` |

The firmware loads the rate from word 30 of the selected CPI block at
startup. Byte 11 of the `07 01` status report returned by `07 06`
holds the active code. The rate applies across the presets in a CPI
profile. `bloody report-rate` shows the saved and active settings.

`bloody report-rate-set` updates word 30 at absolute word address
`0x241e` and recalculates the two custom CPI checksums. It uploads and
verifies the complete CPI block through the same path as `cpi-startup`.
The live `07 0d` request reuses the current preset index and its stored
CPI fields with the new rate code. This sequence skips the `07 13`
follow-up seen in the WorkShop capture.

The A70 reported 500 Hz immediately after the native write, with preset
4 still active. The flash dump differed only at words `0x2402`,
`0x2403`, and `0x241e`. After reconnecting USB the active and saved
settings both read 500 Hz. Restoring 2000 Hz returned the flash image to
its original state. These checks verify the configured rate. The USB
packet interval remains unmeasured.
