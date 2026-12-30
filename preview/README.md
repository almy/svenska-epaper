# USB preview

Try the 50 illustrated pilot cards in RAM without replacing the installed
firmware. No microSD or Wi-Fi is needed. The three weather symbols are
examples, not live data. Power cycling restores the installed firmware
and drops the preview session, even if the image stays on the display.

## Run on macOS

Use the [Python setup](../README.md#build-the-deck) and Arduino ESP32 3.3.7
(esp-x32 2511 and esptool 5.1.0). You can skip building the SD deck.
From the repository root, render the images once and check the build
without connecting to a board:

    firmware/.venv/bin/python cards/render.py
    python3 preview/preview.py --build

Connect just the V2 board, without holding BOOT. Replace the example
USB port with the current one. Repeat this command to restart:

    python3 preview/preview.py /dev/cu.usbmodem101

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

To change the illustrations or examples, see [Edit the illustrated cards](../cards/README.md#edit-the-illustrated-cards).
