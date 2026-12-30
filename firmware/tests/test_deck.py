import json
from pathlib import Path
from tempfile import TemporaryDirectory
import unittest
from unittest.mock import patch
from zipfile import ZipFile

from PIL import Image

import deck


class Deck(unittest.TestCase):
    def test_study_deck_and_full_deck_share_the_illustrations(self):
        study = list(deck.dictionary(False))
        full = list(deck.dictionary(True))
        self.assertEqual(study, full[:150])
        self.assertEqual(len(full), 3050)
        self.assertEqual([i for i, row in enumerate(full) if row['image']], list(range(260)))

    def test_changed_text_requires_refresh_and_keeps_the_icon(self):
        with TemporaryDirectory() as tmp, patch.object(deck, 'ROOT', Path(tmp)):
            art = Path(tmp) / 'cards/illustrated'
            (art / 'icons').mkdir(parents=True)
            (Path(tmp) / 'fonts').symlink_to(deck.ART.parents[1] / 'fonts', target_is_directory=True)
            for path in ('061.png', 'icons/061.png'):
                (art / path).write_bytes((deck.ART / path).read_bytes())
            item = json.loads((deck.ART / 'motifs.json').read_text(encoding='utf-8'))['61']
            (art / 'motifs.json').write_text(json.dumps({'61': item}), encoding='utf-8')
            row = dict(word=item['word'], meaning='afford', swedish='Har vi råd?', english='Can we afford it?', image='')
            with patch.object(deck, 'ART', art), patch.object(deck, 'vocabulary', return_value=[row]):
                with self.assertRaisesRegex(ValueError, 'Stale illustration'):
                    list(deck.dictionary(True))
                list(deck.dictionary(True, refresh=True))
                card, = deck.dictionary(True)
                frame = Image.frombytes('1', (200, 176), deck.frame(card))
                with Image.open(art / 'icons/061.png') as icon:
                    self.assertEqual(frame.crop((3, 8, 59, 60)).tobytes(), icon.tobytes())

    def test_release_excludes_other_sd_files(self):
        with TemporaryDirectory() as tmp, patch.object(deck, 'BUILD', Path(tmp)):
            folder = Path(tmp) / 'sd/svenska'
            folder.mkdir(parents=True)
            (folder / 'review0.bin').touch()
            (folder / 'wifi1.bin').touch()
            target = folder / 'deck.sv1'
            deck.pack(list(deck.dictionary(False)), target)
            deck.release(target)
            with ZipFile(next(Path(tmp).glob('*.zip'))) as archive:
                self.assertEqual(archive.read('svenska/deck.sv1'), target.read_bytes())
                self.assertEqual([p for p in archive.namelist() if not p.startswith('credits/')],
                                 ['svenska/deck.sv1', 'INSTALL.txt'])
                self.assertIn(b'Feather', archive.read('credits/Lucide-LICENSE.txt'))
                self.assertIn(b'CC BY-NC-SA 4.0', archive.read('credits/B1-plus.md'))
