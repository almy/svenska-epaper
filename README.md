# Svenska 50

An illustrated Swedish vocabulary trainer for the Waveshare ESP32-S3-ePaper-1.54 V2.
The repository includes 50 native 200 × 200 cards, their editable dictionary,
the Mac renderer and a temporary USB preview.

## Controls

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

## Run on this Mac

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
installation (esp-x32 2511 and esptool 5.1.0). No install/flash command is
included. To check the button and review logic without a board:

    clang -std=c11 -Wall -Werror check.c -o check && ./check

## Sources and credits

The selection and bilingual examples are editorial, not a frequency ranking.
Vocabulary cross-check: Swedish Kelly (https://sprakbanken.se/en/resources/kelly)
and SVALex (https://sprakbanken.se/en/resources/svalex). 46 exact headword
matches across those lists after case and underscore normalization. The
four additional full expressions are höra av sig, ta reda på, se fram emot
and få tag på. These matches do not certify the translations or senses.
Nunito and Atkinson Hyperlegible Next: see the included OFL licenses.
V2 panel timing data (panel.raw) and hardware reference: Waveshare,
https://github.com/waveshareteam/ESP32-S3-ePaper-1.54/tree/main/02_Example/ESP-IDF/V2/07_BATT_PWR_Test/components/epaper_driver_bsp
