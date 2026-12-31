"""Builds the original fight, bestiary and shop graphics out of the owner's JAR.
Usage: python3 tools/import_battle.py path/to/eldor.jar      (needs Pillow and numpy)

Run it after import_graphics.py. Every figure (beasts, the hero's body, hair, clothes, weapons,
effects) becomes a record and a palettized PNG in figures.bin. Record layout, all numbers
little-endian:
  u8 animations (+128: offsets of one byte), u8 sprites, u16 frames
  sprites: u16 x, u16 y, u8 w, u8 h
  animations: u8 steps, then per step u8 frame, u8 duration / 10 ms
  frames: u8 parts, then per part u8 sprite, dx, dy (s16, or s8), relative to the feet anchor
For beasts and effects one frame is one animation step. The hero and the clothes keep the four
depth layers the Java client interleaves: frame = step * 4 + layer. A piece of clothing is
two figures: for bare hands and for a weapon.
"""
from pathlib import Path
import io, json, re, struct, sys, zipfile
import numpy as np
from PIL import Image

ROOT = Path(__file__).resolve().parents[1]
GFX = ROOT / 'resources' / 'gfx'
Z = zipfile.ZipFile(sys.argv[1])
CAL = json.loads((ROOT / 'tools' / 'pebble_display_palette.json').read_text())
rgb = lambda s: tuple(int(s[i:i + 2], 16) for i in (1, 3, 5))
DISPLAY = np.array([rgb(c['display']) for c in CAL])
ENCODED = np.array([rgb(c['encoded']) for c in CAL], 'uint8')
BACK = (38, 34, 21)                     # the client's flat background: plain black on the watch
LOOKS = (1, 2, 3, 5, 6, 7, 8, 9, 10, 11, 13, 14, 15)    # look numbers of the 13 sets
BEASTS = (3, 4, 1, 2, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20, 21, 22, 23,
          25, 26, 27, 28, 46, 31, 24)   # levels 1..28 as the server lists them, zombie, mimic
SLOTS = ('helmet', 'breastplate', 'shoulder', 'armed', 'leged', 'boot', 'shield', 'sword')
SCROLLS = (1, 2, 3, 5, 6, 7, 9, 10, 11, 13, 14, 15, 4, 8, 12, 16)   # the shop's twelve, then the archmage's
CLOAKS = (1, 2, 4, 7)       # power, fire storm, bloody rage, vampire
ELIXIRS = (1, 2, 3, *range(7, 23))      # health, then regeneration, power, stamina and stone skin by four
media, records = [], []

def text(name):
    return Z.read('res/240x320/' + name).decode('utf-8', 'replace')

def unpak(name):
    d = Z.read('res/240x320/%s.pak' % name)
    n = struct.unpack_from('>I', d)[0]
    at, out = 4 + 4 * n, []
    for size in struct.unpack_from('>%dI' % n, d, 4):
        out.append(bytes(c ^ 0x15 for c in d[at:at + size])); at += size
    return out

def lab(a):
    a = np.asarray(a, float) / 255
    a = np.where(a > .04045, ((a + .055) / 1.055) ** 2.4, a / 12.92)
    x = a @ np.array([[.4124, .2126, .0193], [.3576, .7152, .1192], [.1805, .0722, .9505]])
    x = x / np.array([.9505, 1, 1.089])
    f = np.where(x > .008856, np.cbrt(np.maximum(x, 0)), 7.787 * x + 16 / 116)
    return np.stack([116 * f[..., 1] - 16, 500 * (f[..., 0] - f[..., 1]), 200 * (f[..., 1] - f[..., 2])], -1)

LAB = lab(DISPLAY)
def distance(l, among):
    return ((l[..., None, :] - LAB[among]) ** 2 * np.array([1, 2.2, 2.2])).sum(-1)

def plain(im):
    """Each channel to its nearest level: keeps pure gold gold."""
    a = np.asarray(im.convert('RGBA')).copy(); a[..., :3] = np.round(a[..., :3] / 85.) * 85
    a[..., 3] = np.where(a[..., 3] >= 128, 255, 0); a[a[..., 3] == 0] = 0
    return Image.fromarray(a)

