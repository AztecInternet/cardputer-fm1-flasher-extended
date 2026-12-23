# Lucide category icon assets

Source: [Lucide](https://lucide.dev/), installed `lucide` package v1.8.0.
The SVGs contain the original icon geometry and standard 24×24 view box.
See LICENSE.txt for the upstream ISC licence and Feather MIT notice.

The firmware uses antialiased 14×14 coverage masks derived from these SVGs.
No SVG renderer or additional library is required on the Cardputer.
The masks are stored in src/firmware_category_masks.h; regenerate with
`python3 third_party/lucide/generate_masks.py` (requires Inkscape and Pillow).
