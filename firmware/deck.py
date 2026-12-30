"""Make the SD deck without building firmware or touching device state."""
import argparse
import csv
import io
from pathlib import Path
import struct
import unicodedata
from zipfile import ZIP_DEFLATED, ZipFile, ZipInfo
from zlib import crc32

from PIL import Image, ImageDraw

if __package__:
    from . import level_card
else:
    import level_card

ROOT = Path(__file__).resolve().parent.parent
BUILD = ROOT / 'firmware/build'
FIELDS = ('word', 'meaning', 'swedish', 'english', 'image', 'deck_card', 'sense_key',
          'cefr', 'cefr_status', 'display_level', 'kelly_id', 'gloss', 'highlight_sv', 'highlight_en', 'motif')
HEADER = struct.Struct('<4sII')
ENTRY = struct.Struct('<II')
FRAME = 25 * 176


def word_id(row):
    word = unicodedata.normalize('NFC', ' '.join(row['word'].split()).casefold())
    return crc32(word.encode())


def pack_levels(cards, target):
    index = bytearray()
    for row in cards:
        level = row.get('cefr', '')
        if level not in ('A1', 'A2', 'B1', 'B2', 'C1', 'C2'):
            # Old/custom CSVs without levels remain usable in Random mode.
            target.unlink(missing_ok=True)
            print('WARN: missing CEFR levels; this deck uses Random')
            return
        index.extend(ENTRY.pack(word_id(row), 'ABC'.index(level[0])))
    staged = target.with_suffix('.tmp')
    try:
        staged.write_bytes(HEADER.pack(b'SVL1', len(cards), crc32(index)) + index)
        staged.replace(target)
    finally:
        staged.unlink(missing_ok=True)


def rows(path):
    with path.open(encoding='utf-8-sig', newline='') as file:
        yield from csv.DictReader(file)


def study_words(source):
    for row in rows(ROOT / source):
        yield dict(word=row['word'], meaning=row['meaning'],
                   swedish=row['swedish'].replace('|', ' ').replace('*', ''),
                   english=row['english'].replace('|', ' ').replace('*', ''),
                   sense_key=row.get('sense_key', ''), image='')


def vocabulary(include_candidates):
    study = list(study_words('dictionary/study.csv'))
    yield from study[:10]
    yield from study_words('cards/words.csv')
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
                yield dict(word=row['word'], meaning=row['meaning'], sense_key=row['sense_key'],
                           swedish=row['example_sv'], english=row['example_en'], image='')
        if examples:
            raise ValueError(f'{len(examples)} examples missing from dictionary/ranked.csv')


def dictionary(include_candidates):
    levels = {}
    numbers = set()
    for entry in rows(ROOT / 'dictionary/levels.csv'):
        number = int(entry['deck_card'])
        if number in numbers or entry['word'] in levels:
            raise ValueError(f"Duplicate card or word in levels.csv: {entry['word']}")
        numbers.add(number)
        levels[entry['word']] = entry
    for row in vocabulary(include_candidates):
        entry = levels.pop(row['word'], None)
        if not entry or entry['sense_key'] != row['sense_key']:
            raise ValueError(f"Missing or mismatched level for {row['word']}")
        yield {**entry, **row}
    if include_candidates and levels:
        raise ValueError(f'{len(levels)} levels missing from the dictionary')


def text_card(row):
    image = Image.new('L', (200, 176), 255)
    pen = ImageDraw.Draw(image)

    def block(text, top, bottom, start, weight, allow_short_gloss=False):
        words = text.split()
        if not words:
            raise ValueError(f"Missing text for {row['word']}")
        for size in range(start, 12, -1):
            face = level_card.font(size, weight)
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
        if allow_short_gloss:
            short = text.split(';')[0].split(',')[0].split(' ("')[0]
            if short != text:
                return block(short, top, bottom, start, weight)
        raise ValueError(f"Text does not fit for {row['word']}: {text}")

    compact = row.get('english') and max(len(row['swedish']), len(row['english'])) > 36
    gloss = row['meaning']
    divider = 68 if compact else 96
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
        if row.get('deck_card'):
            icon = level_card.drawing(ROOT / 'cards/motifs.png', int(row['deck_card']))
            return level_card.render(row, icon)
        return text_card(row)
    path = ROOT / row['image']
    # CSV exports made before the artwork moved still refer to the old directory.
    if not path.exists() and path.parent == ROOT / 'cards':
        path = ROOT / 'cards/pilot' / path.name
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
                word = row['word']
                key = word_id(row)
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
    pack_levels(cards, target.with_name('levels.bin'))


def export(cards, file):
    writer = csv.DictWriter(file, FIELDS, lineterminator='\n')
    writer.writeheader()
    writer.writerows(cards)


def release(target, cards):
    archive = BUILD / 'Svenska-3050-microSD.zip'
    files = {
        'svenska/deck.sv1': target,
        'svenska/levels.bin': target.with_name('levels.bin'),
        'INSTALL.txt': ROOT / 'cards/INSTALL.txt',
        'credits/Atkinson-OFL.txt': ROOT / 'fonts/Atkinson-OFL.txt',
        'credits/Nunito-OFL.txt': ROOT / 'fonts/Nunito-OFL.txt',
    }
    for name in ('ATTRIBUTION.md', 'LICENSE-DATA', 'LICENSE', 'Lucide-LICENSE.txt', 'Icon-LICENSES.txt'):
        files[f'credits/{name}'] = ROOT / 'dictionary/credits' / name
    heading = '## Dictionary attribution and reuse'
    readme = (ROOT / 'dictionary/README.md').read_text(encoding='utf-8')
    credits = readme[readme.index(heading):].replace('](credits/', '](')
    dictionary_csv = io.StringIO()
    export(cards, dictionary_csv)
    staged = archive.with_suffix('.tmp')
    try:
        with ZipFile(staged, 'w') as bundle:
            for name, path in files.items():
                bundle.writestr(ZipInfo(name), path.read_bytes(), compress_type=ZIP_DEFLATED)
            bundle.writestr(ZipInfo('dictionary.csv'), dictionary_csv.getvalue(), compress_type=ZIP_DEFLATED)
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
    parser.add_argument('--export', type=Path, help='Also save the editable card list')
    args = parser.parse_args()
    cards = list(rows(args.csv) if args.csv else dictionary(not args.study_only))
    illustrated_count = sum(bool(r.get('image') or r.get('deck_card')) for r in cards)
    if args.release and (len(cards), illustrated_count) != (3050, 3050):
        raise ValueError('A release requires 3,050 illustrated cards')
    target = BUILD / 'sd/svenska/deck.sv1'
    pack(cards, target)
    if args.release:
        release(target, cards)
    if args.export:
        with args.export.open('x', encoding='utf-8', newline='') as file:
            export(cards, file)
    print(f'{target}: {len(cards)} cards, {illustrated_count} illustrated')


if __name__ == '__main__':
    main()
