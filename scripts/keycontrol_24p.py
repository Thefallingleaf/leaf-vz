# -*- coding: utf-8 -*-
"""
PE 二十四炮 P6-2I「完美公式」鼠标键控原型
参考脚本: whatss7/whatss7-avz-scripts  PE二十四炮/pe24p.cpp (AvZ 2 + walib)
时间体系: 以"波开始"为 0 点的厘秒(cs)。事件里的 t 是炮/冰的【生效】时间。
  发射时刻 = t - 飞行时间(陆地 373 / 水面 378)
  倒计时(cs) 与"到下一波开始的距离"对应: 读到 c 时, 距下一波开始 c cs
  因此触发条件: 若 f=t-飞行 < 0 -> 在上一波倒计时走到 -f 时出手
              若 f >= 0     -> 在本波倒计时走到 600-f 时出手
用法: python keycontrol_24p.py --dry   只打印计划
      python keycontrol_24p.py --run   真正点击(先看 README 里的前提)
"""
import argparse
import ctypes
import ctypes.wintypes as wt
import sys
import time

user32 = ctypes.WinDLL("user32", use_last_error=True)
k32 = ctypes.WinDLL("kernel32", use_last_error=True)
user32.SetProcessDPIAware()

# ---------------- 需要按机器重新校准的常量 ----------------
CLIENT_ORIGIN = (534, 221)   # ClientToScreen(0,0)，DPI-aware
SCALE = 1.8                  # 800x600 游戏坐标 -> 客户端像素
CARD_X0, CARD_DX, CARD_Y = 207.0, 85.0, 70.0   # 客户端像素，卡 0..9 中心
# 游戏坐标(800x600)下的卡位:  x = CARD_X0/SCALE + (CARD_DX/SCALE)*i , y = CARD_Y/SCALE
CARD_GX0, CARD_GDX, CARD_GY = CARD_X0 / SCALE, CARD_DX / SCALE, CARD_Y / SCALE
# 24 门炮的 (row, col)：与 pvz.py 的 paoList 一致
COBS = [(r, c) for r in range(1, 7) for c in (7, 5, 3, 1)]
# 卡槽序号（当前存档）: cherry, jalapeno, pumpkin, ice, imitate_ice, flowerpot, puff, sun, fume, potato
CARD = dict(cherry=0, jalapeno=1, pumpkin=2, ice=3, imitate_ice=4,
            flowerpot=5, puff=6, sun=7, fume=8, potato=9)

# walib 常量
PCP = 318
CFT = 373       # 陆地炮发射->生效
PCFT = 378      # 水面炮发射->生效
ADT = 100       # 灰烬/冰 种下->生效
CBT = 198       # 咖啡豆生效

# ---------------- 窗口 / 内存 ----------------
def find_game():
    hwnd = user32.FindWindowW(None, "Plants vs. Zombies")
    if not hwnd:
        raise RuntimeError("找不到 Plants vs. Zombies 窗口")
    pid = wt.DWORD()
    user32.GetWindowThreadProcessId(hwnd, ctypes.byref(pid))
    return hwnd, pid.value

class Game:
    def __init__(self):
        self.hwnd, self.pid = find_game()
        self.hproc = k32.OpenProcess(0x0410, False, self.pid)  # VM_READ | QUERY_INFO
        self.app = self.read32(0x6a9ec0)
        self.board = self.read32(self.app + 0x768) if self.app else 0

    def read32(self, addr):
        buf = ctypes.create_string_buffer(4)
        n = ctypes.c_size_t()
        ok = k32.ReadProcessMemory(wt.HANDLE(self.hproc), ctypes.c_void_p(addr), buf, 4, ctypes.byref(n))
        return int.from_bytes(buf.raw[:4], "little") if ok else None

    def countdown(self):
        """波倒计时(cs)，600 -> 0 循环"""
        if not self.board:
            return None
        return self.read32(self.board + 0x559C)

# ---------------- 输入 ----------------
def _click_screen(sx, sy, right=False, hold=0.012):
    user32.SetCursorPos(int(sx), int(sy))
    time.sleep(0.003)
    down, up = (0x0008, 0x0010) if right else (0x0002, 0x0004)
    user32.mouse_event(down, 0, 0, 0, None)
    time.sleep(hold)
    user32.mouse_event(up, 0, 0, 0, None)

def click_game(gx, gy, right=False):
    cx, cy = gx * SCALE, gy * SCALE
    _click_screen(CLIENT_ORIGIN[0] + cx, CLIENT_ORIGIN[1] + cy, right)

