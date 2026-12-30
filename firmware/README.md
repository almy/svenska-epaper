# Waveshare V2 firmware

For the [Waveshare ESP32-S3-ePaper-1.54 V2](https://docs.waveshare.com/ESP32-S3-ePaper-1.54)
only. **Already running the 60-card trainer?** Follow the
[upgrade steps](#upgrade-an-existing-60-card-v2) instead of the first install.
To change words on a board that already reads `deck.sv1`, just
[replace the deck](../cards/README.md).

## Build without installing

Set up [Python and the deck](../README.md#build-the-deck) first. Install
Arduino CLI (or Arduino IDE on macOS, which bundles it), Arduino ESP32
3.3.7 and ArduinoJson 7.4.2. From the repository root, run:

    firmware/.venv/bin/python firmware/build.py

This builds both images locally without connecting to a board. The deck
is separate. The commands below use the macOS Arduino toolchain.

## First install

`firmware/svenska-v2.bin` is a **first-install** image for the ESP32-S3-PICO-1
N8R8 (8 MB flash, 8 MB PSRAM), not the V1. It includes the bootloader,
partition table and application. Before first power-on, copy
`firmware/build/sd/svenska/deck.sv1` to `/svenska/deck.sv1` on a FAT32
microSD card. Create the `svenska` folder if needed, eject the card and
insert it in the powered-off board.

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

## Upgrade an existing 60-card V2

**Keep the original microSD and use the application only. Never flash
`svenska-v2.bin` at `0x0` on a paired device.** The firmware and the deck
are now separate. [Build both](#build-without-installing) before upgrading.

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

## Daily use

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

## Set up Wi-Fi on the Mac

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

## Host checks

Focused host checks (set the ArduinoJson include path to your installation):

    mkdir -p firmware/build
    clang -std=c11 -Wall -Werror shared/check.c -o firmware/build/check-buttons
    firmware/build/check-buttons
    clang++ -std=c++17 -Ishared -I"$HOME/Documents/Arduino/libraries/ArduinoJson/src" firmware/tests/check.cpp -o firmware/build/check
    firmware/.venv/bin/python firmware/deck.py
    firmware/build/check --deck firmware/build/sd/svenska/deck.sv1
    (cd firmware && .venv/bin/python -m unittest discover -s tests)

## Hardware credits

V2 panel timing data ([panel.raw](../shared/panel.raw)) and hardware reference: Waveshare,
https://github.com/waveshareteam/ESP32-S3-ePaper-1.54/tree/main/02_Example/ESP-IDF/V2/07_BATT_PWR_Test/components/epaper_driver_bsp
