"""Compare native selector art against cold starts with the same profile.

Use four 1926x1115 captures per language. The main screens must be idle,
and the options dialogs scrolled to the bottom, with no list open.
"""
from argparse import ArgumentParser
from pathlib import Path
from PIL import Image, ImageChops, ImageDraw, ImageFont

parser = ArgumentParser(description=__doc__)
parser.add_argument('out', type=Path)
for lang in ('en', 'zh'):
    parser.add_argument('--' + lang, nargs=4, required=True, type=Path,
                        metavar=('COLD', 'SWITCHED', 'OPTIONS_COLD', 'OPTIONS_SWITCHED'))
args = parser.parse_args()
args.out.mkdir(parents=True, exist_ok=True)

# Avoid clouds, glowing trophies, mouse-over highlights and player names.
labels = {
    'welcome': (75, 65, 259, 93), 'change': (61, 143, 262, 158),
    'adventure': (443, 109, 682, 145), 'mini': (443, 211, 669, 247),
    'puzzle': (441, 295, 638, 326), 'survival': (445, 368, 622, 394),
    'zen': (221, 480, 285, 511), 'book': (358, 457, 393, 490),
    'shop': (478, 499, 530, 523), 'options': (578, 496, 628, 515),
    'help': (651, 529, 693, 547), 'quit': (727, 518, 767, 537)
}
dialog = {'header': (280, 102, 530, 143), 'language': (282, 248, 516, 276)}


def box(rect):
    x, y, r, b = rect
    return round(x*1920/1068), round(y*1.8), round(r*1920/1068), round(b*1.8)


def client(path):
    with Image.open(path) as im:
        if im.size != (1926, 1115):
            raise ValueError(path)
        return im.crop((3, 32, 1923, 1112)).convert('RGB')


en, zh = ([client(file) for file in batch] for batch in (args.en, args.zh))
lines = ['region,en_mismatch_px,zh_mismatch_px,language_change_px']
errors = []
for start, regions in [(0, labels), (2, dialog)]:
    for name, rect in regions.items():
        def delta(a, b):
            diff = ImageChops.difference(a.crop(box(rect)), b.crop(box(rect)))
            red, green, blue = diff.split()
            mask = ImageChops.lighter(ImageChops.lighter(red, green), blue)
            return sum(mask.histogram()[1:])
        e = delta(en[start], en[start+1])
        z = delta(zh[start], zh[start+1])
        changed = delta(en[start], zh[start])
        if e or z or not changed:
            errors.append(name)
        lines.append(f'{name},{e},{z},{changed}')
(args.out / 'selector.csv').write_text('\n'.join(lines) + '\n', encoding='utf-8')
sheet = Image.new('RGB', (1648, 1116), '#f3f5f7')
draw = ImageDraw.Draw(sheet)
for x, images, label in [(16, en, '切换至英文'), (832, zh, '切换至简体中文')]:
    draw.text((x, 12), label, font=ImageFont.truetype('msyhbd.ttc', 23), fill='#243044')
    sheet.paste(images[1].crop(box((0, 0, 800, 600))).resize((800, 600), Image.Resampling.LANCZOS), (x, 54))
    sheet.paste(images[3].crop(box((170, 73, 630, 323))).resize((800, 435), Image.Resampling.LANCZOS), (x, 665))
sheet.save(args.out / 'selector.png')
if errors:
    raise SystemExit('Review mismatched regions: ' + ', '.join(errors))
print('Matched', len(labels), 'selector and', len(dialog), 'dialog regions in both directions')
