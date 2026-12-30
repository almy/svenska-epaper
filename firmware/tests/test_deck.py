import csv
import io
from pathlib import Path
from tempfile import TemporaryDirectory
import unittest
from unittest.mock import patch
from zipfile import ZipFile

from PIL import Image

import deck
import level_card
import build
from zlib import crc32


class Deck(unittest.TestCase):
    def test_level_index_uses_ids_and_cefr_including_estimates(self):
        cards = list(deck.dictionary(True))
        counts = [0, 0, 0]
        with TemporaryDirectory() as tmp:
            path = Path(tmp) / 'levels.bin'
            deck.pack_levels(cards, path)
            data = path.read_bytes()
            magic, count, crc = deck.HEADER.unpack_from(data)
            self.assertEqual((magic, count, crc), (b'SVL1', 3050, crc32(data[12:])))
            for i, row in enumerate(cards):
                key, group = deck.ENTRY.unpack_from(data, 12 + i * 8)
                self.assertEqual((key, group), (deck.word_id(row), 'ABC'.index(row['cefr'][0])))
                counts[group] += 1
            self.assertEqual(counts, [1514, 1104, 432])
            deck.pack_levels([dict(word='custom')], path)
            self.assertFalse(path.exists())

    def test_menu_assets_are_full_one_bit_frames(self):
        frames = [build.bands(i) for i in range(4)]
        self.assertEqual(len({im.tobytes() for im in frames}), 4)
        for selected, image in enumerate(frames):
            self.assertEqual((image.mode, image.size, len(image.tobytes())), ('1', (200, 200), 5000))
            for row in range(4):
                self.assertEqual(image.getpixel((12, 8 + row * 41 + 17)), 0 if row == selected else 255)
            self.assertEqual(image.crop((0, 175, 200, 200)), frames[0].crop((0, 175, 200, 200)))

    def test_study_deck_and_full_deck_share_the_illustrations(self):
        entries = list(deck.rows(deck.ROOT / 'dictionary/study.csv'))
        self.assertEqual(len(entries), 150)
        self.assertEqual(len({row['word'].casefold() for row in entries}), 150)
        study = list(deck.dictionary(False))
        full = list(deck.dictionary(True))
        self.assertEqual(study, full[:150])
        self.assertEqual(len(full), 3050)
        drawings = set()
        for row in full:
            level_card.validate_level(row)
            icon = level_card.drawing(deck.ROOT / 'cards/motifs.png', int(row['deck_card']))
            self.assertEqual(icon.getextrema(), (0, 255), row['word'])
            drawings.add(icon.tobytes())
        self.assertEqual(len(drawings), len(full))

    def test_estimated_level_and_icon_survive_an_example_edit(self):
        row = next(r for r in deck.dictionary(True) if r['cefr_status'] == 'estimate')
        before = Image.frombytes('1', (200, 176), deck.frame(row))
        edited = dict(row, swedish='Bussen är sen igen.', highlight_sv='sen')
        after = Image.frombytes('1', (200, 176), deck.frame(edited))
        self.assertEqual(before.crop((0, 0, 64, 65)), after.crop((0, 0, 64, 65)))
        self.assertNotEqual(before.crop((0, 66, 200, 116)), after.crop((0, 66, 200, 116)))
        with self.assertRaisesRegex(ValueError, 'Inconsistent level'):
            deck.frame(dict(edited, display_level=row['cefr']))
        with self.assertRaisesRegex(ValueError, 'Inconsistent level'):
            deck.frame(dict(edited, cefr='C2', display_level='~C2'))
        with self.assertRaisesRegex(ValueError, 'whole word'):
            deck.frame(dict(edited, swedish='Bussen kommer.'))
        split = Image.frombytes('1', (200, 176), deck.frame(dict(edited, highlight_sv='är|igen')))
        whole = Image.frombytes('1', (200, 176), deck.frame(dict(edited, highlight_sv='är sen igen')))
        self.assertNotEqual(split.tobytes(), after.tobytes())
        self.assertNotEqual(split.tobytes(), whole.tobytes())
        with self.assertRaisesRegex(ValueError, 'whole word'):
            deck.frame(dict(edited, highlight_sv='igen|är'))

    def test_custom_csv_can_use_text_and_png(self):
        row = dict(word='sen', meaning='late', swedish='Bussen är sen.')
        self.assertEqual(len(deck.frame(row)), deck.FRAME)
        with TemporaryDirectory() as tmp:
            path = Path(tmp) / 'card.png'
            image = Image.new('1', (200, 200), 255)
            image.putpixel((10, 10), 0)
            image.save(path)
            self.assertEqual(deck.frame(dict(row, image=str(path))),
                             image.crop((0, 0, 200, 176)).tobytes())

    def test_release_excludes_other_sd_files(self):
        with TemporaryDirectory() as tmp, patch.object(deck, 'BUILD', Path(tmp)):
            folder = Path(tmp) / 'sd/svenska'
            folder.mkdir(parents=True)
            (folder / 'review0.bin').touch()
            (folder / 'wifi1.bin').touch()
            target = folder / 'deck.sv1'
            cards = list(deck.dictionary(False))
            deck.pack(cards, target)
            deck.release(target, cards)
            with ZipFile(next(Path(tmp).glob('*.zip'))) as archive:
                self.assertEqual(archive.read('svenska/deck.sv1'), target.read_bytes())
                self.assertEqual(archive.read('svenska/levels.bin'), (folder / 'levels.bin').read_bytes())
                self.assertEqual([p for p in archive.namelist() if not p.startswith('credits/')],
                                 ['svenska/deck.sv1', 'svenska/levels.bin', 'INSTALL.txt', 'dictionary.csv'])
                saved = csv.DictReader(io.StringIO(archive.read('dictionary.csv').decode('utf-8')))
                self.assertEqual(list(saved), cards)
                self.assertIn(b'Feather', archive.read('credits/Lucide-LICENSE.txt'))
                self.assertIn(b'CC BY-NC-SA 4.0', archive.read('credits/B1-plus.md'))
