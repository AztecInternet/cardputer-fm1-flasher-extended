# FM-1 AI Context Guide

## Mandatory reading order for Codex

1. Read root `AGENTS.md` and `docs/ARCHITECTURE_DECISIONS.md` (project governance is authoritative).
2. Read this guide and **one relevant focused map** from `AI_CONTEXT/maps/`.
3. Open only the actual source/header/test files required for the task.
4. Use `AI_CONTEXT/project-map.md` for filenames or `AI_CONTEXT/cpp-symbols.md` for symbols **only if focused maps are insufficient**.
5. Treat maps as navigation hints, never as proof of behaviour or a substitute for reading source.

## Focused maps

- `maps/inspector-map.md` — inspection service, presenter, UI
- `maps/fwsc-parser-map.md` — FWSC parser, artifact and recognition
- `maps/fm1pkg-map.md` — package recognition, registry and builder
- `maps/sd-readonly-map.md` — read-only SD access and catalog
- `maps/user-interface-map.md` — menus, screens, controls
- `maps/flashing-and-safety-map.md` — legacy flashing, recipes, preflight, recovery
- `maps/host-tests-map.md` — host test locations

## Token-saving rules

- Read the smallest relevant map first; do not dump every map or all source files.
- Search narrowly by path/symbol; expand only as evidence requires.
- Do not treat generated maps as design authority.
- Do not run tests, builds, Git commands, or firmware operations unless separately authorised under project governance.
- Keep installation authority `NONE` for inspection phases; never infer device destinations or compatibility from a name/type.
- Do not modify legacy flashing behaviour without explicit task scope.
- Generated maps are updated by `scripts/update-ai-context.sh` or the watcher; do not hand-edit them.
