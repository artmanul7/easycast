"""Short, shareable diagnostics for the launcher. Keep raw logs on the device."""

import re
import signal


def renderer_check(config):
    renderer = re.search(r'(?m)^pvr\.rend = (\d+)\s*$', config)
    if renderer and renderer[1] in ('4', '5'):
        return int(renderer[1]), f'pvr.rend = {renderer[1]}'
    entry = re.search(r'(?m)^[ \t]*pvr\.rend[ \t]*=[ \t]*([^\r\n]*)', config)
    if not entry:
        return None, 'pvr.rend is missing'
    value = entry[1].strip()
    if not re.fullmatch(r'[0-9]{1,3}', value):
        return None, 'pvr.rend has an invalid value'
    if value in ('4', '5'):
        return None, f'pvr.rend = {value} has unexpected spacing'
    return None, f'pvr.rend = {value} (expected 4 or 5)'


def driver_detail(output):
    lower = output.lower()
    for reason in ('invalid module format', 'operation not permitted', 'device or resource busy',
                   'module is in use', 'no such device', 'unknown symbol', 'file exists'):
        if reason in lower:
            return reason.capitalize()
    return 'See the driver command and exit status above'


def current_session(path):
    # The launcher appends each screen restart to the same file.
    try:
        with path.open('rb') as stream:
            end = stream.seek(0, 2)
            stream.seek(max(0, end - 1024 * 1024 - 8192))
            text = stream.read().decode('utf-8', 'replace')
    except OSError:
        return ''
    return text.rsplit('EASYCAST_DUO launch screen=', 1)[-1]


def flycast_failure(path, status):
    logs = current_session(path).lower()
    result = f'Flycast exit status = {status}'
    if 'selected ds panel/mode unavailable' in logs:
        return 'EC-302', 'Display mode unavailable', 'Flycast could not select the configured panel mode', result
    if 'vulkan init failed' in logs or 'vulkan initialization failed' in logs:
        fallback = 'Falling back to OpenGL' if 'falling back to opengl' in logs else 'Vulkan could not initialize'
        error = re.search(r'\bvk_error_[a-z0-9_]{1,36}\b', logs)
        if error:
            fallback = error[0].upper()
        return 'EC-301', 'Vulkan initialization failed', fallback, result
    if status:
        return 'EC-401', 'Flycast stopped unexpectedly', result
    return None


def previous_graphics_failure(summary, previous_log):
    if previous_log is None:
        return None
    try:
        lines = summary.read_text(encoding='utf-8').splitlines()
    except (OSError, UnicodeError):
        return None
    if not lines or previous_log.name not in lines:
        return None
    for code, reason in [('EC-301', 'Vulkan failed'), ('EC-302', 'display mode failed')]:
        if lines[0].endswith(' |  ' + code):
            return f'Previous launch  |  {code}  {reason}'
    return None


def signal_detail(status, evidence):
    try:
        name = signal.Signals(-status).name
    except ValueError:
        name = 'Signal'
    if status == -9:
        why = {'kernel-oom': 'Kernel confirmed an out-of-memory kill',
               'system-oom': 'System OOM, victim unknown'}.get(evidence, 'Cause unknown')
        return f'{name} ({status})  |  {why}'
    return f'{name} ({status})'


