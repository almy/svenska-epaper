# Waveshare V2 firmware

This firmware runs only on the [Waveshare ESP32-S3-ePaper-1.54 V2](https://docs.waveshare.com/ESP32-S3-ePaper-1.54)
with an ESP32-S3-PICO-1 N8R8 (8 MB flash, 8 MB PSRAM). Don't use it on a V1.

If your board reads `deck.sv1`, you can [change the words](../cards/README.md)
without flashing it. For the original 60-card trainer, [upgrade the application](#upgrade-an-existing-60-card-v2)
to keep your progress and Wi-Fi pairing.

## Folder layout

| Path | Purpose |
| --- | --- |
| `src/` | Device code, Arduino sketch and flash partition layout |
| `build.py` | Builds the firmware and its display assets without connecting to a board |
| `deck.py`, `level_card.py` | Pack the microSD deck and render its cards |
| `provision.py` | Pair Wi-Fi over USB, only when explicitly run |
| `tests/` | Checks that run on the computer without a board |
| `requirements.txt` | Python tool dependencies |
| `build/` | Generated sketch, binaries, test executables, microSD files and ZIP; ignored by Git |
| `.venv/` | Local Python environment; ignored by Git |

Edit device code in `src/`, not the generated sketch in `build/svenska/`.
Run the commands below from the repository root.

## Build without installing

[Set up Python and build the deck](../README.md#build-the-deck). You'll
also need Arduino ESP32 3.3.7, ArduinoJson 7.4.2 and Arduino CLI. The
macOS Arduino IDE includes a copy of the CLI.

Leave the board disconnected. From the repository root on your Mac, run:

    firmware/.venv/bin/python firmware/build.py

Flash only the image that matches your board:

| Installation | File to flash | Offset |
| --- | --- | --- |
| [First install](#first-install) | `firmware/build/svenska-v2.bin` (bootloader, partition table and application) | `0x0` |
| [Original 60-card trainer](#upgrade-an-existing-60-card-v2) | `firmware/build/out/svenska.ino.bin` (application only) | `0x10000` |

Neither image goes on the microSD card. Replace `/dev/cu.usbmodem101`
in each USB command with your board's port. It can change when you reconnect.

## First install

**Flashing at `0x0` replaces the factory firmware and clears nonvolatile
storage (NVS), including Wi-Fi pairing and progress.** Never use this image
to upgrade a paired board. Back up the board first if you want to restore
its current firmware later.

1. Copy `firmware/build/sd/svenska/deck.sv1` and `levels.bin` to `/svenska/` on a
   FAT32 microSD card. Create the `svenska` folder if needed.
2. Eject the card and insert it with the board off.
3. Hold BOOT while connecting the V2 over USB, then release it to enter
   download mode. Connect only the board you intend to flash.

Check the port, then run:

    ~/Library/Arduino15/packages/esp32/tools/esptool_py/5.1.0/esptool --chip esp32s3 --port /dev/cu.usbmodem101 write-flash 0x0 firmware/build/svenska-v2.bin

Turn the board off. During [Wi-Fi setup](#set-up-wi-fi-on-the-mac),
wait for the script to prompt you before reconnecting.

## Upgrade an existing 60-card V2

These same application-only steps also update a V2 already using `deck.sv1`
to add the level menu. Its existing `studyV2` progress, current word,
bookmarks and Wi-Fi pairing stay intact. The initial choice is Random.

[Build the firmware and deck](#build-without-installing) first.
**Keep the original microSD and flash only the application at `0x10000`.**
This preserves the bootloader, partitions and NVS on the original layout
(`d2c6815` in this repository, `cb09f75` in the migration code).

1. Turn off the board and put its FAT32 microSD card in a reader. Copy
   only `firmware/build/sd/svenska/deck.sv1` and
   `firmware/build/sd/svenska/levels.bin` into the existing `svenska`
   folder. **Don't format the card, replace the folder or delete other files.**
   Eject the card and put it back in the V2.
2. Hold BOOT while connecting the V2 over USB, then release it. Check
   the board and port before running the application update:

       ~/Library/Arduino15/packages/esp32/tools/esptool_py/5.1.0/esptool --chip esp32s3 --port /dev/cu.usbmodem101 write-flash 0x10000 firmware/build/out/svenska.ino.bin

3. Turn the board off and back on with BOOT released. Wait for the USB
   pairing window to close without pairing again. The original trainer imports
   progress from `study60` and keeps that record. A board already using
   `deck.sv1` loads its unchanged `studyV2` record. With the full
   deck, look for `SV1 DISPLAY OK: SD, index … of 3050 cards` in the startup log.

The board can fall back to `07d478bd.bin` only until it first loads
`deck.sv1`. After that, if the deck goes missing or gets damaged, use a
card reader to restore `deck.sv1`. Don't reset your progress.

## Daily use

Tap **BOOT** to mark a word as known and move on. Hold it for two seconds
to bookmark the word. It stays on screen and comes back sooner for review,
usually after another word. Wait for the screen to finish refreshing
before pressing again. Restart with the same microSD card to keep your
progress and bookmark.

Tap **PWR** to open the level menu. Tap **BOOT** to move to the next row
(it wraps), then tap **PWR** to choose and show a card straight away.
The rows are Beginner (A1–A2, 1,514 cards), Intermediate (B1–B2, 1,104),
Advanced (C1–C2, 432), and Random (all 3,050). Estimates count too.
These counts describe the full deck; custom decks may have fewer cards.

The menu closes after 15 seconds without input and keeps your previous
choice and word. Random is the starting choice. Your selection is saved
across sleep and restart, and the 06:00 card follows it. New words are
shuffled within the group, rather than shown in deck order; reviews keep
their due-date priority, with shuffled ties. Reviews and bookmarks from
other groups wait until you choose a group that includes them. Nothing is
deleted. Finishing one group shows “Group complete”, not “All done”.

The menu needs `/svenska/levels.bin` from the same build as the deck.
If it is missing, corrupt, or does not cover every word, the trainer logs
a warning and uses Random. Selecting an empty group also uses Random.
Restore both deck files to enable the groups again; don't reset progress.

To turn off battery power while the board sleeps, hold **PWR** for two
seconds. This also works while the menu is open or refreshing.
A connected USB cable can still power the board.

### When the card changes

The board advances once at 06:00 Stockholm time. It schedules reviews
after 3, 7, 14 and 30 days. The PCF85063 clock keeps UTC, and the alarm
adjusts for Swedish daylight saving time. An ESP32 timer backs up the alarm.
If the clock hasn't been set yet, the first change takes 24 hours of
continuous power.

### Reading the forecast

The bottom row shows Stockholm temperatures in °C at 08:00, 14:00 and
20:00. When you pair the board and at the start of each study day, it
tries to connect to Wi-Fi, sync the clock and fetch the forecast over
HTTPS with certificate verification. Button presses reuse that day's
forecast. If the update fails, the screen shows a status message. The
board turns off the radio before it sleeps.

[Open-Meteo](https://open-meteo.com/) provides the weather data under
[CC BY 4.0](https://creativecommons.org/licenses/by/4.0/). Its free
endpoint is for [noncommercial use](https://open-meteo.com/en/terms).

## Set up Wi-Fi on the Mac

Start with the board off. Use a trusted Mac and USB data cable. The
setup script sends the encryption key and the encrypted settings over
the same cable. From the repository root, run:

    firmware/.venv/bin/python firmware/provision.py /dev/cu.usbmodem101

1. Enter your 2.4 GHz network name and WPA2/WPA3 passphrase (8 to 63
   printable ASCII characters). Terminal hides the passphrase as you type.
2. When the script prompts you, connect the board without holding BOOT.
   Pairing is available for the first 20 seconds of a USB cold start.
   Waking the board with a button or entering download mode won't work.
3. `Encrypted settings saved` confirms the board stored your settings.
   Check the display for the forecast or connection status to see
   whether Wi-Fi worked.

To change networks, turn the board off and repeat these steps. You don't
need to pair again when you update the deck.

### What the board stores

The Mac generates a fresh 256-bit key and encrypts the network name,
passphrase and setup time with AES-GCM. The board writes the nonce,
ciphertext and authentication tag to `/svenska/wifi0.bin` or
`/svenska/wifi1.bin` on the card. It reads the file back to verify it
before switching the active file and key in NVS. If authentication fails,
the board stops Wi-Fi. Pair again over USB.

**The key is in unencrypted NVS on the board.** The card alone doesn't
reveal the password, but someone with both the flash contents and the
card could recover it. Keep backups private. Never commit passwords or
device keys to the repository.

The build doesn't read credentials or program eFuses. The Wi-Fi driver
keeps its settings in RAM, and the partition table has no space for a
flash crash dump.

## Host checks

Run these checks on your Mac without a board. Adjust the ArduinoJson
include path to match your installation:

    mkdir -p firmware/build
    clang -std=c11 -Wall -Werror -Ifirmware/src firmware/tests/check.c -o firmware/build/check-buttons
    firmware/build/check-buttons
    clang++ -std=c++17 -Ifirmware/src -I"$HOME/Documents/Arduino/libraries/ArduinoJson/src" firmware/tests/check.cpp -o firmware/build/check
    firmware/.venv/bin/python firmware/deck.py --study-only
    firmware/build/check --study-deck firmware/build/sd/svenska/deck.sv1
    firmware/.venv/bin/python firmware/deck.py
    firmware/build/check --deck firmware/build/sd/svenska/deck.sv1
    (cd firmware && .venv/bin/python -m unittest discover -s tests)

## Hardware credits

The [V2 panel timing data](src/panel.raw) and hardware reference come
from [Waveshare's V2 driver](https://github.com/waveshareteam/ESP32-S3-ePaper-1.54/tree/main/02_Example/ESP-IDF/V2/07_BATT_PWR_Test/components/epaper_driver_bsp).
