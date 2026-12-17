#!/usr/bin/env python3
"""Bound EasyCast's own diagnostic logs; never touch saves or configuration."""
import os
from pathlib import Path
import re
import signal
import stat
import subprocess
import sys
import time

MAX_LOG = 1024 * 1024
MAX_FILES = 20
MAX_TOTAL = 20 * 1024 * 1024
PATTERN = re.compile(r'^run-\d{8}-\d{6}-\d+\.log$')

def prune(directory, reserve=1):
    entries = []
    for name in os.listdir(directory):
        if not PATTERN.fullmatch(name): continue
        path = os.path.join(directory, name)
        try: st = os.lstat(path)
        except FileNotFoundError: continue
        if stat.S_ISREG(st.st_mode): entries.append((st.st_mtime_ns, name, st.st_size))
    entries.sort(reverse=True)
    kept_bytes = 0
    for index, (_, name, size) in enumerate(entries):
        if index < MAX_FILES - reserve and kept_bytes + size <= MAX_TOTAL - reserve * MAX_LOG:
            kept_bytes += size
        else:
            try: os.unlink(os.path.join(directory, name))
            except FileNotFoundError: pass

def memory_fields(path, wanted):
    fields = {}
    try:
        with path.open() as stream:
            for line in stream:
                name, _, value = line.partition(':')
                if name in wanted:
                    parts = value.split()
                    if len(parts) == 2 and parts[1] == 'kB' and parts[0].isdigit():
                        fields[name] = int(parts[0])
                    if len(fields) == len(wanted):
                        break
    except (OSError, ValueError):
        pass
    return fields


class MemoryStats:
    def __init__(self, pid, proc=Path('/proc')):
        self.system = proc / 'meminfo'
        self.process = proc / str(pid) / 'status'
        self.values = {}
        self.samples = 0

    def sample(self):
        system = memory_fields(self.system, ('MemTotal', 'MemAvailable', 'SwapTotal', 'SwapFree'))
        process = memory_fields(self.process, ('VmRSS', 'VmHWM'))
        for key in ('MemTotal', 'SwapTotal'):
            if key in system:
                self.values[key] = system[key]
        for key in ('MemAvailable', 'SwapFree'):
            if key in system:
                self.values[key] = min(self.values.get(key, system[key]), system[key])
        for kib in process.values():
            self.peak(kib)
        self.samples += 1

    def peak(self, kib):
        if kib > 0:
            self.values['peak'] = max(kib, self.values.get('peak', 0))

    def summary(self):
        keys = ('MemTotal', 'MemAvailable', 'peak', 'SwapTotal', 'SwapFree')
        return ('EASYCAST_MEMORY total_kib=%s min_available_kib=%s peak_rss_kib=%s '
                'swap_kib=%s min_swap_free_kib=%s samples=%d') % (
                    *(self.values.get(k, '?') for k in keys), self.samples)


def oom_count():
    try:
        with open('/proc/vmstat') as stream:
            for line in stream:
                if line.startswith('oom_kill '):
                    return int(line.split()[1])
    except (OSError, ValueError, IndexError):
        pass
    return None


def kernel_kills():
    # Read only. Never copy unrelated kernel messages into logs or onto the screen.
    try:
        result = subprocess.run(['dmesg'], stdout=subprocess.PIPE, stderr=subprocess.DEVNULL,
                                timeout=2, env=dict(os.environ, LC_ALL='C'))
        if result.returncode:
            return []
        hits = []
        for line in result.stdout.decode(errors='replace').splitlines():
            match = re.search(r'\[\s*([0-9]+\.[0-9]+)\].*?(?:out of memory|oom-kill).*?'
                              r'killed process (\d+) \(([^)]*)\)', line, re.I)
            if match:
                hits.append((float(match[1]), int(match[2]), match[3]))
        return hits
    except (OSError, subprocess.SubprocessError, ValueError):
        return []


def kill_evidence(pid, since, before):
    # A global counter alone cannot tell us which process was killed.
    after = oom_count()
    if any(t >= since and victim == pid and name == "flycast" for t, victim, name in kernel_kills()):
        return 'kernel-oom'
    if before is not None and after is not None and after > before:
        return 'system-oom'
    return 'unknown'


def capture(log_path, command):
    since = time.monotonic()
    before = oom_count()
    child = subprocess.Popen(command, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, bufsize=0)
    def forward(signum, _frame):
        if child.poll() is None:
            try: child.send_signal(signum)
            except ProcessLookupError: pass
    for sig in (signal.SIGTERM, signal.SIGINT, signal.SIGHUP): signal.signal(sig, forward)
    # Reserve space for the fatal message even if the driver floods stdout.
    tail_limit = 32768
    remaining = MAX_LOG - tail_limit - 1024
    tail = bytearray()
    truncated = False
    stats = MemoryStats(child.pid)
    with open(log_path, 'ab', buffering=0) as log:
        def write(data):
            nonlocal remaining, truncated
            part = data[:remaining]
            if part: log.write(part); remaining -= len(part)
            if len(part) < len(data):
                tail.extend(data[len(part):])
                if len(tail) > tail_limit:
                    del tail[:-tail_limit]
                    truncated = True
        with child.stdout:
            while True:
                data = child.stdout.read(65536)
                if not data: break
                write(data)
        if truncated:
            log.write(b'\n[EasyCast: log limit reached; middle omitted]\n')
        log.write(tail)
        if hasattr(os, 'wait4') and child.returncode is None:
            try:
                _, raw, usage = os.wait4(child.pid, 0)
                child.returncode = os.waitstatus_to_exitcode(raw)
                stats.peak(usage.ru_maxrss)
            except OSError:
                pass
        status = child.wait()
        if status != 0:
            stats.sample()
            log.write(('\n' + stats.summary() + '\n').encode('ascii'))
        if status < 0:
            evidence = kill_evidence(child.pid, since, before) if status == -9 else 'unknown'
            log.write(f'EASYCAST_SIGNAL status={status} evidence={evidence}\n'.encode('ascii'))
    return 128 - status if status < 0 else status

if __name__ == '__main__':
    if len(sys.argv) == 3 and sys.argv[1] == '--prune':
        prune(sys.argv[2])
    elif len(sys.argv) >= 3:
        sys.exit(capture(sys.argv[1], sys.argv[2:]))
    else:
        sys.exit('Usage: logcapture.py --prune DIRECTORY | LOG COMMAND [ARG...]')