def cell(row, col):
    """AvZ 的 (row, col) -> 游戏坐标(800x600)。col 可为小数(落点列)。"""
    return 80.0 * col, 30 + 85 * row

def click_card(i):
    gx = CARD_GX0 + CARD_GDX * i
    click_game(gx, CARD_GY)

def fire(row, col, cob_idx):
    """选一门炮并打到 (row, col)。"""
    r, c = COBS[cob_idx % len(COBS)]
    click_game(*cell(r, c))          # 选中炮
    time.sleep(0.02)
    click_game(*cell(row, col))      # 落点
    time.sleep(0.02)
    click_game(60, 50, right=True)   # 取消选中

def plant(row, col, card_idx):
    click_card(card_idx)
    time.sleep(0.02)
    click_game(*cell(row, col))
    time.sleep(0.02)
    click_game(60, 50, right=True)

# ---------------- P6-2I 完美公式(有红眼分支) ----------------
# 事件: dict(wave, t, rows=[...], col=..., kind='cob'|'ice'|'cherry')
def build_events():
    ev = []
    for w in (1, 4, 7, 11, 14, 17):
        ev.append(dict(wave=w, t=359, rows=[2, 5], col=9.0, kind="cob"))      # PP 精准之舞
        ev.append(dict(wave=w, t=466, rows=[1, 5], col=7.8, kind="cob"))      # DD 拦截
    for w in (2, 5, 8, 12, 15, 18):
        ev.append(dict(wave=w, t=PCP, rows=[2, 5], col=9.0, kind="cob"))      # PP
        ev.append(dict(wave=w, t=PCP, kind="ice"))                            # I
    for w in (3, 6, 9, 10, 13, 16, 19):
        ev.append(dict(wave=w, t=PCP, rows=[2, 2, 5, 5], col=9.0, kind="cob"))  # PP(4炮)
        ev.append(dict(wave=w, t=428, rows=[1, 5], col=9.0, kind="cob"))        # DD
        if w in (9, 19):
            ev.append(dict(wave=w + 1, t=359, rows=[2, 5], col=9.0, kind="cob"))  # PPForEnd
    # 第 20 波
    ev.append(dict(wave=20, t=225, rows=[4], col=7.5875, kind="cob"))         # P 炸珊瑚
    ev.append(dict(wave=20, t=PCP, rows=[2, 2, 5, 5], col=9.0, kind="cob"))   # PP
    ev.append(dict(wave=20, t=428, rows=[5], col=9.0, kind="cob"))            # D
    ev.append(dict(wave=20, t=429, row=1, col=9.0, kind="cherry"))            # 樱桃
    ev.append(dict(wave=21, t=359, rows=[2, 5], col=9.0, kind="cob"))         # PPForEnd
    return ev

def fire_offset(rows, t):
    flight = PCFT if any(r in (3, 4) for r in rows) else CFT
    return t - flight

def describe():
    ev = build_events()
    print("wave | 生效t | 动作 | 发射偏移 f | 触发倒计时")
    for e in ev:
        if e["kind"] == "cob":
            f = fire_offset(e["rows"], e["t"])
            act = "P/PP rows=%s col=%.4f" % (e["rows"], e["col"])
        elif e["kind"] == "ice":
            f = e["t"] - (CBT + ADT)
            act = "冰(咖啡豆) @(存冰位)"
        else:
            f = e["t"] - ADT
            act = "樱桃 row=%d col=%.1f" % (e["row"], e["col"])
        trig = (-f) if f < 0 else (600 - f)
        print("%4d | %5d | %-28s | %6d | %4d%s" % (e["wave"], e["t"], act, f, trig, " (上一波倒计时)" if f < 0 else ""))

def run():
    g = Game()
    print("pid", g.pid, "board", hex(g.board or 0), "countdown", g.countdown())
    ev = build_events()
    # 这里只做倒计时监视，不自动动手；真正跑之前把 --run 的调度补完并验证。
    for _ in range(20):
        print("cd", g.countdown())
        time.sleep(0.2)

if __name__ == "__main__":
    ap = argparse.ArgumentParser()
    ap.add_argument("--dry", action="store_true", help="打印计划表")
    ap.add_argument("--run", action="store_true", help="监视倒计时(占位)")
    args = ap.parse_args()
    if args.dry:
        describe()
    elif args.run:
        run()
    else:
        describe()
