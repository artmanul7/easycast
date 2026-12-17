"""Standalone community runtime. Does not reference the development installation."""
from pathlib import Path
import datetime
import json
import os
import re
import subprocess
import sys
import time
import compat
import diagnostics
import logcapture

HERE = Path(__file__).resolve().parent
ROOT = HERE.parent.parent
USER = ROOT / 'userdata'
sys.path.insert(0, str(HERE))


def command(*args):
    return subprocess.run(args, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, timeout=15)


class PanelPower:
    """Duo owns scanout and bl_power during play. Restore both on child exit, even after a crash."""
    def __init__(self, log, base=Path('/sys/class/backlight')):
        self.saved = {}
        self.log = log
        for name in ('backlight0', 'backlight1'):
            path = base / name / 'bl_power'
            try:
                value = path.read_text().strip()
                if value in ('0','1','2','3','4'):
                    self.saved[path] = value
            except OSError as exc:
                log('EASYCAST_DUO read power: ' + str(exc))

    def restore(self):
        for path, value in self.saved.items():
            try:
                if path.read_text().strip() != value:
                    path.write_text(value)
            except OSError as exc:
                self.log('EASYCAST_DUO restore power: ' + str(exc))


class GameBrightness:
    """EasyCast 0.3.2: easycast.Brightness (% of the panel maximum, 0 = leave the system value) on the game panel
    (easycast.Screen 0 = top = backlight1, 1 = bottom = backlight0); the emulator changes it live (Settings > Duo,
    Select + Up/Down). restore() puts the system brightness of both panels back."""
    def __init__(self, cfg_text, log):
        self.log = log; self.saved = {}
        base = Path('/sys/class/backlight')
        for name in ('backlight0', 'backlight1'):
            try: self.saved[name] = (base / name / 'brightness').read_text().strip()
            except OSError: pass
        m = re.search(r'(?m)^easycast\.Brightness = (\d+)\s*$', cfg_text)
        pct = int(m[1]) if m else 0
        s = re.search(r'(?m)^easycast\.Screen = (\d+)\s*$', cfg_text)
        game = 'backlight0' if (s and s[1] == '1') else 'backlight1'
        self.game = game
        self.controlled = 5 <= pct <= 100
        if self.controlled:
            try:
                top = int((base / game / 'max_brightness').read_text())
                (base / game / 'brightness').write_text(str(max(1, top * pct // 100)))
                log('EASYCAST_BRIGHTNESS ' + game + ' ' + str(pct) + '% (system ' + str(self.saved.get(game)) + ')')
            except (OSError, ValueError) as exc: log('EASYCAST_BRIGHTNESS: ' + str(exc))

    def restore(self, cfg):
        # Always restore the panel used by Duo. Preserve game-side system
        # brightness changes if EasyCast did not control the game's brightness.
        try: m = re.search(r'(?m)^easycast\.Brightness = (\d+)\s*$', cfg.read_text())
        except OSError: m = None
        if not self.controlled and not (m and int(m[1]) > 0):
            self.saved.pop(self.game, None)
        for name, value in self.saved.items():
            try: (Path('/sys/class/backlight') / name / 'brightness').write_text(value)
            except OSError as exc: self.log('EASYCAST_BRIGHTNESS restore: ' + str(exc))
        if self.saved: self.log('EASYCAST_BRIGHTNESS restored ' + str(self.saved))
        self.saved = {}


def launch_sessions(cfg, path, log, args):
    # Keep one GPU driver session. A clean exit with 75 is the only restart request.
    for attempt in range(9):
        text = cfg.read_text()
        renderer, line = diagnostics.renderer_check(text)
        if renderer is None:
            raise RuntimeError(line)
        screen = re.search(r'(?m)^easycast\.Screen = ([01])\s*$', text)
        side = 'bottom' if screen and screen[1] == '1' else 'top'
        os.environ['SDL_KMSDRM_FIRST'] = 'DSI-1' if side == 'bottom' else 'DSI-2'
        log('EASYCAST_DUO launch screen=' + side + ' restart=' + str(attempt))
        log(f'EASYCAST_RENDERER {renderer}')
        panel = PanelPower(log)
        bright = GameBrightness(text, log)
        try:
            status = logcapture.capture(str(path), [str(HERE / 'flycast')] + args)
        finally:
            bright.restore(cfg)
            panel.restore()
        log('Flycast exit status=' + str(status))
        if status != 75:
            return status
        args = []  # A screen change always returns to the library.
    raise RuntimeError('Too many consecutive screen restarts')


def main():
    logs = USER / 'logs'; logs.mkdir(parents=True, exist_ok=True)
    logcapture.prune(str(logs))
    previous_log = max((p for p in logs.iterdir() if logcapture.PATTERN.fullmatch(p.name) and p.is_file()),
                       key=lambda p: p.stat().st_mtime_ns, default=None)
    path = logs / ('run-' + datetime.datetime.now().strftime('%Y%m%d-%H%M%S') + '-' + str(os.getpid()) + '.log')
    def log(text):
        with path.open('a') as stream: stream.write(str(text) + '\n')
    active = False
    lock = ROOT / '.runtime-lock'
    lockfd = None
    failure = None
    renderer_line = None
    restore_failed = False
    status = 1
    step = ('EC-100', 'System compatibility check failed')
    info = compat.system_info()
    try: version = (HERE / 'VERSION').read_text().strip()
    except OSError: version = '?'
    version = os.environ.get('EASYCAST_VERSION') or version
    log('EasyCast ' + version + '; ' + datetime.datetime.now().isoformat())
    try:
        compatibility = compat.check(HERE / 'mali_kbase.ko')
        log('EASYCAST_COMPAT ' + json.dumps(compatibility, sort_keys=True))
        step = ('EC-102', 'EasyCast could not acquire the launch lock')
        import fcntl
        lockfd = os.open(lock, os.O_CREAT | os.O_RDWR | os.O_NOFOLLOW, 0o600)
        try: fcntl.flock(lockfd, fcntl.LOCK_EX | fcntl.LOCK_NB)
        except BlockingIOError: raise RuntimeError('EasyCast Community is already running')
        os.ftruncate(lockfd, 0)
        os.write(lockfd, str(os.getpid()).encode())
        step = ('EC-101', 'Renderer configuration rejected')
        cfg = USER / 'config/flycast/emu.cfg'
        renderer_line = 'emu.cfg could not be read'
        text = cfg.read_text()
        renderer, renderer_line = diagnostics.renderer_check(text)
        if renderer is None:
            raise RuntimeError(renderer_line)
        log(renderer_line)
        updater = HERE / 'easycast_update.py'
        if updater.exists():
            os.environ.update(EASYCAST_UPDATER=str(updater), EASYCAST_ROOT=str(ROOT), EASYCAST_VERSION=version)
            try:
                with (logs / 'update-check.log').open('w') as out:
                    subprocess.Popen(['python3', str(updater), '--auto'], stdout=out, stderr=subprocess.STDOUT,
                                     stdin=subprocess.DEVNULL, start_new_session=True)
            except OSError as exc:
                log('update check: ' + str(exc))
        log('Isolated runtime: ' + str(HERE))
        if os.environ.get('EASYCAST_VK_ICD'): log('EASYCAST_VK_ICD ' + os.environ['EASYCAST_VK_ICD'])
        for driver_step, args in [(('EC-201', 'Could not release the system GPU driver'), ('rmmod', 'panfrost')),
                                  (('EC-202', 'Could not load the Mali GPU driver'), ('insmod', str(HERE / 'mali_kbase.ko')))]:
            step = driver_step
            result = command(*args)
            output = result.stdout.decode(errors='replace')
            log(output)
            if result.returncode:
                failure = (*step, f'{args[0]} exit status = {result.returncode}', diagnostics.driver_detail(output))
                raise RuntimeError(step[1])
            active = True
        step = ('EC-203', 'Mali GPU device is missing')
        if not Path('/dev/mali0').exists(): raise RuntimeError('Mali device is missing')
        step = ('EC-401', 'Flycast could not start')
        governor = os.environ.get('EASYCAST_GPU_GOVERNOR', 'performance')   # clock: emulator sets max_freq
        for name, value in [('/sys/class/devfreq/fde60000.gpu/governor', governor),
                            ('/sys/devices/platform/fde60000.gpu/power_policy',
                             os.environ.get('EASYCAST_GPU_POLICY', 'coarse_demand'))]:   # 0.2.8: GPU powers down between frames (always_on = old)
            try: Path(name).write_text(value)
            except OSError as exc:
                log('GPU setting: ' + str(exc))
                if name.endswith('governor') and value != 'performance':
                    try: Path(name).write_text('performance')
                    except OSError as exc2: log('GPU setting: ' + str(exc2))
        try: log('EASYCAST_GPU_GOVERNOR ' + Path('/sys/class/devfreq/fde60000.gpu/governor').read_text().strip())
        except OSError as exc: log('GPU governor: ' + str(exc))
        try: log('EASYCAST_GPU_POLICY ' + Path('/sys/devices/platform/fde60000.gpu/power_policy').read_text().strip())
        except OSError as exc: log('GPU policy: ' + str(exc))
        os.environ.update({
            'LD_LIBRARY_PATH': str(HERE / 'lib'),
            # EASYCAST_VK_ICD=<icd json>: another Vulkan driver for this run only (14.11 malisx2 test)
            'VK_ICD_FILENAMES': os.environ.get('EASYCAST_VK_ICD') or str(HERE / 'lib/mali.json'),
            'VK_DRIVER_FILES': os.environ.get('EASYCAST_VK_ICD') or str(HERE / 'lib/mali.json'),
            'HOME': str(USER / 'home'),
            'XDG_CONFIG_HOME': str(USER / 'config'),
            'XDG_DATA_HOME': str(USER / 'data'),
            'SDL_VIDEODRIVER': 'kmsdrm',
            'SDL_KMSDRM_FIRST': 'DSI-2',
            'EASYCAST_DRM_PRESENT': '1',
            'EASYCAST_FACTORY_PAD': str(HERE / 'defaults/SDL_retrogame_joypad.cfg'),
            'EASYCAST_VERSION': version,
        })
        os.environ.pop('SDL_BANANA_PANELS', None)
        os.environ.pop('EASYCAST_SCREEN', None)
        status = launch_sessions(cfg, path, log, sys.argv[1:])
        failure = diagnostics.flycast_failure(path, status)
    except Exception as exc:
        log('ERROR: ' + str(exc))
        if failure is None:
            detail = renderer_line if step[0] == 'EC-101' else type(exc).__name__
            failure = (*step, detail)
    finally:
        for name in ('LD_LIBRARY_PATH', 'VK_ICD_FILENAMES', 'VK_DRIVER_FILES', 'SDL_VIDEODRIVER', 'SDL_BANANA_PANELS'):
            os.environ.pop(name, None)
        if active:
            try:   # Restore the GPU clock before returning to BananaOS.
                dev = Path('/sys/class/devfreq/fde60000.gpu')
                top = max(int(x) for x in (dev / 'available_frequencies').read_text().split())
                (dev / 'max_freq').write_text(str(top))
            except Exception as exc: log('GPU max_freq restore: ' + str(exc))
            try:
                for _ in range(10):
                    result = command('rmmod', 'mali_kbase')
                    if not result.returncode or not Path('/sys/module/mali_kbase').exists(): break
                    time.sleep(.25)
                result = command('modprobe', 'panfrost')
                log('Panfrost restore status=' + str(result.returncode))
                restore_failed = result.returncode != 0
            except (OSError, subprocess.SubprocessError) as exc:
                log('Panfrost restore: ' + str(exc))
                restore_failed = True
        if lockfd is not None:
            os.close(lockfd)
    if restore_failed and failure is None:
        failure = ('EC-204', 'GPU driver cleanup failed')
    if failure:
        title = f'EasyCast {version}  |  {failure[0]}'
        summary = logs / 'last-error.txt'
        previous = None
        if failure[0] == 'EC-101':
            previous = diagnostics.previous_graphics_failure(summary, previous_log)
        lines = diagnostics.report_lines(info, failure, renderer_line, restore_failed,
                                         diagnostics.current_session(path), previous)
        try:
            summary.write_text('\n'.join([title, *lines, '', path.name, '']), encoding='utf-8')
        except OSError as exc:
            log('Error summary: ' + str(exc))
        try:
            from ui import message
            message(title, lines + [path.name, 'Take a photo of this screen and send it to us.'])
        except Exception as exc: log('Status screen: ' + str(exc))
        return 1
    return status


if __name__ == '__main__':
    if '--check-compat' in sys.argv:
        print(json.dumps(compat.check(HERE / 'mali_kbase.ko'), indent=2))
        sys.exit(0)
    sys.exit(main())
