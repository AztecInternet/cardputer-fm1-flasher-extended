FM-1 Flasher Extended — stricter C/C++ symbol index

Replace only:
  cardputer-fm1-flasher-extended/scripts/generate-ai-context.py

Then run:
  REPO="$HOME/Documents/fm1-flasher-extender/cardputer-fm1-flasher-extended"
  /bin/bash "$REPO/scripts/update-ai-context.sh"

No changes to the watcher, other scripts, AGENTS.md or firmware.
The index deliberately omits ambiguous multiline or complex declarations.
