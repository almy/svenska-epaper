"""Make the SD deck without building firmware or touching device state."""
import argparse
import csv
from functools import lru_cache
import hashlib
import json
from pathlib import Path
import struct
import unicodedata
from zipfile import ZIP_DEFLATED, ZipFile, ZipInfo
from zlib import crc32

from PIL import Image, ImageDraw, ImageFont

ROOT = Path(__file__).resolve().parent.parent
BUILD = ROOT / 'firmware/build'
ART = ROOT / 'cards/illustrated'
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


def vocabulary(include_candidates):
    study = list(illustrated('dictionary/study.csv', 'cards/study'))
    yield from study[:10]
    yield from illustrated('cards/words.csv', 'cards/pilot')
    yield from study[10:]
    if include_candidates:
        examples = {}
        for row in rows(ROOT / 'dictionary/examples.csv'):
            key = row['sense_key']
            if not key or key in examples:
                raise ValueError(f'Missing or duplicate example sense: {key}')
            examples[key] = row
        for row in rows(ROOT / 'dictionary/ranked.csv'):
            if row['status'] == 'candidate':
                if not row['example_sv'].strip() or not row['example_en'].strip():
                    raise ValueError(f"Incomplete bilingual example for {row['word']}")
                example = examples.pop(row['sense_key'], None)
                if (not example or example['word'] != row['word']
                        or example['swedish'] != row['example_sv'] or example['english'] != row['example_en']
                        or (example.get('meaning') and example['meaning'] != row['meaning'])):
                    raise ValueError(f"Rebuild dictionary/ranked.csv: stale example for {row['word']}")
                yield dict(word=row['word'], meaning=row['meaning'],
                           swedish=row['example_sv'], english=row['example_en'], image='')
        if examples:
            raise ValueError(f'{len(examples)} examples missing from dictionary/ranked.csv')


def illustration_digest(row, path):
    text = json.dumps([row[field] for field in FIELDS[:-1]], ensure_ascii=False)
    digest = hashlib.sha256(text.encode('utf-8'))
    digest.update((ART / 'icons' / path.name).read_bytes())
    digest.update(path.read_bytes())
    return digest.hexdigest()


def dictionary(include_candidates, refresh=False):
    manifest = ART / 'motifs.json'
    motifs = json.loads(manifest.read_text(encoding='utf-8'))
    images = {item['word']: (ART / f'{int(number):03}.png', item) for number, item in motifs.items()}
    if len(images) != len(motifs):
        raise ValueError('Duplicate word in illustration manifest')
    changed = {}
    for row in vocabulary(include_candidates):
        art = images.pop(row['word'], None)
        if art:
            path, item = art
            if item['sha256'] != illustration_digest(row, path):
                if not refresh:
                    raise ValueError(f"Stale illustration for {row['word']}: run deck.py --refresh-art")
                with Image.open(ART / 'icons' / path.name) as icon:
                    changed[path] = (row, item, text_card(row, icon))
            row['image'] = str(path.relative_to(ROOT))
        yield row
    if include_candidates and images:
        raise ValueError(f'Illustrations without matching words: {sorted(images)}')
    if changed:
        for path, (row, item, data) in changed.items():
            Image.frombytes('1', (200, 176), data).save(path)
            item['sha256'] = illustration_digest(row, path)
        manifest.write_text(json.dumps(motifs, ensure_ascii=False, indent=2) + '\n', encoding='utf-8')


@lru_cache(None)
def font(size, weight):
    face = ImageFont.truetype(str(ROOT / 'fonts' / ('Nunito.ttf' if weight == 1000 else 'Atkinson.ttf')), size)
    face.set_variation_by_axes([weight])
    return face


