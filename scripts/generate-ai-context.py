#!/usr/bin/env python3
"""Generate compact, navigation-only C/C++ maps for FM-1 Flasher Extended."""
from pathlib import Path
from datetime import datetime
import hashlib
import json
import re
import sys

ROOT = Path(__file__).resolve().parent.parent
OUT = ROOT / 'AI_CONTEXT'
MAPS = OUT / 'maps'
SOURCE_DIRS = ('src', 'include', 'lib', 'test', 'tests')
SOURCE_EXT = {'.c', '.cc', '.cpp', '.cxx', '.h', '.hh', '.hpp', '.hxx', '.ino'}
EXCLUDE = {'.git', '.pio', '.platformio', 'build', 'dist', 'node_modules', 'AI_CONTEXT', '.venv', 'venv'}
MAX_SYMBOLS = 30
# Conservative single-line declaration finder: avoid matching if/while/calls.
TYPE_DECL = re.compile(r'^\s*(?:(?:template\s*<[^;{}]*>\s*)?)(?:class|struct|union|enum(?:\s+class)?|namespace)\s+[A-Za-z_]\w*(?:::\w+)*\b')
ALIAS_DECL = re.compile(r'^\s*(?:using\s+[A-Za-z_]\w*\s*=|typedef\s+.+\s+[A-Za-z_]\w*\s*;)')
# Navigation-only recogniser. Prefer omitting ambiguous declarations to indexing calls.
FUNCTION_HEAD = re.compile(
    r"^\s*(?P<prefix>.*?)\b(?P<name>~?[A-Za-z_]\w*(?:::(?:~?[A-Za-z_]\w*))*)\s*\("
)
TYPE_WORDS = re.compile(r"^[A-Za-z_][\w:<>]*$")
CONTROL = {'if', 'for', 'while', 'switch', 'catch', 'return', 'sizeof',
           'alignof', 'static_assert', 'else', 'do', 'delete', 'new', 'throw',
           'co_return', 'co_await', 'requires'}
MODIFIERS = {'static', 'inline', 'virtual', 'constexpr', 'consteval', 'extern',
             'friend', 'explicit', 'const', 'volatile', 'signed', 'unsigned',
             'long', 'short', 'auto', 'typename', 'register', 'mutable'}

def declaration(line):
    stripped = line.strip()
    if not stripped or stripped.startswith(('/', '*', '#')) or stripped in ('public:', 'private:', 'protected:'):
        return False
    if TYPE_DECL.match(line) or ALIAS_DECL.match(line):
        return True
    # A declaration must have an unambiguous signature ending, not a call
    # embedded in an expression or statement. Multiline signatures are omitted.
    if not (stripped.endswith('{') or stripped.endswith(';') or stripped.endswith('= 0;')
            or stripped.endswith('= default;') or stripped.endswith('= delete;')):
        return False
    if any(token in stripped for token in ('->', '+=', '-=', '==', '!=', '&&', '||')):
        # trailing-return declarations are omitted intentionally.
        return False
    m = FUNCTION_HEAD.match(line)
    if not m:
        return False
    name = m.group('name').split('::')[-1]
    if name in CONTROL:
        return False
    prefix = m.group('prefix').strip()
    if not prefix and '::' not in m.group('name') and not name.startswith('~'):
        return False
    # Return types cannot contain calls, literals, assignments or member access.
    if any(ch in prefix for ch in '()=.!?+/-\"\''):
        return False
    words = prefix.replace('*', ' ').replace('&', ' ').split()
    if words and not all(TYPE_WORDS.fullmatch(w) for w in words):
        return False
    if words and (words[0] in CONTROL or all(w in MODIFIERS for w in words)):
        return False
    # For scoped constructors/destructors, an empty prefix is legitimate.
    if not words:
        parts = m.group('name').split('::')
        if len(parts) < 2 or parts[-1].lstrip('~') != parts[-2]:
            return False
    # Validate balanced parameter parentheses and the declaration suffix.
    opening = m.end() - 1
    depth = 0
    closing = -1
    for i in range(opening, len(line)):
        if line[i] == '(':
            depth += 1
        elif line[i] == ')':
            depth -= 1
            if depth == 0:
                closing = i
                break
    if closing < 0:
        return False
    parameters = line[opening + 1:closing].strip()
    if words and (re.search(r'\b(?:0x[0-9a-fA-F]+|\d+)\b', parameters) or chr(34) in parameters):
        return False
    tail = line[closing + 1:].strip()
    if not re.fullmatch(r'(?:const\s*)?(?:noexcept(?:\([^()]*\))?\s*)?(?:override\s*)?(?:final\s*)?(?:(?:=\s*(?:0|default|delete))\s*)?[;{]', tail):
        return False
    # Avoid treating constructor-like local variables as functions. A scoped
    # constructor is allowed; otherwise require a return-type prefix.
    return True

