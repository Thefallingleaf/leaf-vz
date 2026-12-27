"""Run isolated 1051 achievement checks on a Windows desktop. No existing saves."""
import argparse
import ctypes as C
from ctypes import wintypes as W
import os
from pathlib import Path
import re
import struct
import subprocess
import time

from stage_achievements import ROOT, stage

user = C.windll.user32


def window(pid):
    found = []

    @C.WINFUNCTYPE(W.BOOL, W.HWND, W.LPARAM)
    def visit(hwnd, _):
        owner = W.DWORD()
        user.GetWindowThreadProcessId(hwnd, C.byref(owner))
        if owner.value == pid:
            name = C.create_unicode_buffer(128)
            user.GetClassNameW(hwnd, name, len(name))
            if name.value == "MainWindow":
                found.append(hwnd)
        return True

    user.EnumWindows(visit, 0)
    return found[0] if found else None


def click(hwnd, x, y):
    xy = y << 16 | x
    for message, buttons in [(512, 0), (513, 1), (514, 0)]:
        user.PostMessageW(hwnd, message, buttons, xy)
        time.sleep(.09)


def fixture(dest, case):
    # dest was exclusively created by stage() for this one invocation.
    root = dest / "userdata"
    record = bytearray(820)
    struct.pack_into("<4I", record, 0, 12, 1, 55000, int(case != 6))
    with (root / f"user{case}.dat").open("xb") as profile:
        profile.write(record)
    (root / "users.dat").write_bytes(
        struct.pack("<IHH5sII", 14, 1, 5, b"Suite", 1, case))
    (dest / "fixture.qa").write_text(f"{case} {case}", encoding="ascii")


def interact(case, hwnd, text):
    if case == 10 and "started mode=13" in text:
        # Wait for the seed chooser to slide in, take six cards including lily.
        time.sleep(5)
        for x in (46, 99, 152, 205, 258):
            click(hwnd, x, 157)
        click(hwnd, 46, 294)
        time.sleep(.7)
        click(hwnd, 232, 563)
    elif case == 12 and "before-shop" in text:
        click(hwnd, 478, 505)
        time.sleep(2)
        click(hwnd, 660, 445)
        time.sleep(.8)
        click(hwnd, 396, 349)
        time.sleep(.45)
        click(hwnd, 303, 368)
    elif case == 13 and "before-feeding" in text:
        time.sleep(1)
        click(hwnd, 63, 35)
        click(hwnd, 387, 389)
    else:
        return False
    return True


def run(dest, case):
    fixture(dest, case)
    log = dest / "bass_mod.log"
    offset = log.stat().st_size if log.exists() else 0
    env = {k: v for k, v in os.environ.items() if not k.startswith("LEAFVZ_QA_")}
    env["LEAFVZ_QA_USER"] = "Suite"
    info = subprocess.STARTUPINFO()
    info.dwFlags |= subprocess.STARTF_USESHOWWINDOW
    info.wShowWindow = 0
    proc = subprocess.Popen([dest / "PlantsVsZombies.exe"], cwd=dest, env=env, startupinfo=info)
    start = time.monotonic()
    clicked = played = False
    next_click = start + 4
    hwnd = None
    try:
        while time.monotonic() - start < 60:
            time.sleep(.15)
            if proc.poll() is not None or (dest / "crash.txt").exists():
                raise RuntimeError(f"Case {case} crashed or exited early")
            text = log.read_bytes()[offset:].decode("utf8", "replace") if log.exists() else ""
            if "qa: title" in text and "ach: main_el.pak resources=" not in text and time.monotonic() > next_click:
                hwnd = window(proc.pid)
                if not hwnd:
                    continue
                user.ShowWindow(hwnd, 5)
                user.SetForegroundWindow(hwnd)
                time.sleep(.5)
                click(hwnd, 400, 553)
                clicked = True
                next_click = time.monotonic() + 2
            if clicked and not played:
                played = interact(case, hwnd, text)
            result = re.search(r"suite: DONE case=(\d+) checks=(\d+) failures=(\d+) app=(\w+)", text)
            if result:
                print(result[0], flush=True)
                if case == 12:
                    click(hwnd, 436, 550)
                time.sleep(.75)
                break
        else:
            raise TimeoutError(f"Case {case} timed out. Inspect {log}")
    finally:
        hwnd = window(proc.pid) if proc.poll() is None else None
        if hwnd:
            user.PostMessageW(hwnd, 16, 0, 0)
        proc.wait(timeout=12)
    records = re.findall(r"suite: id=(\d+) want=(\d) got=\d valid=1 PASS", text)
    # Stock 1051 WinMain returns EAX from the app's deleting destructor
    # (44EA86..44EA8E). Verify the exact pointer, not just a positive code.
    shutdown = log.read_bytes()[offset:]
    if (proc.returncode not in (0, int(result[4], 16)) or b"closing: window input disabled" not in shutdown
            or (dest / "crash.txt").exists() or int(result[1]) != case
            or int(result[2]) != len(records) or int(result[3])
            or "ach: main_el.pak resources=1 localized pairs=20" not in text):
        raise RuntimeError(f"Case {case} failed, exit={proc.returncode}, checks={len(records)}. Inspect {log}")
    return [(int(i), int(w)) for i, w in records]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("package", type=Path, help="merged LeafVZ main_el.pak")
    parser.add_argument("--runtime", type=Path, default=ROOT / "Plants_Vs_Zombies_V1.0.0.1051_EN")
    args = parser.parse_args()
    user.SetProcessDPIAware()
    dest = stage(args.package, args.runtime, f"suite-{time.time_ns()}", suite=True)
    print(dest, flush=True)
    records = []
    for case in range(1, 14):
        records.extend(run(dest, case))
    if set(records) != {(i, w) for i in range(20) for w in (0, 1)}:
        raise RuntimeError("Incomplete positive/negative coverage")
    print(f"20/20 achievements, {len(records)} checks passed, 13 clean exits")


if __name__ == "__main__":
    main()
