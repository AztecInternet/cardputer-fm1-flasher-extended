# FM-1 NINJA

**A standalone firmware management, installation and recovery toolkit for the M-VAVE FM-1, built for the [M5Stack Cardputer ADV](https://docs.m5stack.com/en/core/Cardputer-Adv).**

*Version 1.0.0 Beta*

Carry a collection of FM-1 instruments on a microSD card, discover new firmware, install compatible packages and recover your synthesiser without taking a laptop to rehearsals.

## Why FM-1 NINJA?

Nason Liu's original [Cardputer FM-1 Flasher](https://github.com/nasonliu/cardputer-fm1-flasher) demonstrated that the Cardputer could be a standalone FM-1 firmware tool. As community firmware evolved, more complex packages and different update mechanisms presented new challenges. NINJA builds on that valuable USB and recovery foundation to keep the Cardputer ADV relevant as the FM-1 ecosystem develops.

The objective is to handle the complexity behind the scenes, minimise trial and error and make changing instruments straightforward for musicians. NINJA is a substantially evolved application, not simply a new interface for the original flasher.

**Different firmware. Different update engines. One installer.**

### Multipart firmware installation

The original ordinary installation workflow extracts the main `flash.bin` application image and writes the appropriate flash sectors. Newer packages may also contain update loaders and additional resources such as factory sounds. Installing the main image alone cannot install those extra components.

NINJA uses a request-driven installation engine that follows the FM-1's own update protocol over USB-MIDI. It validates package structure and component boundaries, checks applicable integrity information, preserves additional component data and streams the requested portions from microSD in bounded chunks. The FM-1's updater determines how to use those components; NINJA does not guess physical flash destinations. The engine handles supported loader and application stages, including USB reconnections between stages.

Development testing on the original FM-1 hardware included:

| Firmware | Development challenge |
|---|---|
| **JIANT** | Multipart installation including working factory patches. |
| **SHRUB and ChoralRoot** | Different multipart packages and updater characteristics, including USB reconnection and continuation. |
| **JamesOS and Felucca** | Different loader families and firmware transition behaviour. |
| **DUB-1 and Niagara Drift** | Community firmware identities and packaging conventions requiring corrected classification without weakening integrity checks. |

These are examples of NINJA's development and hardware testing, not a claim that every listed firmware was independently demonstrated to fail on the original Flasher. They are not an exhaustive compatibility list.

### Less trial and error

Before installation, NINJA examines the package and available device identity and update capabilities, selects a supported update path and asks for confirmation. It accommodates supported legacy, community, tagged and loader-state mechanisms, rejects invalid data requests and uses bounded timeouts and reconnection checks.

Some transitions depend on the currently installed firmware. For example, a direct JamesOS-to-SHRUB switch failed in testing, but installing Felucca first worked. NINJA can warn about that combination and suggest the intermediate step; it does not automatically install another instrument without the user's decision.

Where possible, NINJA checks the returning firmware identity. Supported Open firmware paths can provide additional build and capability information. A completed transfer without sufficient final confirmation is distinguished from a verified installation, with details retained in the operation log.

**Installation requires a USB-C data cable. Wi-Fi is used for catalogue access and downloads, not wireless flashing of the FM-1.** The underlying update protocol is sometimes called OTA, but NINJA communicates with it over USB-MIDI.

## Firmware Hub and offline library

The original Flasher introduced on-device browsing of [The Firmware Hub](https://thefirmwarehub.com). NINJA substantially expands that capability:

- An SD-backed catalogue supporting up to 1,024 entries, compared with the original 256-entry limit; a smaller 60-record in-memory catalogue is available without SD.
- Offline browsing of the saved catalogue, category browsing, search, and sorting by name, recent updates, popularity, trending activity or additions to the Hub.
- An Installable Only filter based on recognised download routes or matching local files, not a guarantee of hardware compatibility.
- Downloads from creators' GitHub releases or supported creator-hosted locations, with unavailable routes referred back to the developer's instructions.
- Save firmware for later or proceed to installation; reuse matching local packages without downloading again.
- Browse eligible `.fwsc` files in `/fm1/firmware/`, `/fm1/` or `/`, inspect file details and delete unwanted files with confirmation.
- Browse beyond the original 48-file limit using a compact index where memory permits, with bounded paging as a fallback.
- Up to 32 favourites shared between the Hub and SD library, identified by file size and SHA-256 rather than filename alone.

The Hub supplies catalogue metadata, not a guarantee that every entry can be installed. NINJA filters and indexes the catalogue for the FM-1, identifies itself when requesting it and limits catalogue refreshes to one attempt per rolling 24 hours, including failed attempts. The catalogue is credited to Sven Trogus and The Firmware Hub under [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/). Individual firmware packages retain their creators' licences.

### Download integrity and network security

The original Flasher already verified SHA-256 hashes. NINJA adds certificate-validated HTTPS, restricted download destinations and bounded redirects. Downloads must match the expected catalogue size and SHA-256, are staged in temporary storage, verified before promotion and checked again after saving. Unavailable or mismatched files are not silently replaced with arbitrary downloads.

These checks establish a match to the catalogue, not cryptographic author signing, malware detection or universal compatibility.

## Backups, recovery and advanced tools

NINJA retains the original full-flash backup, device CRC and recovery foundations, with improved workflows and diagnostics.

- Capture the FM-1's full 1 MiB flash to a `.bin` file and verify the capture and saved file against device CRC32.
- Calculate a SHA-256 fingerprint and create companion information containing device, firmware and integrity details. Use firmware-aware names and timestamps when reliable information is available.
- Learn recognised firmware identities from verified installations for future backup naming, including offline use. Unknown or ambiguous identities remain unknown.
- Use powered-on USB-MIDI or powered-off USB Key service connection workflows, with shared device information, backup, rescue and restart tools.
- Guided Rescue can reinstall the recovery bootloader to return a non-booting FM-1 to an update-capable state where possible. It offers a backup and warns before destructive actions.
- Advanced Raw SD Flash supports suitable application-area `.bin` images separately, with a mandatory verified backup, chip checks, protected-region handling and write verification.

**A full-flash capture is not a validated full-backup restoration facility.** Raw SD Flash is not a universal full-memory restore tool. Rescue can erase firmware, settings and presets; a backup may be explicitly skipped in Guided Rescue. Automatic rollback, individual preset restoration, factory reset and recovery from every failure are not guaranteed or provided as general-purpose facilities. Never interrupt an active write.

### Read-only Firmware Inspector

Examine files on microSD without connecting an FM-1 or modifying the files. The Inspector identifies supported formats from their contents, examines package structure and component information, checks applicable integrity data, reports damaged or unsupported packages and recognises a limited set of exact known releases.

Results are organised into Overview, Integrity, Contents, Compatibility and Technical views. Inspection is deliberately separate from installation: recognising a file or validating its structure does not prove hardware compatibility or authorise writing its components.

### Logs, diagnostics and power protection

Individual installation and recovery logs record relevant package and device checks, stages, errors, verification results and development build. The log viewer provides access to recent attempts. The general diagnostic log rotates at 2 MiB, retaining one previous archive; individual operation histories retain the latest 20 attempts separately.

Advanced diagnostics include read-only identity and update-capability queries, USB pin and pulse tests and the inherited PC handoff utility.

Cardputer battery monitoring warns about low or unknown readings and blocks starting firmware writes or destructive recovery at critically low charge. NINJA also asks users to ensure the FM-1 is sufficiently charged; it does not claim to read the battery level of every FM-1 firmware.

## Engineering for a small portable device

The Cardputer ADV has limited RAM and a 240 × 135 pixel display. Large catalogues, secure downloads, multipart packages and USB sessions compete for resources. NINJA streams package data from microSD, uses efficient catalogue storage and temporary browsing indexes, releases memory before demanding operations and separates protocol, interface and storage responsibilities. Connection cleanup and bounded retries address specific failures without disabling HTTPS verification.

Dedicated host-side regression suites cover package parsing, update state handling, reconnection, safety, downloads, SD browsing, logs and other components. These complement physical hardware testing; they do not establish universal firmware or hardware compatibility.

The redesigned interface uses clearer Barlow typography, high-contrast colours, consistent contextual controls, on-device help, chronological installation stages and friendlier result screens. Technical details remain available when needed rather than interrupting ordinary firmware changes.

### The scale of the evolution

| Source tree | C/C++ source and header files | Non-blank lines |
|---|---:|---:|
| Original Flasher at the fork baseline | 33 | 6,401 |
| FM-1 NINJA 1.0.0 Beta (r34) | 174 | 32,260 |

The same counting method is applied to `src/` in both trees, including generated source data but excluding tests, documentation and external dependencies. The roughly fivefold increase describes codebase size, not an authorship percentage or a measure of quality.

## Hardware and compatibility

- **Host:** M5Stack Cardputer ADV (ESP32-S3).
- **Instrument:** M-VAVE FM-1, connected using a USB-C data cable.
- **Storage:** FAT32 microSD card for firmware, catalogue, backups and persistent logs.
- **Network:** 2.4 GHz Wi-Fi for online browsing and downloads; not required for ordinary installation from saved packages.

The code recognises the older P25Q80H (`0x856014`) and newer UC25HQ80 (`0xB36014`) flash identifiers. Physical development and acceptance testing have concentrated on the older FM-1; full practical support for the newer revision remains unvalidated. Check each firmware creator's hardware requirements.

Cardputer Zero, Cardputer UNO Q, other Cardputer models and other instruments are not supported targets in this beta. Not every package, loader or firmware transition is supported. Keep both devices charged and connected throughout installation.

## Installation and use

When a beta release is available, obtain the appropriate Cardputer ADV binary and installation instructions from [Releases](https://github.com/AztecInternet/FM-1-Ninja/releases). The combined `firmware.factory.bin` is intended for installation at offset `0x0`; the application-only `firmware.bin` is intended for the application partition at `0x10000` in the matching partition layout. Do not confuse these images with FM-1 instrument firmware.

Insert a FAT32 microSD card, open Firmware Hub to browse and download instruments or use the SD library to select a saved compatible package. Connect the FM-1 with a USB-C data cable and follow the on-screen instructions. Use Advanced tools or guided Rescue only when needed and read the warnings before proceeding.

## Build from source

The project uses PlatformIO with the Cardputer ADV environment:

```bash
pio run -e cardputer-adv
```

The build produces application and combined factory binaries in `.pio/build/cardputer-adv/`. The project's export target is also available:

```bash
pio run -e cardputer-adv -t fm1_ninja_export
```

Developer documentation includes [FWSC inspection](docs/FWSC_INSPECTOR.md) and the [host-only FM1PKG format](docs/FM1PKG_FORMAT.md). The latter is not authorised for live flashing; historical host tools and simulation facilities should not be confused with shipped installation functionality.

## Continued development and support

NINJA is a free, independent project developed by Paul Randall for the FM-1 community. Its purpose is to keep the Cardputer ADV useful as new instruments and update mechanisms appear. Development will continue as needed, prioritising genuine compatibility problems, reliability, ease of use and feedback from musicians rather than adding complexity for its own sake.

The Cardputer ADV remains the primary platform. Suitable M5Stack hardware donated for development would provide an opportunity to investigate additional platforms, subject to feasibility and physical validation. This is not a promise of support for untested hardware.

## Origins, credits and licensing

FM-1 NINJA would not exist without **Nason Liu's [Cardputer FM-1 Flasher](https://github.com/nasonliu/cardputer-fm1-flasher)**. The original project proved the concept, and its USB and recovery foundations remain important to NINJA.

- **Paul Randall** — FM-1 NINJA development, copyright (c) 2026 Paul Randall.
- **Julius Vitkauskas** — [Cardputer Synth Rescue](https://github.com/jvitkauskas/cardputer-synth-rescue), [M-Flasher](https://github.com/jvitkauskas/m-flasher) and [m-bootloader](https://github.com/jvitkauskas/m-bootloader).
- **Andrey Grigoryev** — underlying JieLi protocol research, [jl-uboot-tool](https://github.com/kagaimiq/jl-uboot-tool).
- **Sven Trogus (zvenson)** — creator and maintainer of [The Firmware Hub](https://thefirmwarehub.com).
- [FM-1-transporter](https://github.com/kurogedelic/FM-1-transporter) and [flipper-fm1-recovery](https://github.com/merthsoft/flipper-fm1-recovery) — USB-key and calibration findings.
- The independent firmware developers, FM-1 community, M-VAVE and M5Stack for making this ecosystem possible.

NINJA's own code is MIT-licensed. Original and inherited code retains its respective copyright notices, and third-party components and community firmware retain their respective licences. See [LICENSE](LICENSE) and [THIRD-PARTY.md](THIRD-PARTY.md).

**FM-1 NINJA is not affiliated with or endorsed by M-VAVE or M5Stack.**
