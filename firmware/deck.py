"""Make the SD deck without building firmware or touching device state."""
import argparse
import csv
from functools import lru_cache
from pathlib import Path
import struct
import unicodedata
from zlib import crc32

from PIL import Image, ImageDraw, ImageFont

ROOT = Path(__file__).resolve().parent.parent
BUILD = ROOT / 'firmware/build'
FIELDS = ('word', 'meaning', 'swedish', 'english', 'image')
HEADER = struct.Struct('<4sII')
ENTRY = struct.Struct('<II')
FRAME = 25 * 176


def rows(path):
    with path.open(encoding='utf-8-sig', newline='') as file:
        yield from csv.DictReader(file)


def illustrated(source, directory):
    images = {p.stem.split('-', 1)[1].casefold(): p for p in (ROOT / directory).glob('*-*.png')}
    for row in rows(ROOT / source):
        image = images.get(row['word'].casefold())
        yield dict(word=row['word'], meaning=row['meaning'],
                   swedish=row['swedish'].replace('|', ' ').replace('*', ''),
                   english=row['english'].replace('|', ' ').replace('*', ''),
                   image=str(image.relative_to(ROOT)) if image else '')


def dictionary(include_candidates):
    study = list(illustrated('dictionary/study.csv', 'cards/study'))
    yield from study[:10]
    yield from illustrated('cards/words.csv', 'cards/pilot')
    yield from study[10:]
    if include_candidates:
        for row in rows(ROOT / 'dictionary/ranked.csv'):
            if row['status'] == 'candidate':
                if not row['example_sv'].strip() or not row['example_en'].strip():
                    raise ValueError(f"Incomplete bilingual example for {row['word']}")
                yield dict(word=row['word'], meaning=row['meaning'],
                           swedish=row['example_sv'], english=row['example_en'], image='')


@lru_cache(None)
def font(size, weight):
    face = ImageFont.truetype(str(ROOT / 'fonts' / ('Nunito.ttf' if weight == 1000 else 'Atkinson.ttf')), size)
    face.set_variation_by_axes([weight])
    return face


def text_card(row):
    image = Image.new('L', (200, 176), 255)
    pen = ImageDraw.Draw(image)

    def block(text, top, bottom, start, weight):
        words = text.split()
        if not words:
            raise ValueError(f"Missing text for {row['word']}")
        for size in range(start, 12, -1):
            face = font(size, weight)
            lines = ['']
            for word in words:
                line = (lines[-1] + ' ' + word).strip()
                if lines[-1] and face.getlength(line) > 182:
                    lines.append(word)
                else:
                    lines[-1] = line
            label = '\n'.join(lines)
            style = dict(font=face, spacing=3, align='center')
            a, b, c, d = pen.multiline_textbbox((0, 0), label, **style)
            if c-a <= 186 and d-b <= bottom-top:
                pen.multiline_text(((200-c-a)//2, (top+bottom-d-b)//2), label, fill=0, **style)
                return
        raise ValueError(f"Text does not fit for {row['word']}: {text}")

    compact = row.get('english') and max(len(row['swedish']), len(row['english'])) > 36
    block(row['word'], 5, 35 if compact else 47, 38, 1000)
    gloss = row['meaning']
    if len(gloss) > (23 if compact else 46):
        gloss = gloss.split(';')[0].split(',')[0].split(' ("')[0]
    divider = 68 if compact else 96
    block(gloss, 37 if compact else 51, divider-4, 21, 700)
    pen.line((73, divider, 126, divider), fill=0)
    if compact:
        block(row['swedish'], 72, 120, 18, 650)
        block(row['english'], 125, 173, 18, 500)
    elif row.get('english'):
        block(row['swedish'], 100, 134, 18, 650)
        block(row['english'], 139, 173, 18, 500)
    else:
        block(row['swedish'], 101, 172, 20, 550)
    return image.point(lambda p: 255 if p >= 140 else 0, '1').tobytes()


def frame(row):
    if not row.get('image'):
        return text_card(row)
    path = ROOT / row['image']
    # CSV exports made before the artwork moved still refer to the old directories.
    if not path.exists():
        if path.parent == ROOT / 'cards':
            path = ROOT / 'cards/pilot' / path.name
        elif path.parent == ROOT / 'firmware/study':
            path = ROOT / 'cards/study' / path.name
    with Image.open(path) as img:
        if img.mode != '1' or img.size not in ((200, 200), (200, 176)):
            raise ValueError(f'Expected monochrome 200x200 or 200x176: {path}')
        return img.crop((0, 0, 200, 176)).tobytes()


def pack(cards, target):
    if not 1 <= len(cards) <= 8192:
        raise ValueError('Expected 1–8192 cards')
    index = bytearray()
    seen = set()
    target.parent.mkdir(parents=True, exist_ok=True)
    staged = target.with_suffix('.tmp')
    try:
        with staged.open('wb') as out:
            out.seek(HEADER.size + len(cards) * ENTRY.size)
            for row in cards:
                word = unicodedata.normalize('NFC', ' '.join(row['word'].split()).casefold())
                key = crc32(word.encode())
                if not key or key in seen:
                    raise ValueError(f'Missing, duplicate or colliding word: {word}')
                seen.add(key)
                data = frame(row)
                if len(data) != FRAME or len(set(data)) == 1:
                    raise ValueError(f'Invalid card: {word}')
                index.extend(ENTRY.pack(key, crc32(data)))
                out.write(data)
            out.seek(0)
            out.write(HEADER.pack(b'SVD1', len(cards), crc32(index)))
            out.write(index)
        staged.replace(target)
    finally:
        staged.unlink(missing_ok=True)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    mode = parser.add_mutually_exclusive_group()
    mode.add_argument('--csv', type=Path, help='Use an edited deck CSV instead of the dictionary')
    mode.add_argument('--study-only', action='store_true', help='Exclude unreviewed candidates')
    parser.add_argument('--export', type=Path, help='Also save the editable card list')
    args = parser.parse_args()
    cards = list(rows(args.csv) if args.csv else dictionary(not args.study_only))
    target = BUILD / 'sd/svenska/deck.sv1'
    pack(cards, target)
    if args.export:
        with args.export.open('x', encoding='utf-8', newline='') as file:
            writer = csv.DictWriter(file, FIELDS)
            writer.writeheader()
            writer.writerows(cards)
    print(f'{target}: {len(cards)} cards, {sum(bool(r.get("image")) for r in cards)} illustrated')


if __name__ == '__main__':
    main()
