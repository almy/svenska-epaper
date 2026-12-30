# Svenska e-paper

Learn Swedish one word at a time on a [Waveshare ESP32-S3-ePaper-1.54 V2](https://docs.waveshare.com/ESP32-S3-ePaper-1.54).
Each card pairs a Swedish example with an English translation. Tap **BOOT**
to mark a word known, or hold for **2 seconds** to review it sooner.
The next card appears at 06:00 Stockholm time.

![Hinna: Will we catch the bus?](cards/pilot/01-Hinna.png) ![Trots: We’re cycling despite the rain.](cards/pilot/08-Trots.png) ![Orka: Do you have the energy to walk home?](cards/pilot/05-Orka.png)

[Browse all 50 preview cards](cards/pilot/) · The weather shown here is sample data.

## Choose how to start

This build uses a [502535 rechargeable LiPo battery](https://www.amazon.se/dp/B0CW9SG4QK)
and a FAT32 microSD card. The USB preview needs neither.

| Goal | Guide |
| --- | --- |
| Try 50 illustrated cards over USB without flashing | [RAM preview](preview/README.md) |
| Run on battery and save progress | [First install and Wi-Fi](firmware/README.md) |
| Keep progress on an existing 60-card board | [Upgrade the application only](firmware/README.md#upgrade-an-existing-60-card-v2) |
| Add your own words or artwork without reflashing | [Edit the deck](cards/README.md) |

**V2 only.** The first-install image erases pairing and progress. Never use it to upgrade a paired board.

## Build the deck

From the repository root on macOS, run:

```sh
python3 -m venv firmware/.venv
firmware/.venv/bin/python -m pip install -r firmware/requirements.txt
firmware/.venv/bin/python firmware/deck.py
```

This creates `firmware/build/sd/svenska/deck.sv1` with **3,050 cards** (60 illustrated).
Add `--study-only` for 150 cards without the 2,900 unreviewed candidates.

The [B1+ vocabulary](dictionary/README.md) is licensed under
[CC BY-NC-SA 4.0](https://creativecommons.org/licenses/by-nc-sa/4.0/).
See [data attribution](dictionary/README.md#dictionary-attribution-and-reuse)
and [illustration and font credits](cards/README.md#pilot-sources-and-credits).