def photo_events(session):
    """Only show recognized fields. Never print raw paths, credentials or URLs."""
    events = {}
    memory = killed = None

    def event(tag, text, priority):
        events.pop(tag, None)
        events[tag] = (priority, text)

    for line in session.splitlines():
        # Keep process metadata separate from untrusted core output.
        if line.startswith('EASYCAST_MEMORY '):
            killed = None
            m = re.match(r'EASYCAST_MEMORY total_kib=(\d{1,12}|\?) min_available_kib=(\d{1,12}|\?) peak_rss_kib=(\d{1,12}|\?)(?: |$)', line)
            if m:
                vals = tuple(str(int(v) // 1024) if v != '?' else '?' for v in m.groups())
                memory = 'RAM %s MiB  |  Available at exit %s  |  Peak RSS %s' % vals
            continue
        if line.startswith('EASYCAST_SIGNAL '):
            m = re.fullmatch(r'EASYCAST_SIGNAL status=(-\d{1,3}) evidence=(kernel-oom|system-oom|unknown)', line)
            if m:
                killed = signal_detail(int(m[1]), m[2])
            continue
        if len(line) > 2048 or re.search(r'password|token|authorization|cookie|https?://|username|api[_-]?key|bearer ', line, re.I):
            continue
        if 'Game ID is [' in line:
            for tag in ('game', 'core', 'state', 'vkerr'):
                events.pop(tag, None)
            m = re.search(r'Game ID is \[([A-Za-z0-9._ -]{1,24})\]', line)
            if m and m[1].strip():
                event('game', 'Game ID  ' + m[1].strip(), 90)
        elif line.startswith('EASYCAST_DRM screen='):
            m = re.match(r'EASYCAST_DRM screen=(top|bottom) connector=\d+ crtc=(\d{1,5}) (\d{2,4}x\d{2,4})\b', line)
            if m:
                event('display', f'Game screen  {m[1]}  |  {m[3]}  |  CRTC {m[2]}', 73)
        elif line.startswith('EASYCAST_DUO '):
            m = re.match(r'EASYCAST_DUO (ready|off) (DSI-[12]) crtc=(\d{1,5})\b', line)
            if m:
                event('panel', f'Duo  {m[2]}  |  CRTC {m[3]}  |  {m[1]}', 75)
            m = re.match(r'EASYCAST_DUO ((?:modeset|flip|restore) failed errno=\d{1,4}|allocation failed|no safe secondary output)', line)
            if m:
                event('panel_error', 'Duo  ' + m[1], 97)
        elif line.startswith('Panfrost restore status='):
            m = re.fullmatch(r'Panfrost restore status=(-?\d{1,4})', line)
            if m:
                event('restore', 'Panfrost restored' if m[1] == '0' else 'Panfrost restore failed (' + m[1] + ')', 45)
        elif 'Loaded state ver ' in line:
            m = re.search(r'Loaded state ver (\d{1,6})\b', line)
            if m:
                event('state', 'Loaded save state v' + m[1], 50)
        elif 'Enabling Full MMU support' in line:
            event('mmu', 'Full MMU enabled', 55)
        elif 'Vulkan API ' in line:
            m = re.search(r'Vulkan API (\d\.\d)\. Device (Mali-[A-Za-z0-9-]{1,15})\b', line)
            if m:
                event('gpu', 'Vulkan ' + m[1] + '  |  ' + m[2], 40)
        vk = re.search(r'\bVK_ERROR_[A-Z0-9_]{1,36}\b', line)
        if vk:
            event('vkerr', vk[0], 99)
        m = re.search(r'\b([A-Za-z0-9_]{1,28}\.(?:cpp|c|h):\d{1,6})\s+([EF]\[[A-Z0-9_]{1,14}\])', line)
        if m:
            event('core', m[2] + '  ' + m[1], 95)
        m = re.search(r'\b(out of memory|std::bad_alloc|segmentation fault|verify failed|fatal error|bus error|assertion failed|page flip timeout|device lost)\b', line, re.I)
        if m:
            event('fatal', m[1], 98)
    return memory, killed, events


def report_lines(info, failure, renderer, driver_restore_failed, session='', previous=None):
    """Ten lines, leaving room for the filename and photo prompt on both DS panels."""
    model = info.get('model', '').lower()
    model = 'RG DS Plus' if 'rg ds plus' in model else 'RG DS' if 'rg ds' in model else 'Model unknown'
    version = info.get('os_version', '')
    if not re.fullmatch(r'[0-9][0-9.a-zA-Z-]{0,20}', version):
        version = 'unknown'
    kernel = info.get('kernel', '')
    if not re.fullmatch(r'[0-9][0-9.a-zA-Z+_-]{0,28}', kernel):
        kernel = 'unknown'
    memory, killed, events = photo_events(session)
    code, stage, *details = failure
    system = f'{model}  |  BananaOS {version}'
    lines = [system, f'Kernel {kernel}'] if len(system + kernel) > 41 else [system + '  |  Kernel ' + kernel]
    lines.append(stage)
    for detail in details:
        if killed and detail.startswith('Flycast exit status'):
            lines.append(killed)
        else:
            lines.append(detail)
    if memory:
        lines.append(memory)
    mode = re.search(r'(?m)^EASYCAST_RENDERER ([45])$', session)
    if mode:
        renderer = 'pvr.rend = ' + mode[1]
    if renderer and renderer not in details:
        lines.append({'pvr.rend = 4': 'Vulkan  |  Per Triangle', 'pvr.rend = 5': 'Vulkan  |  Per Pixel'}.get(renderer, renderer))
    if driver_restore_failed and code != 'EC-204':
        lines.append('Could not restore the system GPU driver')
    if previous:
        lines.append(previous)
    if driver_restore_failed:
        events.pop('restore', None)
    if any('VK_ERROR_' in text for text in lines):
        events.pop('vkerr', None)
    items = list(events.values())
    selected = sorted(range(len(items)), key=lambda i: (items[i][0], i), reverse=True)[:max(0, 10 - len(lines))]
    lines.extend(items[i][1] for i in sorted(selected))
    return lines
