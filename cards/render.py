from pathlib import Path
import csv
import functools
import io
import struct
import zlib
from PIL import Image, ImageDraw, ImageFont
from art import ICONS, scene

HERE = Path(__file__).resolve().parent
PREVIEW = HERE.parent / 'preview'

@functools.lru_cache(None)
def font(family, size, weight):
    f = ImageFont.truetype(HERE.parent / 'fonts' / (family+'.ttf'),size)
    f.set_variation_by_axes([weight])
    return f

def ink(layer):
    layer = layer.point(lambda p: 255 if p >= 118 else 0,'1')
    return layer.crop(layer.getbbox())

def text(s, size, weight, headline=False):
    layer = Image.new('L',(600,96))
    pen = ImageDraw.Draw(layer)
    x = 6
    assert s.count('*') % 2 == 0
    for i,part in enumerate(s.split('*')):
        if not part: continue
        face = font('Nunito' if headline else 'Atkinson', size, 790 if i%2 else weight)
        pen.text((round(x),66),part,font=face,fill=255,anchor='ls')
        x += face.getlength(part)
    assert x < 596
    return ink(layer)

def card(row):
    image = Image.new('1',(200,200),255)
    def put(mask, cx, cy):
        x,y = cx-mask.width//2,cy-mask.height//2
        assert 5<=x and x+mask.width<=195 and y>=2 and y+mask.height<=173, (row['word'],x,y,mask.size)
        assert image.crop((x-1,y-1,x+mask.width+1,y+mask.height+1)).getextrema()==(255,255), (row['word'],y)
        image.paste(0,(x,y),mask)

    def fit(lines, top, low, weight, width, height, headline=False):
        for size in range(top,low-1,-1):
            parts=[text(s,size,weight,headline) for s in lines]
            if all(p.width<=width and p.height<=height for p in parts): return parts
        raise ValueError((row['word'], lines, size, [p.size for p in parts]))

    side = text(row['word'],29,1000,True).width<=124
    art = scene(row['illustration'])
    art = art.crop(art.getbbox())
    w,h = (52,49) if side else (65,29)
    art.thumbnail((w,h),Image.Resampling.LANCZOS)
    put(ink(art),38 if side else 100,30 if side else 17)
    head, = fit([row['word']],45 if side else 34,22,1000,124 if side else 188,44 if side else 27,True)
    put(head,131 if side else 100,30 if side else 47)
    meaning = row['meaning'].replace('anyway / still','*anyway* / still')
    gloss, = fit([meaning],21 if side else 19,16,650,188,19 if side else 17)
    put(gloss,100,68 if side else 71)
    for field,ys,start,wt in [('swedish',(93,116),20,580),('english',(142,163),20,500)]:
        lines = row[field].split('|')
        assert len(lines)==2 and any('*' in s for s in lines)
        masks = fit(lines,start,16,wt,188,20 if field=='swedish' else 18)
        for mask,y in zip(masks,ys): put(mask,100,y)
    image.paste(forecast,(0,176))
    return image

def output(cards):
    dest=HERE / 'pilot'
    dest.mkdir(exist_ok=True)
    stream=io.BytesIO()
    offsets=[]
    pages=[]
    for i,(row,image) in enumerate(cards):
        image.save(dest/f"{i+1:02d}-{row['word']}.png")
        data=image.tobytes()
        assert len(data)==5000
        offsets.append(stream.tell())
        stream.write(zlib.compress(data,9))
        j = i%10
        if j==0:
            page=Image.new('RGB',(2320,1120),'#ebefea')
            pages.append(page)
            draw=ImageDraw.Draw(page)
            draw.text((54,32),f'Svenska    /    {i+1:02d} – {i+10:02d}',fill='#152f2e',font=font('Nunito',52,1000))
            draw.text((2262,49),f'ILLUSTRATED SWEDISH      •      {i//10+1} / 5',anchor='rt',fill='#335950',font=font('Atkinson',29,700))
            draw.text((54,1032),'BOOT       Tap: known & next         /         Hold 2s: difficult & keep         /         No press: keep until morning',fill='#335950',font=font('Atkinson',32,550))
            draw.text((2262,1040),'SAMPLE WEATHER',anchor='rt',fill='#335950',font=font('Atkinson',25,600))
        x,y=56+452*(j%5),142+444*(j//5)
        page.paste(image.resize((400,400),Image.Resampling.NEAREST),(x,y))
    offsets.append(stream.tell())
    blob=stream.getvalue()
    for i,(_,img) in enumerate(cards):
        assert zlib.decompress(blob[offsets[i]:offsets[i+1]])==img.tobytes()
    (PREVIEW / 'deck.bin').write_bytes(struct.pack('<51I',*offsets)+blob)
    end=Image.new('1',(200,200),255)
    for y,s,sz,weight in [(34,'50 / 50',26,750),(90,'Alla klara!',36,1000),(133,'All done!',21,550)]:
        mask=text(s,sz,weight,y==90)
        end.paste(0,(100-mask.width//2,y-mask.height//2),mask)
    end.paste(forecast,(0,176))
    (PREVIEW / 'complete.bin').write_bytes(zlib.compress(end.tobytes(),9))
    print(len(cards),'cards, compressed bytes:',len(blob)+204)
    pages[0].save(PREVIEW / 'Svenska-50.pdf',save_all=True,append_images=pages[1:],resolution=144,quality=98,subsampling=0)

if __name__=='__main__':
    forecast=Image.open(ICONS / 'forecast.png')
    with (HERE / 'words.csv').open(encoding='utf-8') as file:
        rows=list(csv.DictReader(file))
    assert len(rows)==len({r['word'] for r in rows})==len({r['illustration'] for r in rows})==50
    output([(r,card(r)) for r in rows])
