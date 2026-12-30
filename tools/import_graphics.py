"""Convert only the owner-authorized artwork in the provided JAR to Pebble resources.
Usage: python3 tools/import_graphics.py path/to/eldor.jar
Requires ImageMagick 7. No sound files are accessed. All crops come from the
original sprite tables; there is no generative reconstruction."""
from pathlib import Path
import itertools, struct, subprocess, sys, tempfile, zipfile, json
ROOT=Path(__file__).resolve().parents[1]
GFX=ROOT/'resources'/'gfx';GFX.mkdir(parents=True,exist_ok=True)
JAR=Path(sys.argv[1])
def im(*args):
 subprocess.run(['magick',*[str(a) for a in args]],check=True)
def unpak(z,name):
 data=z.read('res/240x320/'+name+'.pak')
 count=struct.unpack_from('>I',data)[0];sizes=struct.unpack_from('>'+str(count)+'I',data,4)
 pos=4+4*count; result=[]
 for n in sizes:
  result.append(bytes(b^0x15 for b in data[pos:pos+n]));pos+=n
 if pos!=len(data):raise ValueError(name)
 return result
def table(data):
 assert data[0]==1
 return {i:(x,y,w,h) for i,x,y,w,h in (data[j:j+5] for j in range(2,len(data),5))}
resources=[]
def resource(name,png):
 resources.append({'type':'bitmap','name':name,'file':'gfx/'+png,'memoryFormat':'8Bit'})
