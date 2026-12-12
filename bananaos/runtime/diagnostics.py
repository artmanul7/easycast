"""Short, shareable diagnostics for the launcher. Keep raw logs on the device."""

import re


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


def flycast_failure(path, status):
    logs = path.read_text(encoding='utf-8', errors='replace').lower()
    result = f'Flycast exit status = {status}'
    if 'selected ds panel/mode unavailable' in logs:
        return 'EC-302', 'Display mode unavailable', 'Flycast could not select the configured panel mode', result
    if 'vulkan init failed' in logs or 'vulkan initialization failed' in logs:
        fallback = 'Falling back to OpenGL' if 'falling back to opengl' in logs else 'Vulkan could not initialize'
        error = re.search(r'\bvk_error_[a-z0-9_]{1,36}\b', logs)
        if error:
            fallback += f' ({error[0].upper()})'
        return 'EC-301', 'Vulkan initialization failed', fallback, result
    if status:
        return 'EC-401', 'Flycast stopped unexpectedly', result, 'No Vulkan or panel failure was identified'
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


def report_lines(info, failure, renderer, driver_restore_failed):
    model = info.get('model', '').lower()
    model = 'RG DS Plus' if 'rg ds plus' in model else 'RG DS' if 'rg ds' in model else 'Model unknown'
    version = info.get('os_version', '')
    if not re.fullmatch(r'[0-9][0-9.a-zA-Z-]{0,20}', version):
        version = 'unknown'
    kernel = info.get('kernel', '')
    if not re.fullmatch(r'[0-9][0-9.a-zA-Z+_-]{0,28}', kernel):
        kernel = 'unknown'
    _, stage, *details = failure
    lines = [f'{model}  |  BananaOS {version}', f'Kernel {kernel}', '', stage, *details]
    if renderer and renderer not in details:
        lines.append(renderer)
    if driver_restore_failed:
        lines.append('Could not restore the system GPU driver')
    return lines
