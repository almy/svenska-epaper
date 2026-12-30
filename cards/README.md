# Cards and decks

## Change words without reflashing

On a V2 running the current firmware, [build the deck](../README.md#build-the-deck)
and power off the board. Copy **only** `firmware/build/sd/svenska/deck.sv1`
to `/svenska/deck.sv1` on the FAT32 microSD. Keep the rest of the folder
intact: it holds your progress and Wi-Fi pairing. Eject the card before
reinserting it. For the original 60-card firmware, [upgrade first](../firmware/README.md#upgrade-an-existing-60-card-v2).

The default order is 10 [study illustrations](study/), 50 [pilot cards](pilot/),
90 more bilingual study cards, then
2,900 **candidate** entries. Cards without artwork use text. Every card has
a Swedish example and an English translation. Long English
glosses use a shorter alternative. To exclude candidates, use `--study-only`
(150 cards). For a custom list, export once, edit the UTF-8 CSV, then repack:

    firmware/.venv/bin/python firmware/deck.py --export my-cards.csv
    firmware/.venv/bin/python firmware/deck.py --csv my-cards.csv

Use one row per word. `word`, `meaning`, `swedish` and optional `english`
render a text card. A nonempty `image` **replaces** the text with a complete
monochrome 200×176 or 200×200 PNG, relative to the repository root. Clear
the image column to use edited text. The bottom 24 pixels are reserved for
live weather. Oversized text and duplicate IDs stop the build before replacement.

## Edit the illustrated cards

Edit [words.csv](words.csv) as UTF-8. Keep exactly 50 rows. Use `|` for
line breaks and `*word*` for emphasis. Each `illustration` selects a
drawing in [art.py](art.py). From the repository root, run:

    firmware/.venv/bin/python cards/render.py
    firmware/.venv/bin/python firmware/deck.py

The renderer updates `cards/pilot/`, the [USB preview](../preview/README.md)
assets and `preview/Svenska-50.pdf`. The ten study images are separate,
locally drawn snapshots of [study.csv](../dictionary/study.csv). See the
[dictionary credits](../dictionary/README.md#dictionary-attribution-and-reuse)
for the noncommercial B1+ selection.

## Deck format and progress

`deck.sv1` contains an SVD1 header, count, index CRC32, (word ID, frame
CRC32) pairs and 4,400-byte frames. The firmware checks the index and reads
only the selected frame. Word IDs use CRC32 of the NFC-normalized, case-folded
UTF-8 headword with whitespace collapsed. Reordering and replacing artwork
keep reviews; changing the headword creates a new word. Up to 8,192 cards
and 8,192 distinct seen words (including removed ones) are supported.
The board alternates `review0.bin` and `review1.bin` on SD, verifying writes
before switching the active slot in NVS. Keep these files together with
`wifi0.bin`/`wifi1.bin` when moving to a replacement card. Do not share them.

## Pilot sources and credits

The selection and bilingual examples are editorial, not a frequency ranking.
Vocabulary cross-check: Swedish Kelly (https://sprakbanken.se/en/resources/kelly)
and SVALex (https://sprakbanken.se/en/resources/svalex). 46 exact headword
matches across those lists after case and underscore normalization. The
four additional full expressions are höra av sig, ta reda på, se fram emot
and få tag på. These matches do not certify the translations or senses.
Font licenses: [Nunito](../fonts/Nunito-OFL.txt) and
[Atkinson Hyperlegible Next](../fonts/Atkinson-OFL.txt).
