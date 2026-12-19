# Svenska e-paper

An illustrated Swedish vocabulary trainer for the Waveshare ESP32-S3-ePaper-1.54 V2.
The [installable firmware](firmware/svenska-v2.bin) runs 60 cards on battery.
The original 50-card USB preview remains a separate, temporary option.

## Installable firmware — V2 only

`firmware/svenska-v2.bin` is a **first-install** image for the ESP32-S3-PICO-1
N8R8 (8 MB flash, 8 MB PSRAM), not the V1. It includes the bootloader,
partition table and application. On the V2 board the firmware verified all
60 images on the microSD and confirmed the first panel refresh. Live Wi-Fi
and overnight operation still need a paired device. Building or downloading
the image does not change the device.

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

* Insert a FAT32 microSD before power-on. The firmware checks the full
  deck in `/svenska/` on cold start, staging and verifying a fresh copy
  in 512-byte blocks if needed. An unreadable deck is retained as `.bin.bad`;
  an existing backup is never overwritten. The firmware does not format
  cards. On wake it checks the selected card against its embedded copy. If SD
  fails, the embedded deck still works and the footer reports the error.
  The first 10 entries from `dictionary/study.csv` are followed by the
  original 50 illustrated cards. No unreviewed entries are included.
* Tap **BOOT** to mark known and advance. Hold for two seconds to mark
  difficult and keep the current word. Wait for a refresh to finish
  before pressing again. Progress, including the bookmark, survives a
  restart in the ESP32's NVS. Hold **PWR** for two seconds when asleep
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

    python3 -m venv firmware/.venv
    firmware/.venv/bin/python -m pip install -r firmware/requirements.txt
    firmware/.venv/bin/python firmware/provision.py /dev/cu.usbmodem101

Use the actual USB port, which can change. Enter the 2.4 GHz network name
and WPA2/WPA3 passphrase (8–63 printable ASCII characters) in Terminal.
The password prompt does not echo. Connect the board when prompted,
without holding BOOT. The setup window is the first 20 seconds of a USB
cold start, not a button wake from deep sleep. A saved-settings message
confirms storage, not Wi-Fi connectivity. To change networks or replace
the SD card, rerun the last command on a fresh power-on. No rebuild needed.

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
above, run `firmware/.venv/bin/python firmware/build.py`. It joins the
monochrome art in `firmware/study/` and `cards/`, discards the demo
weather strip and builds a new `firmware/svenska-v2.bin`. The new study
art is a locally drawn snapshot; see the dictionary credits below for
the noncommercial B1+ selection. Board reference:
[Waveshare V2](https://docs.waveshare.com/ESP32-S3-ePaper-1.54).

Focused host checks (set the ArduinoJson include path to your installation):

    mkdir -p firmware/build
    clang++ -std=c++17 -I. -I"$HOME/Documents/Arduino/libraries/ArduinoJson/src" firmware/tests/check.cpp -o firmware/build/check
    firmware/build/check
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
the illustrated `words.csv` pilot. New study entries still need artwork
and line fitting before they can be displayed.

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
  ones without English. A blank candidate example means none was available.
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
To restart the temporary preview from card one, without rebuilding artwork:

    python3 preview.py /dev/cu.usbmodem101

## Edit and render cards

Open `words.csv` as UTF-8. The vertical bar separates lines;
asterisks surround emphasized words within a line. The illustration column
selects an original drawing in art.py. This pilot requires exactly 50 rows.
Render from this directory with Python 3 and Pillow (tested with 12.1.1):

    python3 render.py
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