def text_card(row, icon=None):
    image = Image.new('L', (200, 176), 255)
    pen = ImageDraw.Draw(image)

    def block(text, top, bottom, start, weight, left=0, allow_short_gloss=False):
        words = text.split()
        if not words:
            raise ValueError(f"Missing text for {row['word']}")
        for size in range(start, 12, -1):
            face = font(size, weight)
            lines = ['']
            for word in words:
                line = (lines[-1] + ' ' + word).strip()
                if lines[-1] and face.getlength(line) > 182-left:
                    lines.append(word)
                else:
                    lines[-1] = line
            label = '\n'.join(lines)
            style = dict(font=face, spacing=3, align='center')
            a, b, c, d = pen.multiline_textbbox((0, 0), label, **style)
            if c-a <= 186-left and d-b <= bottom-top:
                pen.multiline_text(((200+left-c-a)//2, (top+bottom-d-b)//2), label, fill=0, **style)
                return
        if allow_short_gloss:
            short = text.split(';')[0].split(',')[0].split(' ("')[0]
            if short != text:
                return block(short, top, bottom, start, weight, left)
        raise ValueError(f"Text does not fit for {row['word']}: {text}")

    compact = icon is not None or (row.get('english') and max(len(row['swedish']), len(row['english'])) > 36)
    gloss = row['meaning']
    divider = 68 if compact else 96
    if icon is not None:
        if icon.mode != '1' or icon.size != (56, 52):
            raise ValueError(f"Expected a monochrome 56x52 icon for {row['word']}")
        image.paste(icon, (3, 8))
        block(row['word'].capitalize(), 2, 34, 34, 1000, left=58)
        block(gloss, 34, 65, 21, 700, left=58, allow_short_gloss=True)
    else:
        block(row['word'], 5, 35 if compact else 47, 38, 1000)
        top, bottom = (37, 64) if compact else (51, 92)
        if compact and len(gloss) > 23:
            top, bottom = 35, 65
        block(gloss, top, bottom, 21, 700, allow_short_gloss=True)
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


def release(target):
    archive = BUILD / 'Svenska-3050-microSD.zip'
    files = {
        'svenska/deck.sv1': target,
        'INSTALL.txt': ROOT / 'cards/INSTALL.txt',
        'credits/Atkinson-OFL.txt': ROOT / 'fonts/Atkinson-OFL.txt',
        'credits/Nunito-OFL.txt': ROOT / 'fonts/Nunito-OFL.txt',
    }
    for name in ('ATTRIBUTION.md', 'LICENSE-DATA', 'LICENSE', 'Lucide-LICENSE.txt'):
        files[f'credits/{name}'] = ROOT / 'dictionary/credits' / name
    heading = '## Dictionary attribution and reuse'
    readme = (ROOT / 'dictionary/README.md').read_text(encoding='utf-8')
    credits = readme[readme.index(heading):].replace('](credits/', '](')
    staged = archive.with_suffix('.tmp')
    try:
        with ZipFile(staged, 'w') as bundle:
            for name, path in files.items():
                bundle.writestr(ZipInfo(name), path.read_bytes(), compress_type=ZIP_DEFLATED)
            bundle.writestr(ZipInfo('credits/B1-plus.md'), credits, compress_type=ZIP_DEFLATED)
        staged.replace(archive)
    finally:
        staged.unlink(missing_ok=True)
    print(archive)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    mode = parser.add_mutually_exclusive_group()
    mode.add_argument('--csv', type=Path, help='Use an edited deck CSV instead of the dictionary')
    mode.add_argument('--study-only', action='store_true', help='Exclude the 2,900 candidate entries')
    mode.add_argument('--release', action='store_true', help='Package the full deck, instructions and credits as a ZIP')
    mode.add_argument('--refresh-art', action='store_true', help='Redraw changed dictionary cards with their icons')
    parser.add_argument('--export', type=Path, help='Also save the editable card list')
    args = parser.parse_args()
    cards = list(rows(args.csv) if args.csv else dictionary(not args.study_only, args.refresh_art))
    illustrated_count = sum(bool(r.get('image')) for r in cards)
    if args.release and (len(cards), illustrated_count) != (3050, 260):
        raise ValueError('A release requires 3,050 cards with 260 illustrations')
    target = BUILD / 'sd/svenska/deck.sv1'
    pack(cards, target)
    if args.release:
        release(target)
    if args.export:
        with args.export.open('x', encoding='utf-8', newline='') as file:
            writer = csv.DictWriter(file, FIELDS)
            writer.writeheader()
            writer.writerows(cards)
    print(f'{target}: {len(cards)} cards, {illustrated_count} illustrated')


if __name__ == '__main__':
    main()