def convert(im, colours=64, dither=0.0):
    """To the watch's 64 colours, at most `colours` of them; keeps one-bit transparency."""
    im = im.convert('RGBA')
    a = np.asarray(im); solid = a[..., 3] >= 128
    l = lab(a[..., :3])
    if dither:
        bayer = np.array([[0, 8, 2, 10], [12, 4, 14, 6], [3, 11, 1, 9], [15, 7, 13, 5]]) / 16 - .5
        t = np.tile(bayer, (l.shape[0] // 4 + 1, l.shape[1] // 4 + 1))[:l.shape[0], :l.shape[1]]
        l[..., 0] += np.where(l[..., 0] < 45, t * dither, 0)
    among = np.arange(64)
    idx = distance(l, among).argmin(-1)
    flat = np.abs(a[..., :3].astype(int) - BACK).max(-1) <= 3
    idx[flat] = 0
    while True:
        count = np.bincount(idx[solid], minlength=64)
        used = np.nonzero(count)[0]
        if len(used) <= colours: break
        drop = min(used, key=lambda k: count[k] * min(((LAB[k] - LAB[j]) ** 2).sum() for j in used if j != k))
        among = np.array([k for k in used if k != drop])
        idx = np.where(idx == drop, among[distance(l, among).argmin(-1)], idx)
    out = np.zeros(a.shape, 'uint8')
    out[..., :3] = ENCODED[idx]; out[..., 3] = np.where(solid, 255, 0)
    out[~solid] = 0
    return Image.fromarray(out)

def save(name, im, palettized=True):
    path = 'gfx/%s.png' % name.lower()
    im.save(ROOT / 'resources' / path, optimize=True)
    media.append({'type': 'bitmap', 'name': name, 'file': path,
                  'memoryFormat': 'SmallestPalette' if palettized else '8Bit', 'storageFormat': 'png'})

def sprites(t):
    wide = t[0] > 1
    n, at = (struct.unpack_from('>H', t, 1)[0], 3) if wide else (t[1], 2)
    out = {}
    for _ in range(n):
        i, *r = struct.unpack_from('>5H' if wide else '>5B', t, at); at += 10 if wide else 5
        out[i] = tuple(r)
    return out

def frames(b, version):
    """Lists of (sprite, dx, dy) with the feet anchor at 0, 0."""
    head, step = ('>Bbb', 3) if version == 1 else ('>Hhh', 6)
    n, at = (b[0], 1) if version == 1 else (struct.unpack_from('>H', b)[0], 2)
    out = []
    for _ in range(n):
        k, ox, oy = struct.unpack_from(head, b, at); at += step
        parts = []
        for _ in range(k):
            parts.append(struct.unpack_from(head, b, at)); at += step
        out.append((ox, oy, parts))
    return out

def anchored(frs, sp):
    out = []
    for ox, oy, parts in frs:
        parts = [p for p in parts if p[0] in sp]
        height = max([p[2] + sp[p[0]][3] for p in parts], default=0)
        out.append([(i, ox + x, oy + y - height) for i, x, y in parts])
    return out

def anim(b):
    return [struct.unpack_from('<HH', b, 1 + 4 * i) for i in range(b[0])]

def quicken(steps, least=80):
    """The watch redraws about ten times a second: joins the pictures shown for a blink."""
    out, spare = [], 0
    for f, ms in steps:
        spare += ms
        if spare >= least or not out and len(steps) == 1:
            out.append((f, spare)); spare = 0
    if spare and out: out[-1] = (out[-1][0], out[-1][1] + spare)
    return out or [steps[0]]

def skyline(sizes, width):
    """Bottom-left packing. sizes: [(key, w, h)]. Returns the height and the places."""
    top, at = [0] * width, {}
    for key, w, h in sizes:
        best = None
        for x in range(0, width - w + 1, 2):
            y = max(top[x:x + w])
            if best is None or y < best[0]: best = (y, x)
        y, x = best
        at[key] = (x, y); top[x:x + w] = [y + h] * w
    return max(top), at

def pack(sheet, sp, used):
    """Trims the used sprites and repacks them tightly. Returns the atlas, the new rectangles and
    how far the trimming moved each sprite."""
    cut, shift = {}, {}
    for i in used:
        x, y, w, h = sp[i]
        im = sheet.crop((x, y, x + w, y + h))
        box = im.getchannel('A').point(lambda v: 255 if v >= 128 else 0).getbbox() or (0, 0, 1, 1)
        cut[i] = im.crop(box); shift[i] = box[:2]
    best = None
    widest = max(c.width for c in cut.values()); area = sum(c.width * c.height for c in cut.values())
    for order in (lambda c: (-c.height, -c.width), lambda c: (-c.width, -c.height), lambda c: -c.width * c.height):
        sizes = [(i, cut[i].width, cut[i].height) for i in sorted(used, key=lambda i: order(cut[i]))]
        for width in range(widest + widest % 2, max(widest + 2, 257), 4 if area < 6000 else 6):
            width += width % 2
            height, at = skyline(sizes, width)
            if best is None or width * height < best[0]: best = (width * height, width, height, at)
    _, width, height, at = best
    im = Image.new('RGBA', (width, height))
    for i in used: im.paste(cut[i], at[i])
    return im, {i: at[i] + cut[i].size for i in used}, shift

def record(rects, used, new, frs, anims):
    near = all(-128 <= v < 128 for f in frs for q in f for v in q[1:])
    r = bytearray(struct.pack('<BBH', len(anims) | (128 if near else 0), len(used), len(frs)))
    for i in used:
        assert rects[i][2] < 256 and rects[i][3] < 256
        r += struct.pack('<HHBB', *rects[i])
    for a in anims:
        r.append(len(a))
        for f, ms in a: r += bytes((f, min(255, round(ms / 10))))
    for f in frs:
        r.append(len(f))
        for i, x, y in f: r += struct.pack('<Bbb' if near else '<Bhh', new[i], x, y)
    return bytes(r)

def indexed(im):
    """A PNG with a palette and as few bits as it takes: the watch unpacks it as it is."""
    a = np.asarray(im).reshape(-1, 4)
    colours, idx = np.unique(a, axis=0, return_inverse=True)
    assert len(colours) <= 16
    out = Image.new('P', im.size); out.putdata(idx.reshape(-1).tolist())
    out.putpalette(colours[:, :3].astype('uint8').tobytes())
    f = io.BytesIO(); bits = 1 if len(colours) <= 2 else 2 if len(colours) <= 4 else 4
    out.save(f, 'PNG', optimize=True, bits=bits, transparency=bytes(colours[:, 3].tolist()))
    f = f.getvalue(); assert f[24] == bits and f[25] == 3, (f[24], f[25], bits)
    return f

def figure(name, png, table, frs, anims, colours=15):
    sheet = Image.open(io.BytesIO(png)).convert('RGBA'); sp = sprites(table)
    sp = {i: r for i, r in sp.items() if r[2] and r[3]}
    frs = [[p for p in f if p[0] in sp] for f in frs]
    used = sorted({p[0] for f in frs for p in f})
    if not used: records.append((name, b'', b'')); return 0
    atlas, rects, shift = pack(sheet, sp, used)
    frs = [[(i, x + shift[i][0], y + shift[i][1]) for i, x, y in f] for f in frs]
    records.append((name, record(rects, used, {i: n for n, i in enumerate(used)}, frs, anims), indexed(convert(atlas, colours))))
    return atlas.width * atlas.height

def beast(k, i):
    line = re.search(r'<beast id="%d" (.*?)/>' % i, text('beasts.xml'))[1]
    size = int((re.search(r'animsize="(\d)"', line) or [0, 1])[1])
    p = unpak('beast%d' % i); sp = sprites(p[1])
    layered = [anchored([f], sp)[0] for f in frames(p[2], size)]
    least = 80
    while True:         # the biggest give up more in-between pictures: the watch has little memory
        kept = {f for a in range(8) for f, _ in quicken(anim(p[3 + a]), least)}
        parts = {q[0] for f in kept for l in range(4) if f + l < len(layered) for q in layered[f + l]}
        if sum(sp[q][2] * sp[q][3] for q in parts) <= (32000 if k < 19 else 25000) or least >= 900: break
        least += 20
    anims, order = [], []
    for a in range(8):
        steps = []
        for f, ms in quicken(anim(p[3 + a]), least):
            if f not in order: order.append(f)
            steps.append((order.index(f), ms))
        anims.append(steps)
    merged = [sum((layered[f + l] for l in range(4) if f + l < len(layered)), []) for f in order]
    return figure('BEAST_%d' % k, p[0], p[1], merged, anims)

areas = []
for k, i in enumerate(BEASTS):
    if i != 24: areas.append(beast(k, i))
# the hero: his body with bare hands (steps 0..31) and with a weapon (32..62)
p = unpak('pers1'); sp = sprites(p[1]); body = anchored(frames(p[2], 1), sp)
animations = [anim(x) for x in p[3:19]]
SPLIT = min(f for f, _ in animations[8]) // 4
STEPS = len(body) // 4
for name, part, lo, hi in (('BODY', animations[:8], 0, SPLIT), ('BODY_ARMED', animations[8:], SPLIT, STEPS)):
    figure(name, p[0], p[1], body[lo * 4:hi * 4], [[(f // 4 - lo, ms) for f, ms in a] for a in part])
def of(tag, xml, look):
    block = re.search(r'<man>(.*?)</man>', text(xml), re.S)[1]
    for line in re.findall(r'<%s (.*?)/>' % tag, block):
        a = dict(re.findall(r'(\w+)="([^"]*)"', line))
        if int(a['id']) == look: return a
hair = of('hear', 'options.xml', 3); p = unpak('hear' + hair['main']); k = (int(hair['item']) - 1) * 3
figure('HAIR', p[k], p[k + 1], anchored(frames(p[k + 2], int(hair.get('animsize', 1))), sprites(p[k + 1])), [])
# clothes: index = set * 8 + slot, as in the catalog. These weapons all go behind the body, layer by layer
for s, look in enumerate(LOOKS):
    for slot, kind in enumerate(SLOTS):
        a = of('clothes', kind + 's.xml', look); p = unpak('%ss%s' % (kind, a['main']))
        hand = kind in ('sword', 'shield'); k = (int(a['item']) - 1) * (4 if hand else 3)
        assert not a.get('pal')
        frs = anchored(frames(p[k + 2], int(a.get('animsize', 1))), sprites(p[k + 1]))
        figure('GEAR_%d' % (s * 8 + slot), p[k], p[k + 1], frs[:SPLIT * 4] if kind != 'sword' else [], [])
        figure('GEAR_%d_ARMED' % (s * 8 + slot), p[k], p[k + 1], frs[SPLIT * 4:], [])
        if kind == 'sword':
            assert a.get('lcount', '4') in ('', '4') and a.get('lshift', '0') in ('', '0') and a.get('ord_bot') != 'false'
for n, look in enumerate(CLOAKS):
    a = of('clothes', 'raincoats.xml', look); p = unpak('raincoats' + a['main']); k = (int(a['item']) - 1) * 3
    frs = anchored(frames(p[k + 2], int(a.get('animsize', 1))), sprites(p[k + 1]))
    figure('CLOAK_%d' % n, p[k], p[k + 1], frs[:SPLIT * 4], [])
    figure('CLOAK_%d_ARMED' % n, p[k], p[k + 1], frs[SPLIT * 4:], [])
p = unpak('super_punch')
figure('SUPER', p[0], p[1], anchored(frames(p[2], 1), sprites(p[1])), [], 3)
for n in range(1, 5):
    p = unpak('elixir_effect%d' % n); frs = anchored(frames(p[2], 2 if n == 3 else 1), sprites(p[1]))
    figure('FX_%d' % n, p[0], p[1], frs, [quicken(anim(p[3]))], 3)
p = unpak('selecter_battle')
figure('SELECTOR', p[0], p[1], anchored(frames(p[2], 1), sprites(p[1])), [])
# arenas the server used for the bestiary's fights, cut to the width of the screen
for name, n in (('ARENA_0', 17), ('ARENA_1', 6)):
    im = Image.open(io.BytesIO(unpak('battle_back%d' % n)[0]))
    save(name, convert(im.crop((2, 0, 202, 127)), 4, 14))
def strip(name, pics, size, how=convert):
    im = Image.new('RGBA', (size, size * len(pics)))
    for i, d in enumerate(pics): im.paste(Image.open(io.BytesIO(d)).convert('RGBA').crop((0, 0, size, size)), (0, i * size))
    save(name, how(im), False)
icons = unpak('icons_beasts'); strip('BEAST_ICONS', [icons[i - 1] for i in BEASTS], 28)
# icons.bin: u16 where each picture begins and where all ends, then small PNGs of 28x28. Things set
# by set, scrolls, cloaks, elixirs: one by one, so that the watch holds only those it shows
kinds = [unpak('icons_' + kind) for kind in SLOTS]
pics = [icons[i - 1] for i in LOOKS for icons in kinds]
for name, chosen in (('rolls', SCROLLS), ('raincoats', CLOAKS), ('goods', ELIXIRS)):
    icons = unpak('icons_' + name); pics += [icons[i - 1] for i in chosen]
pics = [indexed(convert(Image.open(io.BytesIO(d)).convert('RGBA').crop((0, 0, 28, 28)), 15)) for d in pics]
at, blob = 2 * len(pics) + 2, b''
for d in pics: blob += struct.pack('<H', at); at += len(d)
(ROOT / 'resources' / 'icons.bin').write_bytes(blob + struct.pack('<H', at) + b''.join(pics))
media.append({'type': 'raw', 'name': 'ICONS', 'file': 'icons.bin'})
icons = unpak('icons_bonuses'); strip('BONUSES', icons[1:5], 13)     # of the elixirs, in the same order
# the wall behind the hero in the inventory and on the character's page
im = Image.open(io.BytesIO(unpak('gui')[28])).convert('RGB')
save('ROOM', convert(im.crop((5, 15, 57, 127)), 12, 5))
strip('COINS', unpak('icons_shop')[:3], 12, plain)
signs = [x for x in unpak('battle_gui') if x[1:4] == b'PNG' and struct.unpack('>I', x[16:20])[0] == 13]
strip('SIGNS', signs[:3], 13)          # bleeding, poison, fire

# figures.bin: u32 where each record and each picture begins, two by two, then where all ends
at, places, tail = 8 * len(records) + 4, {}, bytearray()
blob = bytearray()
for _, r, png in records:
    blob += struct.pack('<I', at + len(tail)); tail += r
    blob += struct.pack('<I', at + len(tail)); tail += png
blob += struct.pack('<I', at + len(tail)) + tail
(ROOT / 'resources' / 'figures.bin').write_bytes(blob)
media.append({'type': 'raw', 'name': 'FIGURES', 'file': 'figures.bin'})
lines = ['/* Written by tools/import_battle.py. */', '#ifndef FIGURE_IDS_H', '#define FIGURE_IDS_H',
         'enum { FIG_SPLIT = %d };' % SPLIT, 'enum {']
lines += [' FIGURE_%s,' % n for n in dict.fromkeys(n for n, *_ in records) if not re.match(r'(BEAST_[1-9]|(GEAR|CLOAK)_(0_|[1-9]))', n)]
order = [n for n, *_ in records]
lines = [l if not l.startswith(' FIGURE_') else ' %s = %d,' % (l.strip(' ,'), order.index(l.strip(' ,')[7:])) for l in lines]
lines += ['};', '#endif', '']
(ROOT / 'src' / 'c' / 'figure_ids.h').write_text('\n'.join(lines))
for old in GFX.glob('fig_*.png'): old.unlink()
path = ROOT / 'package.json'; config = json.loads(path.read_text())
mine = {m['name'] for m in media}
config['pebble']['resources']['media'] = [m for m in config['pebble']['resources']['media'] if m['name'] not in mine and not m['name'].startswith(('FIG_', 'ITEM_ICONS_', 'SCROLL_ICONS', 'CLOAK_ICONS', 'PORTRAIT'))] + media
path.write_text(json.dumps(config, ensure_ascii=False, indent=2) + '\n')
size = sum((ROOT / 'resources' / m['file']).stat().st_size for m in config['pebble']['resources']['media'])
print(len(config['pebble']['resources']['media']), 'resources,', size // 1024, 'KB; largest beast', max(areas) // 2048,
      'KB in memory; figures.bin', len(blob) // 1024, 'KB; steps', STEPS, SPLIT)
