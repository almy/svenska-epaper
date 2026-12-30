"""Build the Waveshare V2 first-install image. Never connects to a board."""
import hashlib
from pathlib import Path
import shutil
import subprocess

from PIL import Image, ImageDraw, ImageFont

HERE = Path(__file__).resolve().parent
ROOT = HERE.parent
SHARED = ROOT / 'shared'
BUILD = HERE / 'build'
SOURCE = HERE / 'src'
SKETCH = BUILD / 'svenska'
OUT = BUILD / 'out'
TARGET = 'esp32:esp32:esp32s3:FlashSize=8M,PSRAM=opi,FlashMode=qio,PartitionScheme=default_8MB,USBMode=hwcdc,CDCOnBoot=cdc'


def bands(selected):
    """Approved three-groups mockup, with only the highlighted row changed."""
    im = Image.new('L', (200, 200), 255)
    draw = ImageDraw.Draw(im)

    def face(size, weight):
        font = ImageFont.truetype(str(ROOT / 'fonts/Nunito.ttf'), size)
        font.set_variation_by_axes([weight])
        return font

    for k, (name, level) in enumerate([('Beginner', 'A1–A2'), ('Intermediate', 'B1–B2'),
                                       ('Advanced', 'C1–C2'), ('Random', 'A1–C2')]):
        y = 8 + k * 41
        on = k == selected
        draw.rounded_rectangle((8, y, 191, y + 35), 7, fill=0 if on else 255, outline=0, width=2)
        color = 255 if on else 0
        draw.text((18, y + 17), name, font=face(17, 800), fill=color, anchor='lm')
        draw.text((182, y + 18), level, font=face(14, 600), fill=color, anchor='rm')
    draw.line((0, 175, 200, 175), fill=0)
    draw.text((8, 188), 'BOOT next', font=face(14, 700), fill=0, anchor='lm')
    draw.text((192, 188), 'PWR choose', font=face(14, 700), fill=0, anchor='rm')
    return im.point(lambda p: 255 if p >= 140 else 0, '1')


def label(size, lines):
    im = Image.new('1', size, 1)
    draw = ImageDraw.Draw(im)
    for y, text, px in lines:
        face = ImageFont.truetype(str(ROOT / 'fonts/Atkinson.ttf'), px)
        face.set_variation_by_axes([700])
        pos = (size[0] // 2, y)
        a, b, c, d = draw.textbbox(pos, text, font=face, anchor='mm')
        if a < 0 or b < 0 or c > size[0] or d > size[1]:
            raise ValueError(f'Label does not fit: {text}')
        draw.text(pos, text, font=face, anchor='mm', fill=0)
    return im.tobytes()


def symbol(sky):
    im = Image.new('1', (24, 24), 1)
    pen = ImageDraw.Draw(im)
    if sky == 'sun':
        pen.ellipse((6, 6, 17, 17), outline=0, width=2)
        for x, y in [(0, 8), (6, 6), (8, 0), (6, -6), (0, -8), (-6, -6), (-8, 0), (-6, 6)]:
            pen.line((12+x, 12+y, 12+x*1.35, 12+y*1.35), 0, 2)
    elif sky == 'moon':
        pen.ellipse((2, 3, 20, 21), fill=0)
        pen.ellipse((9, 0, 23, 15), fill=1)
        pen.line((18, 4, 18, 10), 0)
        pen.line((15, 7, 21, 7), 0)
    elif sky == 'snow':
        for x, y in [(0, 10), (9, 5), (9, -5)]:
            pen.line((12-x, 12-y, 12+x, 12+y), 0, 2)
            for sign in [-1, 1]:
                pen.ellipse((11+sign*x, 11+sign*y, 13+sign*x, 13+sign*y), 0)
    else:
        for box in [(1, 7, 12, 15), (6, 2, 18, 15), (13, 7, 23, 15)]:
            pen.ellipse(box, fill=0)
        pen.rectangle((6, 10, 18, 15), fill=0)
        if sky == 'rain':
            for x in (6, 13, 20):
                pen.line((x, 17, x-2, 21), 0, 2)
        if sky == 'fog':
            for y in (18, 21):
                pen.line((3, y, 21, y), 0, 2)
        if sky == 'thunder':
            pen.line((14, 15, 10, 18, 15, 18, 11, 22), 0, 2)
    return im.tobytes()


def assets():
    with (SKETCH / 'assets.h').open('w') as out:
        def array(key, data):
            print(f'static const uint8_t {key}[] = {{', file=out)
            for i in range(0, len(data), 32):
                print(','.join(map(str, data[i:i+32])) + ',', file=out)
            print('};', file=out)
        array('finished', label((200, 176), [(74, 'Alla klara!', 35), (117, 'All done!', 22)]))
        array('groupFinished', label((200, 176), [(65, 'Group complete', 23), (105, 'PWR: change level', 18)]))
        array('levelMenus', b''.join(bands(i).tobytes() for i in range(4)))
        array('deckError', label((200, 176), [(65, 'Check microSD', 23), (102, '/svenska/deck.sv1', 17)]))
        array('saveError', label((200, 176), [(65, 'Check progress', 22), (102, 'Keep original SD', 17)]))
        for key, message in [('setupRow', 'Wi-Fi: USB setup'), ('sdRow', 'Check microSD'),
                             ('offlineRow', 'Forecast unavailable'), ('keyRow', 'Wi-Fi: pair again'),
                             ('errorRow', 'Progress not saved')]:
            array(key, label((200, 24), [(11, message, 17)]))
        array('temperatures', b''.join(label((40, 24), [(11, f'{t}°', 18)]) for t in range(-60, 61)))
        array('symbols', b''.join(symbol(s) for s in ('sun', 'moon', 'cloud', 'fog', 'rain', 'snow', 'thunder')))
    panel = (SHARED / 'panel.raw').read_bytes()
    if len(panel) != 159:
        raise ValueError('Invalid V2 panel calibration')
    (SKETCH / 'lut.h').write_text('static const uint8_t lut[] = {' + ','.join(map(str, panel)) + '};\n')


def main():
    cli = shutil.which('arduino-cli') or '/Applications/Arduino IDE.app/Contents/Resources/app/lib/backend/resources/arduino-cli'
    SKETCH.mkdir(parents=True, exist_ok=True)
    for path in [SHARED / 'trainer.h', SHARED / 'menu.h', SHARED / 'panel.h', SOURCE / 'partitions.csv',
                 *SOURCE.glob('*.h'), *SOURCE.glob('*.cpp'), *SOURCE.glob('*.c'), SOURCE / 'svenska.ino']:
        shutil.copyfile(path, SKETCH / path.name)
    assets()
    subprocess.run([cli, 'compile', '--fqbn', TARGET, '--build-path', OUT, SKETCH], check=True)
    merged = (OUT / 'svenska.ino.merged.bin').read_bytes()
    app = (OUT / 'svenska.ino.bin').read_bytes()
    table = (OUT / 'svenska.ino.partitions.bin').read_bytes()
    end = 0x10000 + len(app)
    if (merged[0] != 0xe9 or merged[0x10000:end] != app or len(app) > 0x330000
            or merged[0x8000:0x8000+len(table)] != table or b'coredump' in table
            or merged[0x9000:0xe000] != b'\xff' * 0x5000):
        raise ValueError('Unexpected flash layout; refusing to package')
    image = BUILD / 'svenska-v2.bin'
    image.write_bytes(merged[:end])
    print(image, end, 'bytes, SHA-256:', hashlib.sha256(merged[:end]).hexdigest())


if __name__ == '__main__':
    main()
