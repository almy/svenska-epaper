# Cards and decks

| In this folder | What it is |
| --- | --- |
| [motifs.png](motifs.png) | The drawings for all 3,050 cards in the microSD deck |
| [pilot/](pilot/) | The first 50 cards as finished pictures, used by the [USB preview](../preview/README.md) |
| [words.csv](words.csv) | The text of those 50 cards |
| [icons/](icons/) | Three small drawings that [art.py](art.py) uses on those cards |
| [art.py](art.py), [render.py](render.py) | The scripts that draw those 50 cards |
| [examples.png](examples.png) | The picture in the main README |
| [INSTALL.txt](INSTALL.txt) | The instructions packed into the download |

The words, meanings and examples for the other 3,000 cards are in
[dictionary/](../dictionary/README.md).

## Change words without reflashing

If you have the original 60-card trainer, [upgrade it first](../firmware/README.md#upgrade-an-existing-60-card-v2).
After that, updating the vocabulary takes a deck file. The new level-menu
application also uses a matching `levels.bin`; build locally for both
files, since the existing published ZIP predates the menu.

1. [Download the full ZIP](https://github.com/almy/svenska-epaper/releases/download/deck-v3/Svenska-3050-microSD.zip)
   and unzip it, or [build the deck](../README.md#build-the-deck) locally.
2. Turn off the board and put the FAT32 microSD card in a reader. Back up
   `svenska/deck.sv1` and `svenska/levels.bin` (if present) to your computer
   so you can restore them later.
3. Copy `svenska/deck.sv1` from the extracted ZIP (or `firmware/build/sd/svenska/deck.sv1`
   from a local build) to `/svenska/deck.sv1` on the card. Also copy the locally
   built `firmware/build/sd/svenska/levels.bin` to `/svenska/levels.bin`.
   Replace only these two files.
   **Leave the other files alone.** They hold your progress and Wi-Fi pairing.
4. Eject the card, put it back in the board and turn the board on.

Both decks start with 10 study cards, 50 pilot cards and 90 more study
cards. `--study-only` stops there. The full deck adds 2,900 suggestions.
All 3,050 cards have illustrations and [level labels](../dictionary/README.md#reading-the-levels).
The word IDs and order match the previous deck, so your reviews carry over.
The updated application shuffles words within the selected group; file
order no longer determines the next new word.

## Make your own deck

Start with `dictionary.csv` in the ZIP, or export a new CSV from the repository root:

    firmware/.venv/bin/python firmware/deck.py --export my-cards.csv

Keep one row per word in `my-cards.csv` (UTF-8). To make a shorter deck,
delete or reorder rows. Keep `deck_card` with its word: it selects the
drawing. `gloss` is the short meaning on the screen. `highlight_sv` and
`highlight_en` must each match a word or phrase in the corresponding
example. For a split phrase, put `|` between the parts: `står|ut` bolds
both words in *Hon står alltid ut*. The builder redraws the panel from the text every time.

For a plain text card, leave `deck_card` and `image` blank. Fill in
`word`, `meaning` and `swedish`. The `english` translation is optional.
An `image` path overrides the whole card with a monochrome PNG (200×176
or 200×200 pixels) relative to the repository root. Only the top 176
pixels appear because the firmware draws weather in the bottom 24.
Keep `cefr` as A1, A2, B1, B2, C1 or C2 for each word to enable level
groups (estimates are included). If any row has no valid `cefr`, the
builder omits `levels.bin` and warns that the custom deck uses Random.
An old levels file will fail validation rather than misclassify cards.

Save the CSV, then build your deck:

    firmware/.venv/bin/python firmware/deck.py --csv my-cards.csv

If the text won't fit or two words have the same ID, the builder leaves
the previous deck in place. Once the build succeeds, follow steps 2 to 4 above.

## Edit the illustrated cards

The SD deck uses [levels.csv](../dictionary/levels.csv) for the short
meanings, emphasis and levels, and [motifs.png](motifs.png) for the
drawings. Each monochrome tile is 56×42 pixels. Count from 1 at the top
left, going across 25 tiles per row. Edit just the tile for `deck_card`.
To change an example, follow the [dictionary guide](../dictionary/README.md#edit-an-example).

### USB preview

Keep exactly 50 entries in [words.csv](words.csv) (UTF-8).
For example, `*Hinner* vi med|bussen?` emphasizes
*Hinner* and puts *bussen?* on the second line. The `illustration` column
selects a drawing from [art.py](art.py).

To redraw the original USB cards, run:

    firmware/.venv/bin/python cards/render.py

Check `preview/Svenska-50.pdf` for the results. The renderer updates
`cards/pilot/` and the [USB preview](../preview/README.md), not the SD
drawings.
The [B1+ data terms](../dictionary/README.md#dictionary-attribution-and-reuse)
restrict reuse to noncommercial purposes.

## Package the full deck

    firmware/.venv/bin/python firmware/deck.py --release

This writes `firmware/build/Svenska-3050-microSD.zip` with the full deck, `levels.bin`, `dictionary.csv`,
[installation instructions](INSTALL.txt) and credits. It doesn't include
firmware, pairing files or review history.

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

`levels.bin` leaves that deck format unchanged. Its `SVL1` header has
the same 12-byte layout: magic, card count and index CRC32. Each 8-byte
entry contains the word ID and a group number (0 = Beginner,
1 = Intermediate, 2 = Advanced), in matching deck order. The board
checks the size, checksum, every ID and every group. Level choice is
stored separately in NVS; the existing progress blob is unchanged.

## Pilot sources and credits

The pilot uses 50 handpicked words and expressions with bilingual examples.
It doesn't rank them by frequency. After normalizing case and underscores,
46 headwords matched entries in [Swedish Kelly](https://sprakbanken.se/en/resources/kelly)
or [SVALex](https://sprakbanken.se/en/resources/svalex). The other four are
*höra av sig*, *ta reda på*, *se fram emot* and *få tag på*. A spelling
match alone doesn't confirm the meaning or translation.

Font licenses: [Nunito](../fonts/Nunito-OFL.txt) and
[Atkinson Hyperlegible Next](../fonts/Atkinson-OFL.txt).

The SD drawings include original artwork and adaptations of
[Lucide 1.94.0](https://lucide.dev/), including icons derived from Feather.
See the [Lucide and Feather licenses](../dictionary/credits/Lucide-LICENSE.txt).
Others adapt Noto Emoji, Tabler, Phosphor, Material Design Icons and
[Game-icons.net](https://game-icons.net) ([licenses and authors](../dictionary/credits/Icon-LICENSES.txt)).
Claude Opus 5.5 checked the text and drawings on all 3,050 cards and chose
or drew the replacements.
GPT-5.6 Luna and Claude Haiku 4.5 prepared the earlier 200 illustrations. GPT-6.3 Astra
reviewed the artwork, not the accuracy of the translations.
