#!/bin/bash
set -euo pipefail
REPO="$HOME/Documents/fm1-flasher-extender/cardputer-fm1-flasher-extended"
SRC="$REPO/scripts/fm1-menubar.swift"
BIN="$REPO/scripts/fm1-menubar"
if [ ! -f "$SRC" ]; then echo "Missing $SRC" >&2; exit 1; fi
/usr/bin/swiftc -O "$SRC" -o "$BIN"
chmod +x "$BIN"
echo "Installed $BIN"
