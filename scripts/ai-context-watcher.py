#!/usr/bin/env python3
"""Manage one independent FM-1 context watcher; no orphan fswatch processes."""
from pathlib import Path
import os
import signal
import subprocess
import sys
import time
import select

ROOT = Path(__file__).resolve().parent.parent
SCRIPT = ROOT / 'scripts' / 'update-ai-context.sh'
PID = Path('/tmp/fm1-flasher-extended-ai-context.pid')
LOG = Path('/tmp/fm1-flasher-extended-ai-context.log')
WATCH = [ROOT / p for p in ('src', 'include', 'lib', 'test', 'tests', 'platformio.ini', 'AGENTS.md', 'docs/ARCHITECTURE_DECISIONS.md')]
SUFFIXES = {'.c', '.cc', '.cpp', '.cxx', '.h', '.hpp', '.hh', '.hxx', '.ino', '.ini', '.md'}
RUNNING = True

def pid_alive(pid):
    try:
        os.kill(pid, 0)
        return True
    except ProcessLookupError:
        return False
    except PermissionError:
        return True

def read_pid():
    try:
        return int(PID.read_text().strip())
    except (OSError, ValueError):
        return None

def is_ours(pid):
    if not pid or not pid_alive(pid):
        return False
    try:
        cmd = subprocess.check_output(['ps', '-p', str(pid), '-o', 'command='], text=True).strip()
        return 'ai-context-watcher.py' in cmd and 'run' in cmd
    except (subprocess.CalledProcessError, OSError):
        return False

def stop(*_):
    global RUNNING
    RUNNING = False

def snapshot():
    result = {}
    for base in WATCH:
        if base.is_file():
            paths = [base]
        elif base.is_dir():
            paths = base.rglob('*')
        else:
            continue
        for p in paths:
            if p.is_file() and p.suffix.lower() in SUFFIXES and not any(x in {'.pio', '.git', 'build', 'AI_CONTEXT', 'node_modules'} for x in p.relative_to(ROOT).parts):
                try:
                    st = p.stat()
                    result[str(p)] = (st.st_mtime_ns, st.st_size)
                except OSError:
                    pass
    return result

def generate():
    try:
        subprocess.run(['/bin/bash', str(SCRIPT)], cwd=ROOT, check=True)
    except subprocess.CalledProcessError as exc:
        print(f'Generator failed: {exc}', flush=True)

def run():
    current = read_pid()
    if current and current != os.getpid() and is_ours(current):
        print(f'Watcher already running (PID {current})', flush=True)
        return
    signal.signal(signal.SIGTERM, stop)
    signal.signal(signal.SIGINT, stop)
    PID.write_text(str(os.getpid()))
    try:
        print(f'FM-1 watcher started (PID {os.getpid()})', flush=True)
        generate()
        before = snapshot()
        # Polling is portable on macOS and avoids orphaned fswatch pipelines.
        while RUNNING:
            time.sleep(2)
            after = snapshot()
            if after != before:
                before = after
                time.sleep(1)  # coalesce bursts of editor saves
                before = snapshot()
                generate()
    finally:
        if read_pid() == os.getpid():
            PID.unlink(missing_ok=True)
        print('FM-1 watcher stopped.', flush=True)

def main():
    action = sys.argv[1] if len(sys.argv) > 1 else 'status'
    old = read_pid()
    if action == 'start':
        if is_ours(old):
            print(f'FM-1 watcher already running (PID {old}).')
            return
        with LOG.open('a') as log:
            child = subprocess.Popen([sys.executable, str(Path(__file__).resolve()), 'run'], cwd=ROOT, stdin=subprocess.DEVNULL, stdout=log, stderr=subprocess.STDOUT, start_new_session=True)
        time.sleep(.3)
        if child.poll() is not None:
            raise SystemExit(f'Watcher failed to start; see {LOG}')
        print(f'Started FM-1 watcher (PID {child.pid}); log: {LOG}')
    elif action == 'stop':
        if is_ours(old):
            os.kill(old, signal.SIGTERM)
            for _ in range(30):
                if not is_ours(old):
                    break
                time.sleep(.1)
            print(f'Stop requested for FM-1 watcher (PID {old}).')
        else:
            PID.unlink(missing_ok=True)
            print('No FM-1 watcher running.')
    elif action == 'status':
        print(f'FM-1 watcher running (PID {old})' if is_ours(old) else 'FM-1 watcher stopped')
    elif action == 'run':
        run()
    else:
        raise SystemExit('Usage: ai-context-watcher.py start|stop|status|run')

if __name__ == '__main__':
    main()
