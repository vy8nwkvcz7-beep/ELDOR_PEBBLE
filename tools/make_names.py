"""data/item_names.json -> resources/names.bin: the names of the 104 items in three languages.
They stay in flash: 13 KB of the watch's 128 would be gone otherwise.
Layout: u16 offset of every name (English, Russian, Ukrainian, 104 each) and of the end, then UTF-8."""
import json, struct
from pathlib import Path
ROOT = Path(__file__).resolve().parents[1]
names = json.loads((ROOT / 'data' / 'item_names.json').read_text())
flat = [n.encode() for l in ('en', 'ru', 'uk') for n in names[l]]
assert len(flat) == 312 and max(map(len, flat)) < 80
at, out = 2 * 313, b''
for n in flat: out += struct.pack('<H', at); at += len(n)
(ROOT / 'resources' / 'names.bin').write_bytes(out + struct.pack('<H', at) + b''.join(flat))
p = ROOT / 'package.json'; c = json.loads(p.read_text()); m = c['pebble']['resources']['media']
if not any(x['name'] == 'NAMES' for x in m): m.append({'type': 'raw', 'name': 'NAMES', 'file': 'names.bin'})
p.write_text(json.dumps(c, ensure_ascii=False, indent=2) + '\n')
