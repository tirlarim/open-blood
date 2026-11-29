# Microcontroller

[Protocol contents](README.md)

The A70 uses a Sonix `SN8F22E88B`. These notes collect the parts of the
Sonix datasheet that explain the firmware analysis. Page numbers refer to the
[SN8F22E80B Series manual v1.9](https://www.sonix.com.tw/webapi/fl214237/SN8F22E87B_V1.9_EN.pdf).
The file is named after the `SN8F22E87B`, but the manual covers the whole
series, including the `SN8F22E88B` (LQFP48).

## Controllers in WorkShop's family table

[workshop-family-table.csv](../internal/research/workshop/workshop-family-table.csv)
names three Sonix controllers:

| Controller | Flash | Sonix manual |
| --- | ---: | --- |
| `SN8F2253B` | 10K × 16 bits | [SN8F2250B Series v1.2](https://www.sonix.com.tw/webapi/fl201496/SN8F2251B_V12_EN.pdf) |
| `SN8F2288` | 12K × 16 bits | [SN8F2280 Series v2.7](https://www.sonix.com.tw/webapi/fl217974/SN8F2288_V2.7_EN.pdf) |
| `SN8F22E88B` | 16K × 16 bits | [SN8F22E80B Series v1.9](https://www.sonix.com.tw/webapi/fl214237/SN8F22E87B_V1.9_EN.pdf) |

The [Kodec overview](http://www.kodec.com/sn8f2250.htm) lists the
`SN8F2253B` as low-speed USB, while the Sonix manual names USB 2.0 Full-Speed.
Only the `SN8F22E88B` has been checked against a real mouse here.

## Memory

| Area | Range | Notes |
| --- | --- | --- |
| Flash | `0x0000`–`0x3fff`, 16K words | Reset vector at `0x0000`, interrupt vectors at `0x0008`–`0x0017` (p. 19). `0x3ff8`–`0x3fff` is reserved for the system. |
| RAM | `0x000`–`0x3ff`, 1024 bytes | Four 256-byte banks. Bank 0 `0x80`–`0xff` holds the system registers. Banks 1–3 are general purpose (p. 28). |

`RBANK` (`0x87`) selects the bank for ordinary memory instructions. The
`B0` instructions (`B0MOV`, `B0BSET`, and so on) always address bank 0. The
firmware runs its lighting code with `RBANK = 1`. The lighting patches
keep their state in bank 3, which the datasheet confirms as general purpose
RAM.

The chip erases flash in 256-word pages and programs it in 32-word pages
(pp. 161–162). Sonix advises against erasing the first page, which holds the
vectors, and the last page, which holds the reserved area. This matches the
bootloader, which writes only `0x0100`–`0x3dff` (see
[bootloader recovery](bootloader-recovery.md)).

## Clock and the lighting tick

The internal oscillator runs at 16 MHz ±2% (p. 59). The instruction clock
`Fcpu` is `Fhosc/1` to `Fhosc/8`, chosen by a code option (p. 48). The
A70's setting has not been decoded.

Timer T0 counts at `Fcpu/2` to `Fcpu/256` and sets the `T0IRQ` flag
(`INTRQ0` bit 7) when it overflows (pp. 93–94). The A70 firmware sets
`T0M = 0x70` (`Fcpu/2`) and `T0C = 0` at `176c`–`176f`, so T0 overflows
every 512 instruction cycles. The main loop polls the flag at `1645`,
clears it, and runs the lighting dispatcher at `1842` once. At
`Fcpu = 16 MHz` that would be 32 µs per tick. The flag does not count
overflows, so a main loop pass that takes longer than one period skips ticks
and slows the lighting. The real tick rate therefore still has to be
measured on the mouse.

## Instruction notes

- Skip instructions (`CMPRS`, `INCS`, `INCMS`, `DECS`, `DECMS`, `BTS0`,
  `BTS1`, `B0BTS0`, `B0BTS1`) skip one instruction when the condition holds
  (p. 37).
- `B0ADD PCL, A`, `ADD PCL, A`, and `ADC PCL, A` carry into `PCH` when
  `PCL` overflows (pp. 25 and 39). Sonix still provides a macro that keeps
  jump tables inside one 256-word page. The lighting patches do the same.
- `MOVC` reads the word at `Y:Z` into `A` (low byte) and `R` (high byte).
  `Y` does not increase when `Z` overflows (p. 23). The firmware helpers
  `0230` and `023a` handle the carry.

## Sonix tools

Sonix publishes Windows tools only:

- **M2IDE** is the assembler, debugger, and programmer front end. Sonix
  lists `M2IDE_V149.zip` in its
  [software tools](https://www.sonix.com.tw/page/vg/SN8F27E61L?lang=3).
  The manual describes building and downloading an `.SN8` image for this
  chip on p. 174.
- **SN8 C Studio** is the C compiler. The
  [SN8 C Studio manual](https://www.sonix.com.tw/files/8867/0B574E62BC249B9CE05012ACA9643416)
  and the
  [SN-Link manual](https://www.sonix.com.tw/files/26453/4825AF0693276A19E050007F01004CAB)
  mention version V153. No working official installer link or target list
  has been confirmed.
- The **Smart Development Adapter** connects M2IDE to the chip's embedded
  ICE through a 4-wire bus (pp. 170–174).

This project does not need them. The lighting patches are assembled by
[a70_lighting_patches.py](../internal/research/firmware-patches/a70_lighting_patches.py)
and tested in the SN8 emulator of `bloody-firmware-lab`, which also contains
the open-source `assn8` assembler and `dissn8` disassembler.
