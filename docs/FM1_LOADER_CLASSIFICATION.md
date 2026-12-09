# Task 8.6.3a: read-only loader classification

The prepared FWSC package's logical reader supplies all bytes. The classifier
observes the type-100 loader and first 16 KiB of the packaged type-0 image. It
has no installation authority and never modifies a package or the device.

Header checks follow the historical original-FM-1 staging code from Felucca
1.8.2 (BSP 5942e68), ChoralRoot 0.43 (8068090), and JamesOS v1.0 (967e2f8,
build 3536, not exact build 3539). The marker is exactly 16 bytes within the
first 64 bytes beginning at loader offset 0x48, with the upstream inner-size
limit. The known official SHA-256 is the existing reference in
`official_legacy_ota.cpp`; a header-signature-only match is separate evidence.
The classifier additionally verifies the embedded body CRC and compares the
observed loader SHA-256 with the prepared package's digest. A failed read,
revision change, or digest mismatch returns unavailable evidence. A marker,
header signature, or successful checksum is not authenticity or compatibility.
The recorded flash-head fingerprints are of the package, not installed flash.

`PackageReport` exposes diagnostic evidence. Operation logs record the class,
checks and packaged flash-head fingerprints. Legacy selection, confirmation,
transport, writer and Inspector are unchanged. Source checks are bounded; no
full loader or flash-head allocation is required. No new destination semantics.

Host validation: `bash tests/run_fm1_ota_preflight_tests.sh` runs synthetic
classification and existing preflight tests. After compiling that runner,
`.pio/native-tests/fm1_ota_preflight_test --loader-fixtures CHORALROOT FELUCCA
JAMESOS SHRUB` (one command with the four paths in that order) checks the four
exact SHA-256-matched historical test packages. The optional real packages are
not distributed here. `--loader-only` runs the synthetic classification tests.
Target compatibility assessment and automatic preparation are separate tasks.
