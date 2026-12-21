"""Optional developer step. The generated table ships with the source."""
from pathlib import Path
from PIL import ImageFont
import sys
font = sys.argv[1] if len(sys.argv)>1 else 'NotoSansSC-VF.ttf'
src = '\n'.join(Path(p).read_text(encoding='utf8') for p in ['ui.h','host.h','main.c','history.h','records_ui.inc'])
codes=sorted({ord(c) for c in src if ord(c)>127}|set(range(32,127)))
rows=[]
data=bytearray()
for size in (15,16,17,18,19,20,21,22,23,24,27,32,35):
    f=ImageFont.truetype(font,size)
    f.set_variation_by_axes([600 if size>=23 else 500])
    for code in codes:
        if code>127 and size in (32,35):continue
        mask,(x,y)=f.getmask2(chr(code),mode='L',anchor='ls')
        w,h=mask.size
        off=len(data)
        buf=bytes(mask)
        for i in range(0,len(buf),2):
            data.append((buf[i]>>4)|((buf[i+1]&240) if i+1<len(buf) else 0))
        rows.append((size*65536+code,off,w,h,x,y,round(f.getlength(chr(code)))))
with open('glyphs.inc','w',encoding='ascii',newline='\n') as out:
    out.write('// SwitchSD Mark glyphs derived from Noto Sans SC. See OFL.txt\n')
    out.write('static const Glyph table[]={\n')
    for r in rows:out.write('{'+','.join(map(str,r))+'},\n')
    out.write('};\nstatic const unsigned char coverage[]={\n')
    for i in range(0,len(data),32):out.write(','.join(map(str,data[i:i+32]))+',\n')
    out.write('};\n')
print(len(rows),'glyphs,',len(data),'bytes')

# libnx console uses one byte per fixed-width 16x16 cell.
source=Path('lite_utf8.h').read_text(encoding='utf8')
han=sorted({c for c in source if ord(c)>127})
assert len(han)<=128
from PIL import Image,ImageDraw
f=ImageFont.truetype(font,16)
f.set_variation_by_axes([500])
with open('lite_font.inc','w',encoding='ascii',newline='\n') as out:
    out.write('// Noto Sans SC. See OFL.txt\nstatic const uint16_t hanTiles[][16]={\n')
    for n,ch in enumerate(han,128):
        tile=Image.new('L',(16,16))
        ImageDraw.Draw(tile).text((8,8),ch,font=f,fill=255,anchor='mm')
        rows=[sum((tile.getpixel((x,y))>=96)<<(15-x) for x in range(16)) for y in range(16)]
        assert any(rows),ch
        out.write('{'+','.join(map(str,rows))+'},\n')
        source=source.replace(ch,'\\%03o'%n)
    out.write('};\n')
Path('lite.h').write_bytes(('// Generated from lite_utf8.h by glyphs.py\n'+source).encode('ascii'))
print(len(han),'console glyphs')
