"""Capture one test game window only. Coordinates are LeafVZ 1068x600 units."""
import ctypes as c
from ctypes import wintypes as w
from pathlib import Path
import sys
import time
from PIL import Image, ImageChops, ImageGrab, ImageStat

root = Path(__file__).resolve().parents[1] / 'build'
(root / 'evidence').mkdir(parents=True, exist_ok=True)
pid = int((root / 'test-pid.txt').read_text(encoding='utf-8-sig'))
u = c.WinDLL('user32', use_last_error=True)
u.SetProcessDPIAware()
windows = []


@c.WINFUNCTYPE(w.BOOL, w.HWND, w.LPARAM)
def visit(h, _):
    proc = w.DWORD()
    u.GetWindowThreadProcessId(h, c.byref(proc))
    if proc.value == pid:
        name = c.create_unicode_buffer(256)
        u.GetWindowTextW(h, name, len(name))
        bounds = w.RECT()
        u.GetClientRect(h, c.byref(bounds))
        if name.value == 'Plants vs. Zombies' and (bounds.right > 600 or u.IsIconic(h)):
            windows.append(h)
        elif name.value and u.IsWindowVisible(h):
            print(name.value, bounds.right, bounds.bottom)
    return True


u.EnumWindows(visit, 0)
if len(windows) != 1:
    raise SystemExit('Expected one test game window')
h = windows[0]
if u.IsIconic(h) or not u.IsWindowVisible(h):
    u.ShowWindow(h, 9)
    time.sleep(.4)
u.SetForegroundWindow(h)
time.sleep(.35)
if u.GetForegroundWindow() != h:
    u.ShowWindow(h, 6)
    time.sleep(.2)
    u.ShowWindow(h, 9)
    time.sleep(.55)
rc, box, origin = w.RECT(), w.RECT(), w.POINT()
u.GetWindowRect(h, c.byref(rc))
u.GetClientRect(h, c.byref(box))
u.ClientToScreen(h, c.byref(origin))
print('pid', pid, 'client', box.right, box.bottom, 'offset', origin.x-rc.left, origin.y-rc.top)
if box.right < 600 or not u.IsWindowVisible(h):
    raise SystemExit('Test window unavailable')
for arg in sys.argv[1:]:
    mode, *args = arg.split(',')
    if mode == 'pause':
        time.sleep(float(args[0]))
    elif mode in ('shot', 'expect'):
        time.sleep(.4)
        if u.GetForegroundWindow() != h:
            raise SystemExit('Test window not in foreground')
        path = root / 'evidence' / (Path(args[0]).name + '.png')
        im = ImageGrab.grab(bbox=(rc.left, rc.top, rc.right, rc.bottom))
        if mode == 'expect':
            ref = Image.open(path).convert('RGB')
            # Check a stable region of the current menu before any clicks.
            crop = tuple(map(int, args[1:]))
            if ref.size != im.size or max(ImageStat.Stat(ImageChops.difference(
                    im.crop(crop), ref.crop(crop))).mean) > 15:
                raise SystemExit('Unexpected game screen, input cancelled')
            continue
        print('size', im.size)
        im.save(path)
        im.thumbnail((1068, 650))
        im.save(path.with_suffix('.thumb.png'))
    elif mode in ('name', 'backspace', 'left', 'enter'):
        if u.GetForegroundWindow() != h:
            raise SystemExit('Test window not in foreground')
        if mode == 'name':
            for ch in args[0]:
                u.SendMessageW(h, 0x109, ord(ch), 1)  # WM_UNICHAR
        else:
            vk = dict(backspace=8, left=37, enter=13)[mode]
            u.PostMessageW(h, 0x100, vk, 1)
            u.PostMessageW(h, 0x101, vk, 0xc0000001)
        time.sleep(.25)
    elif mode in ('click', 'move', 'wheel'):
        if u.GetForegroundWindow() != h:
            raise SystemExit('Test window not in foreground')
        x = round(int(args[0])*box.right/1068)
        y = round(int(args[1])*box.bottom/600)
        if not (0 <= x < box.right and 0 <= y < box.bottom):
            raise ValueError('Outside game')
        pos = (y << 16) | x
        u.PostMessageW(h, 0x200, 0, pos)
        time.sleep(.08)
        if mode == 'click':
            u.PostMessageW(h, 0x201, 1, pos)
            time.sleep(.08)
            u.PostMessageW(h, 0x202, 0, pos)
        elif mode == 'wheel':
            delta = int(args[2])
            for _ in range(abs(delta)):
                u.PostMessageW(h, 0x20a, (120 if delta > 0 else -120) << 16,
                               ((origin.y+y) << 16) | (origin.x+x))
                time.sleep(.04)
        time.sleep(.25)
    else:
        raise ValueError(mode)
