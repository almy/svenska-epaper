# Svenska e-paper

An illustrated Swedish vocabulary trainer for the Waveshare ESP32-S3-ePaper-1.54 V2.
The V2 firmware reads a replaceable microSD deck. The full pack contains
the 3,000 B1+ dictionary entries and 50 distinct pilot cards.
The original 50-card USB preview remains a separate, temporary option.

## Build from source

Firmware images, SD decks and preview binaries are generated locally.
From the repository root on macOS, set up Python 3 first:

    python3 -m venv firmware/.venv
    firmware/.venv/bin/python -m pip install -r firmware/requirements.txt

To build the 3,050-card deck, run `firmware/.venv/bin/python firmware/deck.py`.
The vocabulary and illustrations are included; no dictionary rebuild is needed.
For the firmware toolchain, see [Build without installing](#build-without-installing).

## Upgrade an existing 60-card V2

**Keep the original microSD and use the application only. Never flash
`svenska-v2.bin` at `0x0` on a paired device.** The firmware and the deck
are now separate. Build both with the Python environment above:

    firmware/.venv/bin/python firmware/build.py
    firmware/.venv/bin/python firmware/deck.py

1. Power off before removing the card. With a card reader, copy only
   `firmware/build/sd/svenska/deck.sv1` into the existing `svenska`
   directory on the FAT32 card. **Do not replace the folder, format the
   card, or delete the other files.** Eject it and reinsert it in the V2.
2. On the V2 running the original 60-card layout (`d2c6815` in this
   repository, called `cb09f75` in the migration code), enter download mode
   by holding BOOT while connecting USB, then release it. Confirm the
   device and substitute its actual port. The one-time update writes the
   application at `0x10000`, leaving the bootloader, partitions and NVS intact:

       ~/Library/Arduino15/packages/esp32/tools/esptool_py/5.1.0/esptool --chip esp32s3 --port /dev/cu.usbmodem101 write-flash 0x10000 firmware/build/out/svenska.ino.bin

3. Power-cycle with BOOT released. The board imports `study60` without
   deleting it. On USB, wait through the pairing window without re-pairing.
   The cold-start log should report `SV1 DISPLAY OK: SD, index … of 3050 cards`.

The original `07d478bd.bin` still works until the first successful switch
to `deck.sv1`. A missing or damaged new deck shows an error instead of
reinstalling old words or resetting progress. Restore the file with a
reader. Neither firmware image belongs on the SD card.

### Change words without reflashing

Run only the deck builder and repeat **step 1** above. The default order
is the 60 existing illustrations, 90 more bilingual study cards, then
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

`deck.sv1` contains an SVD1 header, count, index CRC32, (word ID, frame
CRC32) pairs and 4,400-byte frames. The firmware checks the index and reads
only the selected frame. Word IDs use CRC32 of the NFC-normalized, case-folded
UTF-8 headword with whitespace collapsed. Reordering and replacing artwork
keep reviews; changing the headword creates a new word. Up to 8,192 cards
and 8,192 distinct seen words (including removed ones) are supported.
The board alternates `review0.bin` and `review1.bin` on SD, verifying writes
before switching the active slot in NVS. Keep these files together with
`wifi0.bin`/`wifi1.bin` when moving to a replacement card. Do not share them.

## Installable firmware — V2 only

`firmware/svenska-v2.bin` is a **first-install** image for the ESP32-S3-PICO-1
N8R8 (8 MB flash, 8 MB PSRAM), not the V1. It includes the bootloader,
partition table and application. Prepare the microSD deck as above before
first power-on. Building the image does not change the device.

**Installing at offset `0x0` replaces the factory firmware and clears NVS,
including pairing and progress.** Back up the existing device first if you
want to restore it. Do not use this image to update an already paired
device. The application alone is built as `firmware/build/out/svenska.ino.bin`;
it is not a first-install image. Do not put either binary on the SD card.

Only after deciding to replace the installed software, connect just the
intended V2, verify the port, enter download mode (hold BOOT while
powering on, then release it) and run from this repository on the Mac:

    ~/Library/Arduino15/packages/esp32/tools/esptool_py/5.1.0/esptool --chip esp32s3 --port /dev/cu.usbmodem101 write-flash 0x0 firmware/svenska-v2.bin

Power-cycle normally with BOOT released for Wi-Fi setup.

* Tap **BOOT** to mark known and advance. Hold for two seconds to mark
  difficult and keep the current word. Wait for a refresh to finish
  before pressing again. Progress, including the bookmark, survives a
  restart with the same SD card. Hold **PWR** for two seconds when asleep
  to release the battery latch; USB can still supply power.
* At 06:00 Stockholm time, advance once using the 3/7/14/30-day review
  schedule. A difficult card is eligible sooner, after an intervening
  card if possible. The PCF85063 keeps UTC time; the alarm follows Swedish
  daylight saving with an ESP32 wake timer as backup. Without a valid
  clock the initial fallback is 24 hours of continuous power.
* On pairing and each new study day the board attempts Wi-Fi, network
  time sync and one certificate-verified HTTPS download from
  [Open-Meteo](https://open-meteo.com/) for Stockholm. The bottom row is
  08:00, 14:00, 20:00 (°C). Button presses reuse the day's forecast.
  A failed update shows a status rather than sample data. The radio
  shuts down before the board sleeps. Weather data by Open-Meteo,
  [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/); the free
  endpoint is for [noncommercial use](https://open-meteo.com/en/terms).

### Set up Wi-Fi on the Mac

After installation, start with the device powered off, **not** in the ROM
download mode. Use a trusted USB data cable. Run from the repository root:

    firmware/.venv/bin/python firmware/provision.py /dev/cu.usbmodem101

Use the actual USB port, which can change. Enter the 2.4 GHz network name
and WPA2/WPA3 passphrase (8–63 printable ASCII characters) in Terminal.
The password prompt does not echo. Connect the board when prompted,
without holding BOOT. The setup window is the first 20 seconds of a USB
cold start, not a button wake from deep sleep. A saved-settings message
confirms storage, not Wi-Fi connectivity. To change networks, rerun the
last command on a fresh power-on. Deck updates do not require pairing.

The Mac generates a fresh 256-bit key and encrypts the name, passphrase
and setup time with AES-GCM. The USB transfer carries **both** the key
and encrypted record, so use a trusted Mac and cable. The device writes
only the nonce, ciphertext and authentication tag to `wifi0.bin` or
`wifi1.bin` in `/svenska/`. It verifies readback before switching the NVS
key and active file. The driver uses RAM-only Wi-Fi storage and this
partition table has no flash crash dump. No credentials are read at build
time; no password or device key belongs in the repository.

This protects a separately lost SD card, not a captured device: the key
is in **unencrypted** NVS, and someone with both flash and card contents
could recover the password. No eFuses are programmed. Protect device
backups as secrets. A bad authentication tag stops Wi-Fi; pair again over
USB. The original preview cannot accept pairing.

### Build without installing

Requires Arduino CLI (or the copy bundled with Arduino IDE on macOS),
Arduino ESP32 3.3.7 and ArduinoJson 7.4.2. With the Python environment
above, run `firmware/.venv/bin/python firmware/build.py`. It builds the
application and `firmware/svenska-v2.bin` independently of the vocabulary.
`firmware/deck.py` packages the artwork and dictionary separately. The study
art is a locally drawn snapshot; see the dictionary credits below for
the noncommercial B1+ selection. Board reference:
[Waveshare V2](https://docs.waveshare.com/ESP32-S3-ePaper-1.54).

Focused host checks (set the ArduinoJson include path to your installation):

    mkdir -p firmware/build
    clang++ -std=c++17 -I. -I"$HOME/Documents/Arduino/libraries/ArduinoJson/src" firmware/tests/check.cpp -o firmware/build/check
    firmware/.venv/bin/python firmware/deck.py
    firmware/build/check --deck firmware/build/sd/svenska/deck.sv1
    (cd firmware && .venv/bin/python -m unittest discover -s tests)

## B1+ dictionary for the Mac

Start with [study.csv](dictionary/study.csv). Filter `batch` to 1 or 2 for
50 new entries at a time. Each batch mixes everyday situations, linking
ideas, work and decisions, paperwork and nuances of meaning. Each entry
teaches one sense with an English gloss, short bilingual example, reusable
Swedish pattern and a usage note. For example, *Gäller kortet på tåget?*
teaches validity, not the other meaning of *gälla* ("concern").

[ranked.csv](dictionary/ranked.csv) contains **3,000 distinct entries in
total**, including the 100 study entries. Filter `status` to `candidate`
to see the 2,900 automated suggestions. These need sense and usefulness
review before teaching. Each row links to a specific `sense_key` in the
Kindle catalog. The study examples, notes and glosses are AI-authored,
not independently reviewed by a Swedish teacher. Neither file changes
the illustrated `words.csv` pilot. New study entries can be shown as
text cards before artwork is available.

The `example_sv` and `example_en` columns are a pair. For candidates,
edit [examples.csv](dictionary/examples.csv), keeping the headword and
`sense_key` together. Rebuild the ranking, then repack the SD deck. The
build rejects missing, duplicate, stale or mismatched sense links. Example
coverage is not approval of the underlying sense or its translation.

Candidate example sources (see [credits](dictionary/credits/ATTRIBUTION.md)):

* `lexin-pair`: Lexin Swedish–English examples matched to the catalog's
  Swedish text, then paired by example ID within the same entry.
* `kindle-mt` / `catalog-mt`: examples from the Kindle quality overlay or
  Lexin catalog for that sense, translated locally with
  [Helsinki-NLP OPUS-MT sv-en](https://huggingface.co/Helsinki-NLP/opus-mt-sv-en)
  ([CTranslate2 conversion](https://huggingface.co/gaudi/opus-mt-sv-en-ctranslate2)).
* `adapted` / `new`: AI-revised pairs or newly written examples. These
  include shorter wording for the screen and corrections to literal
  translations. The full set has not had a human language review.

### How selection works

* **B1+ is a target, not a CEFR rating.** Require at least two B1–C1
  document occurrences in SVALex, with mean B1/B2/C1 frequency greater
  than 1.3 times mean A1/A2 frequency. `a1` through `c1` are normalized
  occurrences per million words in learner texts, not sense frequencies.
  The TSV has 15,686 rows; five have empty lemmas. The remaining 15,681
  distinct lemma/tag pairs represent 15,314 spellings.
* Exclude the pilot, match by spelling and part of speech, and use accepted
  verb forms and expression entries from the Kindle catalog. `svalex_form`
  shows the source spelling with spaces instead of underscores, before
  completing *få reda på*, *lägga märke till*, *ta hand om* and *ta hänsyn till*.
  A study row pins its exact sense. For candidates prefer a primary sense,
  then one with an example, among senses with both a Swedish definition and
  English gloss. `sense_count` counts possible catalog matches, including
  ones without English. Examples are joined after selection, so adding a
  sentence never changes a word's score or its selected sense.
* Score up to 35 points for general reach (Kelly SweWaC per million, or
  8 Sidor article counts for expressions), 25 for increased exposure at
  higher levels, 20 for phrases, multiple senses or construction cues, and
  20 for document spread. Missing evidence earns no reach points but stays
  blank, not zero. The score prioritizes review, not difficulty. Keep one
  row per spelling, reserve space for the study entries and sort by score.

### Rebuild the dictionary offline

Run from this repository with Python 3 (standard library only):

    python3 dictionary/build.py ../svensk-ordbok-for-kindle dictionary/sources

The sibling catalog `build/catalog-v4.jsonl` and aggregate
`data/linguistic/expression-frequency.json` were taken from
`svensk-ordbok-for-kindle` at `15ce202212fd1239fb18f7f960e235532249c36c`.
The local, Git-ignored `dictionary/sources/` folder needs
[SVALex_v2.tsv](https://cental.uclouvain.be/cefrlex/static/resources/sv/SVALex_v2.tsv)
and [kelly-lmf.xml](https://svn.spraakbanken.gu.se/sb-arkiv/pub/lmf/kelly/kelly.xml)
(save the latter under the indicated name). The build checks SHA-256
hashes of all four inputs and rewrites only `dictionary/ranked.csv`.
To change a study meaning, update the corresponding sense key, gloss,
example and note together in `study.csv`, then rebuild.

### Dictionary attribution and reuse

The combined B1+ selection and ranking adapt the following sources by
filtering, joining, scoring and adding learner material. Use the combined
data under **[CC BY-NC-SA 4.0](https://creativecommons.org/licenses/by-nc-sa/4.0/)**:
noncommercial use, attribution and share-alike. Retain the source notices
and identify changes when sharing. This does not relicense the upstream
datasets, software, fonts or original pilot.

* Thomas François, Elena Volodina, Ildikó Pilán and Anaïs Tack (2016).
  [SVALex: a CEFR-graded lexical resource for Swedish foreign and second
  language learners](https://cental.uclouvain.be/cefrlex/svalex/download/).
  LREC 2016, Slovenia. SVALex v2, CC BY-NC-SA 4.0.
* Elena Volodina and Sofie Johansson Kokkinakis (2017).
  [Swedish Kelly](https://doi.org/10.23695/6act-rs25), Språkbanken,
  [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/).
  See also [Kilgarriff et al. (2014)](https://doi.org/10.1007/s10579-013-9251-2).
* Ali Myftiu (2026). *Svensk-svensk ordbok*, adapted from Svenska ord,
  LEXIN (Språkbanken, Göteborgs universitet), Svenska ord, fourth edition,
  and Lexin: Svensk-engelskt lexikon (Isof). Includes SALDO, 8 Sidor and
  AI-generated material. [Full credits](dictionary/credits/ATTRIBUTION.md)
  and [CC BY 4.0 data notice](dictionary/credits/LICENSE-DATA).

## Temporary 50-card preview: controls

Leave USB power connected. Wait for the screen to finish flashing before
pressing BOOT. PWR is not a study button. Do not hold BOOT while connecting.

Tap BOOT: mark this card known and advance. Known cards stay out of rotation
for this session. When all 50 are known, "Alla klara!" ends the run.
Hold BOOT for 2 seconds: a little bookmark appears at top left. The same
card stays today. It becomes eligible for earlier review, after another
word when possible. Releasing after a hold does not skip the card.
No press: the card stays until the morning change. The first change is
around 06:00 Stockholm time, then every 24 hours while the preview runs.
Normal review targets are 3, 7, 14 and 30 days. New cards and due reviews
share the rotation. After new cards run out the nearest review can appear
early. These are targets, not guaranteed dates.

The three symbols are sample forecasts (08:00, 14:00, 20:00), not live data.
The preview runs in RAM, without deep sleep, Wi-Fi, flash writes or an SD
card. The picture can remain after power loss but the app and progress do
not. A normal power cycle starts the previously installed firmware.

## Run the temporary preview on this Mac

Open Terminal in the repository and connect only the intended V2
board. The USB port can change after reconnecting. Use the current one.
Generate the preview assets once with the Python environment above, then
start the preview. For later runs, repeat only the second command:

    firmware/.venv/bin/python render.py
    python3 preview.py /dev/cu.usbmodem101

## Edit and render cards

Open `words.csv` as UTF-8. The vertical bar separates lines;
asterisks surround emphasized words within a line. The illustration column
selects an original drawing in art.py. This pilot requires exactly 50 rows.
Render from this directory with Python 3 and Pillow (tested with 12.1.1):

    firmware/.venv/bin/python render.py
    python3 preview.py --build

Then use the USB command above. Rendering regenerates `cards/`, `deck.bin`,
`complete.bin` and the local gallery `Svenska-50.pdf`. Keep the generated
cards and deck in sync with the CSV. The firmware uses this Mac's Arduino ESP32 3.3.7
installation (esp-x32 2511 and esptool 5.1.0). The preview does not install
anything. To check the button and review logic without a board:

    clang -std=c11 -Wall -Werror check.c -o check && ./check

## Pilot sources and credits

The selection and bilingual examples are editorial, not a frequency ranking.
Vocabulary cross-check: Swedish Kelly (https://sprakbanken.se/en/resources/kelly)
and SVALex (https://sprakbanken.se/en/resources/svalex). 46 exact headword
matches across those lists after case and underscore normalization. The
four additional full expressions are höra av sig, ta reda på, se fram emot
and få tag på. These matches do not certify the translations or senses.
Nunito and Atkinson Hyperlegible Next: see the included OFL licenses.
V2 panel timing data (panel.raw) and hardware reference: Waveshare,
https://github.com/waveshareteam/ESP32-S3-ePaper-1.54/tree/main/02_Example/ESP-IDF/V2/07_BATT_PWR_Test/components/epaper_driver_bsp
