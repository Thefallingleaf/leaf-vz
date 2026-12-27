"""Compare a DPI-aware 1926x1115 window capture to the unmodified CN V2 DDS."""
from argparse import ArgumentParser
from pathlib import Path
from struct import iter_unpack
import csv
import numpy as np
from PIL import Image, ImageDraw, ImageFont

parser = ArgumentParser()
parser.add_argument('cn', type=Path, help='CN V2 directory (read only)')
parser.add_argument('shot', type=Path)
parser.add_argument('out', type=Path)
parser.add_argument('--page', type=int, choices=range(4), default=1)
parser.add_argument('--canvas', action='store_true', help='model the 1068x600 canvas before window scaling')
parser.add_argument('--supplement', type=Path, help='v2 font folder for the additional 月 and 洪 glyphs')
args = parser.parse_args()
args.out.mkdir(exist_ok=True, parents=True)
screen = Image.open(args.shot).convert('RGB')
assert screen.size == (1926, 1115), screen.size
font = args.cn / 'font'
atlas = Image.open(font / 'font6.dds').convert('RGBA').getchannel('A')
records = iter_unpack('<9H', (font / 'font6.bin').read_bytes()[24:])
glyph = {chr(c): atlas.crop((x, y, x+w, y+h)) for c, w, _, h, _, x, _, y, _ in records}
if args.page in (0, 2):
    if not args.supplement:
        parser.error('provide the v2 font folder for 月 and 洪')
    extra = Image.open(args.supplement / 'font6.dds').convert('RGBA').getchannel('A')
    for c, w, _, h, _, x, _, y, _ in iter_unpack('<9H', (args.supplement / 'font6.bin').read_bytes()[24:]):
        if chr(c) in '月洪':
            glyph[chr(c)] = extra.crop((x, y, x+w, y+h))

# Reference spellings come from the original translation, independent of the DLL.
lines = (args.cn / 'properties/LawnStrings.txt').read_text('gbk').splitlines()
strings = {k.strip()[1:-1].strip(): v.strip() for k, v in zip(lines, lines[1:])
           if k.strip().startswith('[') and k.strip().endswith(']')}
keys = """PICK_CHALLENGE WAR_AND_PEAS WALL_NUT_BOWLING SLOT_MACHINE ITS_RAINING_SEEDS
BEGHOULED INVISIGHOUL SEEING_STARS ZOMBIQUARIUM BEGHOULED_TWIST LITTLE_TROUBLE
PORTAL_COMBAT COLUMN_AS_YOU_SEE_EM BOBSLED_BONANZA ZOMBIES_ON_SPEED WHACK_A_ZOMBIE
LAST_STAND WAR_AND_PEAS_2 WALL_NUT_BOWLING_EXTREME POGO_PARTY FINAL_BOSS""".split()
breaks = {2: 5, 9: 4, 10: 3, 12: 6, 20: 4}
if args.page == 0:
    keys = ['PICK_AREA'] + [f'SURVIVAL_{level}_{mode}' for mode in ('NORMAL', 'HARD', 'ENDLESS')
                            for level in ('DAY', 'NIGHT', 'POOL', 'FOG', 'ROOF')]
    for key in keys[1:]:
        strings[key] = strings[key].replace(' ', '')
    for key, name in zip(('ME', 'AQE', 'MGE', 'ZGE'), ('月夜', '水族馆', '蘑菇园', '花园')):
        keys.append(key)
        strings[key] = f'生存模式：{name}(无尽版)'
    keys.append('ADVANCED')
    strings['ADVANCED'] = '高级选项'
    breaks = {i: 5 for i in range(1, 20)}
elif args.page == 2:
    keys = """LIMBO ART_CHALLENGE_WALL_NUT SUNNY_DAY UNSODDED BIG_TIME ART_CHALLENGE_SUNFLOWER
    AIR_RAID ICE_LEVEL SQUIRREL HIGH_GRAVITY GRAVE_DANGER CAN_YOU_DIG_IT DARK_STORMY_NIGHT
    BUNGEE_BLITZ D6E N6E R6E M6E FLE PRE MG6E""".split()
    strings.update(LIMBO='隐藏关卡', SQUIRREL='松鼠')
    breaks = {1: 5, 5: 2, 9: 4, 11: 5, 12: 3}
    for i, name in enumerate(('白天6行', '黑夜6行', '屋顶6行', '月夜6行', '洪水', '反转泳池', '蘑菇园6行'), 14):
        strings[keys[i]] = name + ' (无尽版)'
        breaks[i] = len(name)
elif args.page == 3:
    keys = ['SCARY_POTTER'] + [f'{series}_{i}' for series in ('SCARY_POTTER', 'I_ZOMBIE')
                              for i in (*range(1, 10), 'ENDLESS')]
    breaks = {5: 4, 6: 3, 8: 3, 12: 3, 13: 4, 19: 5, 20: 4}
sx, sy = 1920/1068, 1080/600
to_x = lambda x: round(3 + sx*x)
to_y = lambda y: round(32 + sy*y)
rows = []
panels = []


def reference_line(line):
    mask = Image.new('L', (sum(glyph[ch].width for ch in line), 22))
    x = 0
    for ch in line:
        mask.paste(glyph[ch], (x, 0))
        x += glyph[ch].width
    return mask


def similarity(measured, target):
    # Allow +/- 2 screen pixels of rounding between DirectDraw and Pillow.
    # No per-glyph resizing, fitting to ink bounds or data from the DLL.
    a = np.asarray(measured, dtype=float)
    b = np.asarray(target, dtype=float)
    b -= b.mean()
    scores = []
    for dy in range(5):
        for dx in range(5):
            patch = a[dy:dy+b.shape[0], dx:dx+b.shape[1]]
            patch = patch - patch.mean()
            scores.append((patch*b).sum()/max(1., np.sqrt((patch**2).sum()*(b**2).sum())))
    return max(scores)


