"""Frames, bars and windows of the original client, cut from its own 240x320 screens
(tools/screens, taken from the Java client running offline) and narrowed to the watch.
Usage: python3 tools/import_chrome.py path/to/eldor.jar"""
import json, runpy, sys
from pathlib import Path
from PIL import Image
g = runpy.run_path(str(Path(__file__).with_name('import_battle.py')))
convert, media, ROOT, GFX, unpak, sprites = (g[k] for k in ('convert', 'media', 'ROOT', 'GFX', 'unpak', 'sprites'))
import io
S = lambda n: Image.open(ROOT / 'tools' / 'screens' / (n + '.png')).convert('RGB')
bat, hit, hit2, card, win, menu, char = map(S, ('bat', 'hit1', 'hit2', 'card', 'w1', 'menu', 'character'))
media.clear()
def save(name, im, pal=True, dither=0):
    p = 'gfx/%s.png' % name.lower(); convert(im, 16 if pal else 64, dither).save(ROOT / 'resources' / p, optimize=True)
    media.append({'type': 'bitmap', 'name': name, 'file': p, 'memoryFormat': 'SmallestPalette' if pal else '8Bit', 'storageFormat': 'png'})
def rows(src, spans, halves):
    im = Image.new('RGB', (200, sum(b - a for a, b in spans))); y = 0
    for a, b in spans:
        for x, (l, r) in zip((0, 100), halves): im.paste(src.crop((l, a, r, b)), (x, y))
        y += b - a
    return im
save('HEAD', rows(hit, ((0, 5), (13, 28), (38, 44)), ((0, 100), (140, 240))))
save('FOOT', rows(hit, ((288, 292), (297, 311), (316, 320)), ((0, 100), (100, 200))), True, 10)
def stretched(src, box, clean, keep):
    """Erases the words: the middle of the piece repeats one clean column."""
    im = src.crop(box); col = src.crop((clean, box[1], clean + 1, box[3]))
    for x in range(keep, im.width - keep): im.paste(col, (x, 0))
    return im
empty = stretched(hit2, (130, 221, 222, 238), 213, 5)
full = bat.crop((26, 221, 27, 238))
save('BAR', empty); save('BAR_FILL', full.resize((8, 17), 0))
save('HEART', bat.crop((112, 221, 129, 238)))
def long_bar(name, top):
    """The character's bar without its figures: full above, empty below. The ends are mirrored, the middle is one column."""
    im = Image.new('RGB', (176, 58))
    for y, end, col in ((0, char.crop((18, top, 78, top + 29)), 70), (29, char.crop((183, top, 222, top + 29)).transpose(0), 190)):
        end = end.crop((8, 0, end.width, 29)); mid = char.crop((col, top, col + 1, top + 29))
        for x in range(176): im.paste(mid, (x, y))
        im.paste(end, (0, y)); im.paste(end.transpose(0), (176 - end.width, y))
    save(name, im, True, 6)
long_bar('LONG_XP', 177); long_bar('LONG_HP', 210)
sword = char.crop((93, 119, 108, 134)).convert('RGBA')
sword.putdata([(0, 0, 0, 0) if max(abs(a - b) for a, b in zip(p, (38, 34, 21))) < 4 else p for p in list(sword.getdata())])
save('SWORD', sword)
band = stretched(card, (20, 185, 220, 213), 45, 30)
save('BAND', band, True, 10)
box = win.crop((40, 80, 200, 240)); box.paste((63, 68, 66), (5, 5, 155, 155)); save('POPUP_TOP', box.crop((0, 0, 160, 5))); save('POPUP_BOTTOM', box.crop((0, 155, 160, 160)))
save('POPUP_LEFT', box.crop((0, 5, 5, 155))); save('POPUP_RIGHT', box.crop((155, 5, 160, 155)))
save('MENU_ON', stretched(menu, (82, 252, 238, 270), 90, 8)); save('MENU_OFF', stretched(menu, (82, 270, 238, 288), 90, 8))
# the skin itself, over the pieces import_graphics.py wrote: the same colours on all screens
gui = unpak('gui')
def cut(sheet, table, n):
    x, y, w, h = sprites(table)[n]; return Image.open(io.BytesIO(sheet)).convert('RGBA').crop((x, y, x + w, y + h))
for n in (0, 1): convert(cut(gui[10], gui[11], n).resize((12, 24), 0)).convert('RGB').save(GFX / ('pillar%d.png' % n))
convert(cut(gui[10], gui[11], 2)).convert('RGB').save(GFX / 'rivets.png')
for n in range(24, 34): convert(cut(gui[10], gui[11], n)).save(GFX / ('orn%d.png' % n))
for n in range(6): convert(cut(gui[8], gui[9], n)).save(GFX / ('tab_part%d.png' % n))
path = ROOT / 'package.json'; c = json.loads(path.read_text()); mine = {m['name'] for m in media}
c['pebble']['resources']['media'] = [m for m in c['pebble']['resources']['media'] if m['name'] not in mine and m['name'] not in ('POPUP', 'HEAD_TIMER')] + media
path.write_text(json.dumps(c, ensure_ascii=False, indent=2) + '\n')
