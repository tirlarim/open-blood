# Key Response on firmware `0x13`

[Protocol contents](../../PROTOCOL.md)

The factory and custom button profile headers start at flash word addresses
`0x199c` and `0x2600`. Firmware uses the custom header when the low byte of
its first word is `0xa4`. Otherwise it uses the factory header. The low byte
of header word 6 holds one Key Response setting for all button tables in
the selected profile. CPI preset selection is independent of this setting.

The WorkShop slider shows 0–16 ms in 1 ms increments. The stored low byte
is the number of milliseconds plus one. The initial flash image had
`0x0001` at custom word `0x2606` with WorkShop showing 0 ms. WorkShop
uploaded `0x0008` at 7 ms and `0x0011` at 16 ms. After the 16 ms test,
two matching reads showed that only this word and the two custom button
profile checksums at `0x2602–0x2603` had changed. The factory header
still held `0x0001` at word `0x19a2`. Restoring 0 ms in WorkShop
returned the entire flash image to its initial state.

WorkShop applies Key Response changes only when the user selects Apply.
This saves and activates the selected delay in one operation. Apply uploads
the button profile, then sends a 64-byte feature report beginning with
`07 0c 00 00 00 00 00 00 06 80`.
WorkShop also sent this report at launch with the initial 0 ms setting.
Byte 10 contains the delay code. The `0x0c` handler writes it to
bank 0 RAM address `0x25`. The firmware also loads that RAM byte from
the selected button profile on startup. `bloody key-response` reads the
saved setting through the flash window protocol.

## Saving Key Response on macOS

`bloody key-response-set MS` requires a valid, enabled custom button
profile. It derives the block length from header word 13, adds ten words
and rounds up to a 16-word boundary. Both stored checksums must match
before the command edits the low byte of word 6 and recalculates them.

The command uploads the complete block through `07 20` and `07 2f`.
The chunks use `ffff` in both marker words. Two finish reports publish
the markers at `0x2600` and `0x2601`. After leaving write mode, the command
verifies the complete block with two matching flash reads. If the delay
was already saved, it skips the flash upload.

The command then sends `07 0c`. Byte 8 carries the button table limit
from the high byte of profile word 4, and byte 10 carries the delay code.
The firmware uses bit 7 of byte 9 to queue a button table change. The
command leaves that bit clear to keep the current table selected.

The macOS test saved 7 ms and read it back in the same USB session. A full
flash comparison found changes at `0x2602`, `0x2603`, and `0x2606` only.
The mouse retained 7 ms after disconnecting and reconnecting USB. Setting
0 ms again restored the original flash image byte for byte.