def canvas_sample(mask, left, top, scale, rect):
    # First rasterize into logical pixel cells. DirectDraw then stretches
    # the entire canvas to the client, with a shared origin for all glyphs.
    x0, y0 = int(left), int(top)
    width = int(np.ceil(left + mask.width*scale)) - x0
    height = int(np.ceil(top + mask.height*scale)) - y0
    src = Image.fromarray(np.pad(np.asarray(mask), 4))
    u, v = 4 + (x0-left)/scale, 4 + (y0-top)/scale
    canvas = src.resize((width, height), Image.Resampling.BICUBIC,
                        box=(u, v, u + width/scale, v + height/scale))
    x = np.floor((np.arange(rect[0], rect[2]) - 3 + .5) / sx).astype(int) - x0
    y = np.floor((np.arange(rect[1], rect[3]) - 32 + .5) / sy).astype(int) - y0
    arr = np.pad(np.asarray(canvas), 2)
    return Image.fromarray(arr[np.ix_(y+2, x+2)])


for idx, key in enumerate(keys):
    name = strings[key]
    parts = [name] if idx not in breaks else [name[:breaks[idx]].strip(), name[breaks[idx]:].strip()]
    masks = [reference_line(line) for line in parts]
    scale = 1.5 if not idx else min(.70 if len(parts) == 2 else 1, 92/max(m.width for m in masks))
    cx = 400 if not idx else 90 + 155*((idx-1) % 5)
    cy = 47 if not idx else 183 + 119*((idx-1) // 5)
    half_w, half_h = (75, 24) if not idx else (48, 16)
    box = (to_x(cx-half_w), to_y(cy-half_h), to_x(cx+half_w), to_y(cy+half_h))
    actual = screen.crop(box)
    sample = Image.new('RGB', actual.size, '#9b9da9' if not idx else '#c2c2c2')
    for j, (part, mask) in enumerate(zip(parts, masks)):
        left = cx - mask.width*scale/2
        top = cy - 11*scale + ((j*16-8) if len(parts) == 2 else 0)
        rect = (to_x(left), to_y(top), to_x(left+scale*mask.width), to_y(top+22*scale))
        scaled = (canvas_sample(mask, left, top, scale, rect) if args.canvas else
                  mask.resize((rect[2]-rect[0], rect[3]-rect[1]), Image.Resampling.BICUBIC))
        sample.paste('#dcdcdc' if not idx else '#2a2a5a',
                     (rect[0]-box[0], rect[1]-box[1], rect[2]-box[0], rect[3]-box[1]), scaled)
        pen = 0
        for ch in part:
            advance = glyph[ch].width
            x1, x2 = to_x(left+scale*pen), to_x(left+scale*(pen+advance))
            pen += advance
            if ch == ' ':
                continue
            crop = screen.crop((x1-2, rect[1]-2, x2+2, rect[3]+2)).getchannel('R')
            signal = np.asarray(crop, dtype=float)
            signal = np.maximum(signal-155, 0) if not idx else np.maximum(194-signal, 0)
            target = scaled.crop((x1-rect[0], 0, x2-rect[0], scaled.height))
            rows.append((idx, key, name, j+1, ch, round(similarity(signal, target), 4)))
    panels.append((actual, sample))

with (args.out/'glyphs.csv').open('w', newline='', encoding='utf-8-sig') as out:
    writer = csv.writer(out)
    writer.writerow(('card', 'key', 'name', 'line', 'glyph', 'correlation'))
    writer.writerows(rows)
sheet = Image.new('RGB', (1040, 1044), '#f3f5f7')
draw = ImageDraw.Draw(sheet)
def label(x, y, text, size, color='#243044'):
    draw.text((x, y), text, font=ImageFont.truetype('msyh.ttc', size), fill=color, anchor='lm')

label(32, 36, f'LeafVZ   /   {strings[keys[0]]}     ·     CN V2   font6', 24)
label(958, 36, '21 组', 16, '#435368')
for x in (0, 504):
    label(x+108, 184, '实机截图', 17)
    label(x+314, 184, '原字库样张', 17)
for i, (a, b) in enumerate(panels):
    if i == 0:
        label(44, 109, '实机', 17)
        label(909, 109, '字库', 17)
        sheet.paste(a, (138, 65))
        sheet.paste(b, (623, 65))
        continue
    x, y = 18+((i-1)//10)*504, 205+((i-1)%10)*80
    draw.rounded_rectangle((x, y, x+492, y+73), 7, fill='white')
    label(x+15, y+37, f'{i:02d}', 16, '#50627a')
    sheet.paste(a, (x+56, y+8))
    sheet.paste(b, (x+270, y+8))
note = {0: '“月”使用 v2 补字。', 2: '“月、洪”使用 v2 补字。'}.get(args.page, '')
label(30, 1024, f'左列保留窗口原像素，右列按相同字号从原始 BIN 和 DDS 生成。{note}样张不含阴影。', 14)
sheet.save(args.out/'comparison.png')
scores = [r[-1] for r in rows]
print('glyphs', len(rows), 'min', min(scores), 'median', np.median(scores))
print('lowest', sorted(rows, key=lambda r: r[-1])[:6])
expected = sum(len(strings[key].replace(' ', '')) for key in keys)
if len(panels) != 21 or len(rows) != expected or min(scores) < .75 or np.median(scores) < .9:
    raise SystemExit('Review mismatching glyphs')
