# Rescue image: FM-1

What the Cardputer writes with **Y** (guided) or **W** (advanced), `src/writer.cpp`: a fresh
bootloader and nothing else. Every other sector it may write is erased, so m-bootloader finds no
firmware at the next start and opens its recovery menu in **MIDI mode** by itself (m-bootloader
SPEC.md §11.6). The FM-1 then shows up on USB as `FM-1 Update` and takes firmware from a browser
installer, or M-VAVE's M-UPGRADE, over USB MIDI.

## FM-1 (`fm1/`)

| Range | Contents |
|---|---|
| `0x00000`-`0x03FFF` | `fm1/boot.bin`: [m-bootloader](https://github.com/jvitkauskas/m-bootloader) 2.3-6bc8f45 for the FM-1 (as bundled in [M-Flasher](https://github.com/jvitkauskas/m-flasher) 0.11.0), installed the way M-Flasher installs it |
| `0x04000`-`0xFEFFF` | erased: the old firmware and whatever it left (presets, settings, data) |
| `0xFF000`-`0xFFFFF` | never written (key_mac: factory Bluetooth address, where present) |

| File | Bytes | CRC32 | SHA-256 |
|---|---|---|---|
| `fm1/boot.bin` | 16384 | `A29F263D` | `e8f8046985c620493f59054a50a3330547ad7103b08bf97f8e42a284d92a694e` |

## How it is made

`tools/make_rescue_image.sh BOARD M-FLASHER-SRC OFFICIAL.fwsc` runs M-Flasher's own code
(`tools/rescuegen.rs` in a scratch copy of its source): m-bootloader installed with M-Flasher's
`build_short_boot_area` (m-bootloader 1.4 and newer reads no unit configuration) on the flash header,
file table and chip-key record of an official M-VAVE FM-1 package, checked together with that
package's app, of which only the boot area is kept. The boot area is byte-identical to the one
M-Flasher left on a real FM-1 when it installed m-bootloader 2.3 there.

## What installs a firmware afterwards

m-bootloader's MIDI mode was tested with SLOOP's, Felucca's, Melodee's and ChoralRoot's installers.
After a repair that left only the bootloader (by M-Unbricker, which writes this same image), an FM-1
took stock V15 and V16 from M-VAVE's M-UPGRADE and SLOOP from its installer, from MIDI mode. Baud
Girl's installer refuses MIDI mode: it needs a firmware running on the unit.

## Licences

- m-bootloader: MIT (`LICENSES/MIT-m-bootloader.txt`).
- The boot area's 160-byte flash header and file table and the 34-byte chip-key record come from an
  M-VAVE FM-1 package, as every installer that puts m-bootloader on a unit keeps them.
