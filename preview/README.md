# USB preview

Try 50 illustrated cards in the V2 board's RAM without changing its firmware.
You don't need Wi-Fi or a microSD card. The forecast is an example.

The last image can stay on the screen after power loss, but your progress
won't. The board starts its usual firmware when you turn it back on.

## Run on macOS

Install Arduino ESP32 3.3.7 (esp-x32 2511 and esptool 5.1.0) and run the
first two [Python setup commands](../README.md#build-the-deck). With the
board disconnected, draw the cards and check the build from the repository root:

    firmware/.venv/bin/python cards/render.py
    python3 preview/preview.py --build

Connect only the V2 board without holding BOOT. Substitute its USB port below:

    python3 preview/preview.py /dev/cu.usbmodem101

Repeat the last command to restart. The port can change when you reconnect.

## Controls

Keep USB power connected and wait for the screen to finish flashing before
you press BOOT. PWR doesn't control the cards.

| Action | What happens |
| --- | --- |
| Tap BOOT | The next card appears. You won't see the word you marked as known again this session. |
| Hold BOOT for two seconds | A bookmark appears at the top left. The card stays on screen when you let go and comes back sooner for review. |
| Leave the board alone | The card changes around 06:00 Stockholm time, then every 24 hours. |

The preview usually shows another word before a bookmarked card returns.
It mixes new words with reviews at 3, 7, 14 and 30 days. Reviews can come
early once you run out of new words. Mark all 50 as known and the screen
shows "Alla klara!"

To change an illustration or example, [edit the pilot cards](../cards/README.md#edit-the-illustrated-cards).