with tempfile.TemporaryDirectory() as d, zipfile.ZipFile(JAR) as z:
 t=Path(d);gui=unpak(z,'gui');city=unpak(z,'loc_menu_top2');buildings=unpak(z,'icons_buildings')
 locicons=unpak(z,'icons_locates')
 for name,data in [('skin',gui[10]),('tabs',gui[8]),('font',gui[0]),('city_sheet',city[0])]:
  (t/(name+'.png')).write_bytes(data)
 palette=t/'palette.png'
 calibration=json.loads((ROOT/'tools'/'pebble_display_palette.json').read_text())
 im(*['xc:'+c['display'] for c in calibration],'+append',palette)
 # Crop actual original sprite rectangles from their tables.
 for atlas,meta in [('skin',gui[11]),('tabs',gui[9])]:
  for i,(x,y,w,h) in table(meta).items():
   im(t/(atlas+'.png'),'-crop',f'{w}x{h}+{x}+{y}','+repage',t/f'{atlas}{i}.png')
 def sized(src,w,h,out):
  im(src,'-filter','point','-resize',f'{w}x{h}!',out)
 def quant(src,out,dither=False,alpha=True):
  # RGB mapping by nearest palette values; preserve original one-bit transparency separately.
  cmd=['magick',str(src),'-alpha','off']
  if dither:cmd+=['-dither','FloydSteinberg']
  else:cmd+=['+dither']
  cmd+=['-remap',str(palette)]
  # Match the measured display colors, then encode them back to the ARGB8 values.
  # This prevents brown wood from skewing red/pink after the display correction.
  for c in calibration:
   if c['encoded']!=c['display']:cmd+=['-fill',c['encoded'],'-opaque',c['display']]
  cmd+=['+repage']
  if alpha:
   m=t/'mask.png';im(src,'-alpha','extract',m)
   cmd += [str(m),'-compose','CopyOpacity','-composite','PNG32:'+str(out)]
  else:cmd += ['PNG24:'+str(out)]
  subprocess.run(cmd,check=True)
 # Original city panorama: sprite 0, resized proportionally for 176px content width.
 x,y,w,h=table(city[1])[0]
 im(t/'city_sheet.png','-crop',f'{w}x{h}+{x}+{y}','+repage','-filter','point','-resize','176x28!',t/'city.png')
 quant(t/'city.png',GFX/'city.png',True,False);resource('CITY','city.png')
 # Original wooden side columns scaled from 18x36 to 12x24 and tiled.
 for i in (0,1):
  sized(t/f'skin{i}.png',12,24,t/f'pillar{i}.png')
  quant(t/f'pillar{i}.png',GFX/f'pillar{i}.png',False,False);resource(f'PILLAR_{i}',f'pillar{i}.png')
 # Rivets; directly tile the original strip.
 quant(t/'skin2.png',GFX/'rivets.png',False,False);resource('RIVETS','rivets.png')
 # Selection hooks, links, scrollbar knob components (source originals).
 for i in range(24,34):
  quant(t/f'skin{i}.png',GFX/f'orn{i}.png',False,True);resource(f'ORN_{i}',f'orn{i}.png')
 # Reusable original active/inactive tab pieces for localized tab widths.
 for i in range(6):
  out=GFX/f'tab_part{i}.png'
  quant(t/f'tabs{i}.png',out,False,True);resource(f'TAB_PART_{i}',out.name)
 for old in GFX.glob('tabs[0-9].png'):
  old.unlink()
 # From screenshots: tavern, square, school, forge, sultanate, arena, shop, junk dealer, barber, temple, bestiary.
 order=(8,11,12,10,0,1,2,3,14,4,5)
 for idx,srcidx in enumerate(order):
  if idx in (1,5):continue # town square and arena: not in the offline city
  src=t/f'icon{idx}.png';src.write_bytes(buildings[srcidx])
  out=GFX/f'building{idx}.png';quant(src,out,False,True);resource(f'BUILDING_{idx}',out.name)
 # Other screens: original UI portrait, sword and shield as decorative context only.
 for name,data in [('portrait',gui[12]),('sword',gui[14]),('shield',gui[15]),('location',locicons[1])]:
  src=t/f'{name}.png';src.write_bytes(data)
  out=GFX/f'{name}.png';quant(src,out,False,True);resource(name.upper(),out.name)
 # Original pixel font in an efficient C array; glyphs copied from the bitmap
 # and aligned using the original game's own per-character vertical offsets.
 mask=subprocess.check_output(['magick',str(t/'font.png'),'-alpha','extract','-depth','8','gray:-'])
 glyphs=table(gui[2]); chars=gui[1][:158].decode('cp1251')
 shifts=gui[3]
 # Store extracted glyphs and add the eight Ukrainian letters absent from the original font.
 # Ukrainian Є/є use reflected Э/э, І/і use the matching Latin glyphs.
 # New Ї/ї and Ґ/ґ are deliberate small extensions, not original game glyphs.
 font={}
 for idx,ch in enumerate(chars):
  x,y,w,h=glyphs[idx]; dy=shifts[3+idx*2]; assert h<=12 and w<=16
  pixels=[]
  for yy in range(h):
   n=0
   for xx in range(w):
    if mask[(y+yy)*84+x+xx]>127:n|=1<<xx
   pixels.append(n)
  font[ch]=(w,h,dy,pixels)
 def mirror(ch):
  w,h,dy,bits=font[ch]
  return (w,h,dy,[int(f'{v:0{w}b}'[::-1],2) for v in bits])
 font['Є']=mirror('Э');font['є']=mirror('э')
 font['І']=font['I'];font['і']=font['i']
 font['Ї']=(3,11,1,[5,0]+[2]*9)
 font['ї']=(3,9,3,[5,0]+[2]*7)
 for new,base in [('Ґ','Г'),('ґ','г')]:
  w,h,dy,bits=font[base]
  font[new]=(w,h+1,dy-1,[1<<(w-1)]+bits)
 rows=['/* Original licensed glyphs with eight Ukrainian extensions. */',
       'typedef struct { uint16_t code; uint8_t w,h,dy; uint16_t bits[12]; } Glyph;',
       'static const Glyph original_font[] = {']
 for ch,(w,h,dy,pixels) in font.items():
  rows.append('{%d,%d,%d,%d,{%s}},'%(ord(ch),w,h,dy,','.join('0x%04x'%n for n in pixels)))
 rows+=['};']
 (ROOT/'src'/'c'/'original_font.h').write_text('\n'.join(rows)+'\n')
 p=ROOT/'package.json';config=json.loads(p.read_text())
 config['pebble']['resources']['media']=resources
 p.write_text(json.dumps(config,ensure_ascii=False,indent=2)+'\n')
 print('Converted',len(resources),'bitmap resources and',len(font),'font glyphs')
