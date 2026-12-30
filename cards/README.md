# Cards and decks

## Change words without reflashing

If you have the original 60-card trainer, [upgrade it first](../firmware/README.md#upgrade-an-existing-60-card-v2).
After that, updating the vocabulary takes one file.

1. [Build the deck](../README.md#build-the-deck). Add `--study-only` if you want 150 cards instead of 3,050.
2. Turn off the board and put the FAT32 microSD card in a reader.
3. Copy `firmware/build/sd/svenska/deck.sv1` to `/svenska/deck.sv1` on the card.
   **Leave the other files alone.** They hold your progress and Wi-Fi pairing.
4. Eject the card, put it back in the board and turn the board on.

Both decks start with 10 [illustrated study cards](study/), 50 [pilot cards](pilot/)
and 90 text cards. The full deck adds 2,900 unreviewed suggestions. Each
card pairs a Swedish sentence with its English translation. Long definitions
may appear in a shorter form on screen.

## Make your own deck

Export the default deck to a new CSV from the repository root:

    firmware/.venv/bin/python firmware/deck.py --export my-cards.csv

Keep one row per word in `my-cards.csv` (UTF-8). For text cards, fill in
`word`, `meaning` and `swedish`. The `english` translation is optional.

**Clear `image` to see your text edits.** A path in this column replaces
the whole card with a monochrome PNG (200×176 or 200×200 pixels). Give
the path relative to the repository root. Only the top 176 pixels appear
because the weather takes the bottom 24.

Save the CSV, then build your deck:

    firmware/.venv/bin/python firmware/deck.py --csv my-cards.csv

If the text won't fit or two words have the same ID, the builder leaves
the previous deck in place. Once the build succeeds, follow steps 2 to 4 above.

## Edit the illustrated cards

Keep exactly 50 entries in [words.csv](words.csv) (UTF-8).
For example, `*Hinner* vi med|bussen?` emphasizes
*Hinner* and puts *bussen?* on the second line. The `illustration` column
selects a drawing from [art.py](art.py).

To redraw the cards and rebuild the SD deck, run:

    firmware/.venv/bin/python cards/render.py
    firmware/.venv/bin/python firmware/deck.py

Check `preview/Svenska-50.pdf` for the results. The renderer updates
`cards/pilot/` and the [USB preview](../preview/README.md). It leaves
the ten illustrations based on [study.csv](../dictionary/study.csv) alone.
The [B1+ data terms](../dictionary/README.md#dictionary-attribution-and-reuse)
restrict reuse to noncommercial purposes.

## Deck format and progress

Reviews follow the word. Reordering cards or changing artwork keeps your
history, but changing the spelling can give a word a new ID. The limits
are 8,192 cards per deck and 8,192 words in review history, including
words you've removed.

If you replace the microSD card, keep `review0.bin` and `review1.bin`
together with `wifi0.bin` and `wifi1.bin`. Don't share these files.
The board alternates between the two review files and reads each write
back before recording the active file in nonvolatile storage (NVS).

To get the word ID, the builder collapses whitespace, folds case, normalizes
the word to NFC and calculates the CRC32 of its UTF-8 bytes.
`deck.sv1` starts with an `SVD1` header, the card count and a CRC32 checksum
for the index. Each index entry pairs a word ID with a frame checksum.
The firmware checks the index and reads only the selected 4,400-byte frame.

## Pilot sources and credits

The pilot uses 50 handpicked words and expressions with bilingual examples.
It doesn't rank them by frequency. After normalizing case and underscores,
46 headwords matched entries in [Swedish Kelly](https://sprakbanken.se/en/resources/kelly)
or [SVALex](https://sprakbanken.se/en/resources/svalex). The other four are
*höra av sig*, *ta reda på*, *se fram emot* and *få tag på*. A spelling
match alone doesn't confirm the meaning or translation.

Font licenses: [Nunito](../fonts/Nunito-OFL.txt) and
[Atkinson Hyperlegible Next](../fonts/Atkinson-OFL.txt).
