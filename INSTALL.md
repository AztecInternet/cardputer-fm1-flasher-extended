# FM-1 Flasher Extended — AI Context Mapping

## Installation

Copy the `scripts` folder into the root of your existing `cardputer-fm1-flasher-extended` repository. Merge it with the existing `scripts` folder; do not replace the folder or delete existing scripts.

These are new script names and do not replace existing source files. The scripts generate `AI_CONTEXT/` inside the repository on first run.

## Apple Shortcuts

Create two macOS Shortcuts, each with a **Run Shell Script** action, using `/bin/zsh`:

**Start FM-1 AI Context**

```sh
/bin/bash "$HOME/Documents/fm1-flasher-extender/cardputer-fm1-flasher-extended/scripts/start-ai-context.sh"
```

**Stop FM-1 AI Context**

```sh
/bin/bash "$HOME/Documents/fm1-flasher-extender/cardputer-fm1-flasher-extended/scripts/stop-ai-context.sh"
```

To generate once without starting the watcher:

```sh
/bin/bash "$HOME/Documents/fm1-flasher-extender/cardputer-fm1-flasher-extended/scripts/update-ai-context.sh"
```

To check status:

```sh
/usr/bin/env python3 "$HOME/Documents/fm1-flasher-extender/cardputer-fm1-flasher-extended/scripts/ai-context-watcher.py" status
```

The watcher runs independently in the background, polls source files every two seconds and updates maps only when inputs change. Its PID and log live in `/tmp/` and are distinct from FlowTrack's.

## Codex task prefix

Add this to future Codex prompts (or to `AGENTS.md` after checking existing governance):

> Read `AGENTS.md`, `docs/ARCHITECTURE_DECISIONS.md` and `AI_CONTEXT/README.md` first. Read only the most relevant `AI_CONTEXT/maps/*-map.md` for this task, then inspect only the necessary real source and test files. Do not dump all maps or scan the entire repository. Maps are navigation indexes, not authoritative source. Follow all existing project governance, including no tests/build/Git operations during implementation.

## Notes

- The index is regex-based, not a full C++ parser. Validate details in source.
- No repository content is uploaded or transmitted by these scripts.
- No tests, builds, firmware flashes, Git commands or network calls are performed.
- Python 3 is required (macOS `python3` or Homebrew Python).
- Generated maps should be treated as disposable derived files; optionally ignore `AI_CONTEXT/.source-hashes.json` in Git.

## Make the mapping workflow mandatory for Codex

Open the repository's **existing** `AGENTS.md` and append the contents of `AGENTS-AI-CONTEXT-ADDENDUM.md` to its end. **Do not replace `AGENTS.md`**: it already contains important safety and workflow rules.

Do this once, after installing the scripts. The generated `AI_CONTEXT/README.md` provides the map names and reading order.

## First run and verification

Run the following once in Terminal (Ghostty is fine):

```sh
REPO="$HOME/Documents/fm1-flasher-extender/cardputer-fm1-flasher-extended"
/bin/bash "$REPO/scripts/update-ai-context.sh"
/bin/bash "$REPO/scripts/start-ai-context.sh"
/usr/bin/env python3 "$REPO/scripts/ai-context-watcher.py" status
```

Expected: `AI_CONTEXT/README.md`, `AI_CONTEXT/project-map.md`, `AI_CONTEXT/cpp-symbols.md`, and focused maps under `AI_CONTEXT/maps/` appear in the repository. Status reports the watcher running. Stop it with `scripts/stop-ai-context.sh` or your Stop Shortcut.