INCLUDE = re.compile(r'^\s*#\s*include\s*[<"]([^>"]+)[>"]')
GROUPS = {
    'inspector': ['inspection_', 'inspector_', 'inspection/', 'presenter'],
    'fwsc-parser': ['fw_file', 'artifact', 'recognition'],
    'fm1pkg': ['fm1pkg', 'profile_registry', 'stream_builder'],
    'sd-readonly': ['sd_readonly', 'sd_', 'catalog'],
    'user-interface': ['advanced', 'ui.', 'ui_', 'hub.', 'help_', 'font', 'renderer'],
    'flashing-and-safety': ['flasher', 'preflight', 'recipe', 'backup', 'recovery'],
    'host-tests': ['tests/', 'test/'],
}

def files():
    result = []
    for folder in SOURCE_DIRS:
        base = ROOT / folder
        if not base.is_dir():
            continue
        for p in base.rglob('*'):
            if p.is_file() and p.suffix.lower() in SOURCE_EXT and not any(x in EXCLUDE for x in p.relative_to(ROOT).parts):
                result.append(p)
    for p in ROOT.glob('*.ino'):
        result.append(p)
    return sorted(set(result), key=lambda p: str(p.relative_to(ROOT)).lower())

def digest(p):
    return hashlib.sha256(p.read_bytes()).hexdigest()

def scan(p):
    rel = p.relative_to(ROOT).as_posix()
    lines = p.read_text(encoding='utf-8', errors='replace').splitlines()
    includes = []
    symbols = []
    for i, line in enumerate(lines, 1):
        m = INCLUDE.match(line)
        if m and len(includes) < 10:
            includes.append(m.group(1))
        if len(symbols) < MAX_SYMBOLS and declaration(line):
            display = ' '.join(line.strip().split())[:150]
            if len(display) >= 5 and not display.startswith('//'):
                symbols.append((i, display))
    return {'path': rel, 'lines': len(lines), 'includes': includes, 'symbols': symbols}

def file_entry(x):
    out = [f"### `{x['path']}` ({x['lines']} lines)"]
    if x['includes']:
        out.append('Includes: ' + ', '.join(f'`{v}`' for v in x['includes']))
    out.extend(f'- L{n}: `{s}`' for n, s in x['symbols'])
    if not x['symbols']:
        out.append('- No matching top-level declarations (inspect source if needed)')
    out.append('')
    return '\n'.join(out)

def write_if_changed(path, content):
    path.parent.mkdir(parents=True, exist_ok=True)
    if path.exists() and path.read_text(encoding='utf-8') == content:
        return False
    path.write_text(content, encoding='utf-8')
    return True

def main():
    OUT.mkdir(exist_ok=True)
    MAPS.mkdir(exist_ok=True)
    paths = files()
    state_file = OUT / '.source-hashes.json'
    generator_hash = digest(Path(__file__))
    old = {}
    if state_file.exists():
        try:
            old = json.loads(state_file.read_text(encoding='utf-8'))
        except (ValueError, OSError):
            pass
    hashes = {p.relative_to(ROOT).as_posix(): digest(p) for p in paths}
    expected = [OUT / 'project-map.md', OUT / 'cpp-symbols.md', OUT / 'README.md'] + [MAPS / f'{g}-map.md' for g in GROUPS]
    if hashes == old.get('sources') and generator_hash == old.get('generator') and all(p.exists() for p in expected):
        print(f'AI_CONTEXT unchanged ({len(paths)} source files).')
        return
    items = [scan(p) for p in paths]
    write_if_changed(OUT / 'project-map.md', '# FM-1 Project File Map\n\nNavigation index only; verify in source.\n\n' + '\n'.join(f'- `{x["path"]}` — {x["lines"]} lines' for x in items) + '\n')
    write_if_changed(OUT / 'cpp-symbols.md', '# C/C++ Symbol Index\n\nApproximate regex index; declarations may be missed or misclassified.\n\n' + '\n'.join(file_entry(x) for x in items))
    for group, patterns in GROUPS.items():
        selected = [x for x in items if any(v in x['path'].lower() for v in patterns)]
        content = f'# {group.replace("-", " ").title()} Map\n\nNavigation index only; source files are authoritative.\n\n'
        content += '\n'.join(file_entry(x) for x in selected) if selected else '_No matching files currently._\n'
        write_if_changed(MAPS / f'{group}-map.md', content)
    guide = '''# FM-1 AI Context Guide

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
'''
    write_if_changed(OUT / 'README.md', guide)
    state_file.write_text(json.dumps({'sources': hashes, 'generator': generator_hash}, indent=2, sort_keys=True) + '\n', encoding='utf-8')
    print(f'AI_CONTEXT updated: {len(items)} source files, {len(GROUPS)} focused maps.')

if __name__ == '__main__':
    main()
