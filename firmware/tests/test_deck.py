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


class Deck(unittest.TestCase):
    def test_study_deck_and_full_deck_share_the_illustrations(self):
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

    def test_legacy_custom_csv_can_still_use_text_and_png(self):
        row = dict(word='sen', meaning='late', swedish='Bussen är sen.')
        self.assertEqual(len(deck.frame(row)), deck.FRAME)
        path = next((deck.ROOT / 'cards/pilot').glob('01-*.png'))
        with Image.open(path) as image:
            self.assertEqual(deck.frame(dict(row, image='cards/' + path.name)),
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
                self.assertEqual([p for p in archive.namelist() if not p.startswith('credits/')],
                                 ['svenska/deck.sv1', 'INSTALL.txt', 'dictionary.csv'])
                saved = csv.DictReader(io.StringIO(archive.read('dictionary.csv').decode('utf-8')))
                self.assertEqual(list(saved), cards)
                self.assertIn(b'Feather', archive.read('credits/Lucide-LICENSE.txt'))
                self.assertIn(b'CC BY-NC-SA 4.0', archive.read('credits/B1-plus.md'))
