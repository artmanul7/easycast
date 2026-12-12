#!/usr/bin/env python3
"""Bound EasyCast's own diagnostic logs; never touch saves or configuration."""
import os
import re
import signal
import stat
import subprocess
import sys
import threading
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

def capture(log_path, command):
    child = subprocess.Popen(command, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, bufsize=0)
    def forward(signum, _frame):
        if child.poll() is None:
            try: child.send_signal(signum)
            except ProcessLookupError: pass
    for sig in (signal.SIGTERM, signal.SIGINT, signal.SIGHUP): signal.signal(sig, forward)
    remaining = MAX_LOG
    warned = False
    lock = threading.Lock()
    stop = threading.Event()
    with open(log_path, 'ab', buffering=0) as log:
        def write(data):
            nonlocal remaining, warned
            with lock:
                part = data[:remaining]
                if part: log.write(part); remaining -= len(part)
                if len(data) > len(part) and not warned:
                    log.write(b'\n[EasyCast: log limit reached; further output discarded]\n'); warned = True
        def sample_hardware():
            paths = {'cpu_mc':'/sys/class/thermal/thermal_zone0/temp',
                     'gpu_mc':'/sys/class/thermal/thermal_zone1/temp',
                     'cpu_khz':'/sys/devices/system/cpu/cpufreq/policy0/scaling_cur_freq',
                     'gpu_hz':'/sys/class/devfreq/fde60000.gpu/cur_freq'}
            while not stop.wait(5):
                values = []
                for name, path in paths.items():
                    try:
                        with open(path, encoding='ascii') as f: value = int(f.read().strip())
                        values.append(name + '=' + str(value))
                    except (OSError, ValueError): pass
                write(('EASYCAST_HARDWARE monotonic_ms=%d %s\n' %
                       (time.monotonic() * 1000, ' '.join(values))).encode('ascii'))
        thread = threading.Thread(target=sample_hardware, daemon=True)
        thread.start()
        while True:
            data = child.stdout.read(65536)
            if not data: break
            write(data)
        stop.set()
        thread.join()
    status = child.wait()
    return 128 - status if status < 0 else status

if __name__ == '__main__':
    if len(sys.argv) == 3 and sys.argv[1] == '--prune':
        prune(sys.argv[2])
    elif len(sys.argv) >= 3:
        sys.exit(capture(sys.argv[1], sys.argv[2:]))
    else:
        sys.exit('Usage: logcapture.py --prune DIRECTORY | LOG COMMAND [ARG...]')
