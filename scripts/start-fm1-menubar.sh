#!/bin/bash
set -euo pipefail
REPO="$HOME/Documents/fm1-flasher-extender/cardputer-fm1-flasher-extended"
BIN="$REPO/scripts/fm1-menubar"
if [ ! -x "$BIN" ]; then echo "Run install-fm1-menubar.sh first" >&2; exit 1; fi
if /usr/bin/pgrep -f "^${BIN}$" >/dev/null 2>&1; then exit 0; fi
/usr/bin/nohup "$BIN" </dev/null >/tmp/fm1-menubar.log 2>&1 &
