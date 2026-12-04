# Barlow font source

`BarlowSemiCondensed-SemiBold.ttf` and `BarlowSemiCondensed-Medium.ttf` are
unmodified copies obtained from the
authoritative Barlow project repository:

- Project: Barlow by The Barlow Project Authors
- Source: `https://github.com/jpt/barlow`
- Upstream path: `fonts/ttf/BarlowSemiCondensed-SemiBold.ttf`
- Upstream path: `fonts/ttf/BarlowSemiCondensed-Medium.ttf`
- Copyright: Copyright 2017 The Barlow Project Authors
- License: SIL Open Font License, Version 1.1

The firmware does not parse
or ship the TTF at runtime; `tools/make_inspector_fonts.swift` uses macOS
CoreText/CoreGraphics to create printable-ASCII, native-size bitmap derivatives
for the Inspector. `tools/make_inspector_fonts.py` is an equivalent Pillow-based
generator for other development environments. Those generated font
assets remain Font Software under the SIL OFL 1.1 and are identified as such in
their generated source header.