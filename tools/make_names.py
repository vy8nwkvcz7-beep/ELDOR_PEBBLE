"""data/names.json -> resources/names.bin: names of the items, beasts, scrolls, cloaks and elixirs in three
languages. They stay in flash: they would take 18 KB of the watch's 128 otherwise.
Layout: u16 offset of every name (173 in English, then Russian, then Ukrainian) and of the end, then UTF-8."""
import json, struct
from pathlib import Path
ROOT = Path(__file__).resolve().parents[1]
names = json.loads((ROOT / 'data' / 'names.json').read_text())
flat = [n.encode() for l in ('en', 'ru', 'uk') for part, count in (('items', 104), ('enemies', 30), ('scrolls', 16), ('cloaks', 4), ('elixirs', 19)) for n in names[l][part]]
assert len(flat) == 519 and max(map(len, flat)) < 80
at, out = 2 * 520, b''
for n in flat: out += struct.pack('<H', at); at += len(n)
(ROOT / 'resources' / 'names.bin').write_bytes(out + struct.pack('<H', at) + b''.join(flat))
p = ROOT / 'package.json'; c = json.loads(p.read_text()); m = c['pebble']['resources']['media']
if not any(x['name'] == 'NAMES' for x in m): m.append({'type': 'raw', 'name': 'NAMES', 'file': 'names.bin'})
p.write_text(json.dumps(c, ensure_ascii=False, indent=2) + '\n')
