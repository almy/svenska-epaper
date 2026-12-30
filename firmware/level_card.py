"""Render the 200 x 176 study area. Firmware draws the 24 weather rows."""
from functools import lru_cache
from itertools import combinations
from pathlib import Path
import re

from PIL import Image, ImageDraw, ImageFont, ImageOps

FONTS = Path(__file__).resolve().parents[1] / 'fonts'
ICON = (56, 42)
COLUMNS = 25


@lru_cache(1)
def sheet(path):
    with Image.open(path) as image:
        if image.mode != '1' or image.width != COLUMNS*ICON[0] or image.height % ICON[1]:
            raise ValueError(f'Expected a monochrome sheet of {COLUMNS} icons per row: {path}')
        return image.copy()


def drawing(path, number):
    image = sheet(path)
    row, column = divmod(number-1, COLUMNS)
    if row < 0 or row >= image.height // ICON[1]:
        raise ValueError(f'No drawing for deck card {number}')
    x, y = column*ICON[0], row*ICON[1]
    return image.crop((x, y, x+ICON[0], y+ICON[1]))


def validate_level(row):
    estimate = row['cefr_status'] == 'estimate'
    if (row['cefr_status'] not in ('estimate', 'sourced')
            or row['cefr'] not in ('A1', 'A2', 'B1', 'B2', 'C1', 'C2')
            or (estimate and row['cefr'] == 'C2')
            or row['display_level'] != ('~' if estimate else '') + row['cefr']
            or bool(row['kelly_id'].strip()) == estimate):
        raise ValueError(f"Inconsistent level or attribution for {row['word']}")


@lru_cache(None)
def font(size, weight):
    face = ImageFont.truetype(FONTS / ('Nunito.ttf' if weight > 800 else 'Atkinson.ttf'), size)
    face.set_variation_by_axes([weight])
    return face


def ink(image):
    bounds = ImageOps.invert(image).getbbox()
    if not bounds:
        raise ValueError('Empty artwork or label')
    return image.crop(bounds)


def label(text, size, weight):
    face = font(size, weight)
    x, y, right, bottom = face.getbbox(text)
    image = Image.new('L', (right-x+4, bottom-y+4), 255)
    ImageDraw.Draw(image).text((2-x, 2-y), text, fill=0, font=face)
    return ink(image)


def fit(text, width, height, maximum, weight):
    for size in range(maximum, 12, -1):
        image = label(text, size, weight)
        # At the minimum size, long headwords can use the remaining side margins.
        limit = 132 if size == 13 and weight == 1000 else width
        if image.width <= limit and image.height <= height:
            return image
    raise ValueError(f'Label does not fit: {text}')


def paragraph(text, target, swedish):
    # A vertical bar separates the parts of a split phrase, such as "står|ut".
    spans, position = [], 0
    for part in target.split('|'):
        match = re.compile(r'(?<!\w)' + re.escape(part) + r'(?!\w)', re.IGNORECASE).search(text, position)
        if not part.strip() or not match:
            raise ValueError(f'Highlight {target!r} is not a whole word or phrase in {text!r}')
        spans.append(match.span())
        position = match.end()
    tokens = list(re.finditer(r'\S+', text))
    words = [token.group() for token in tokens]
    normal = 520 if swedish else 420
    weights = [800 if any(m.start() < end and m.end() > start for start, end in spans) else normal
               for m in tokens]
    for size in range(19 if swedish else 17, 12, -1):
        faces = [font(size, weight) for weight in weights]
        lengths = [face.getlength(word) for word, face in zip(words, faces)]
        space = font(size, 450).getlength(' ')
        for count in range(1, 4):
            if count == 3 and size > 15:
                continue
            options = []
            for cuts in combinations(range(1, len(words)), count-1):
                runs = list(zip((0,) + cuts, cuts + (len(words),)))
                widths = [sum(lengths[a:b]) + (b-a-1)*space for a, b in runs]
                if max(widths) > 188:
                    continue
                # Balance lines without splitting the highlighted phrase if possible.
                score = max(widths) - min(widths) + sum(36 for j in cuts if weights[j] == weights[j-1] == 800)
                options.append((score, runs, widths))
            if not options:
                continue
            _, runs, widths = min(options)
            image = Image.new('L', (200, 100), 255)
            pen = ImageDraw.Draw(image)
            for line, ((a, b), width) in enumerate(zip(runs, widths)):
                x = (200-width)/2
                for j in range(a, b):
                    pen.text((round(x), 22+line*(size+2)), words[j], font=faces[j], fill=0, anchor='ls')
                    x += lengths[j] + space
            image = ink(image)
            if image.height <= 49:
                return image
    raise ValueError(f'Example does not fit: {text}')


def center(panel, image, x, y):
    left, top = round(x-image.width/2), round(y-image.height/2)
    if left < 0 or top < 0 or left+image.width > panel.width or top+image.height > panel.height:
        raise ValueError('Content outside the study area')
    panel.paste(image, (left, top))


def render(row, icon):
    validate_level(row)
    if icon.mode != '1' or icon.size != ICON or icon.getextrema() != (0, 255):
        raise ValueError('Expected a nonblank 56x42 monochrome drawing')
    panel = Image.new('L', (200, 176), 255)
    panel.paste(icon, (4, 2))
    center(panel, label(row['display_level'], 16, 800), 32, 54)
    word = row['word']
    title = fit(word[0].upper() + word[1:], 125, 32, 34, 1000)
    gloss = fit(row['gloss'], 130, 20, 19, 650)
    top = (65-title.height-gloss.height-6)//2
    center(panel, title, 130, top+title.height/2)
    center(panel, gloss, 130, top+title.height+6+gloss.height/2)
    center(panel, paragraph(row['swedish'], row['highlight_sv'], True), 100, 91)
    center(panel, paragraph(row['english'], row['highlight_en'], False), 100, 145)
    return panel.point(lambda p: 255 if p >= 143 else 0, '1').tobytes()
