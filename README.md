# Svenska e-paper

Every morning at 06:00 Stockholm time, a Swedish flashcard appears on your
[Waveshare ESP32-S3-ePaper-1.54 V2](https://docs.waveshare.com/ESP32-S3-ePaper-1.54).
Tap **BOOT** to mark the word as known and move on. Hold for two seconds
to keep it on screen and review it sooner.

![Three illustrated Swedish cards with level labels and sample weather](cards/examples.png)

[**Download all 3,050 illustrated cards and the dictionary (ZIP)**](https://github.com/almy/svenska-epaper/releases/download/deck-v3/Svenska-3050-microSD.zip)

Each card shows a word or phrase, a short English meaning and a bilingual
example. **B2** is a level from Swedish Kelly. **~B2** is an estimate.
These labels describe the word, not the difficulty of the sentence.
The bottom row stays free for live weather.

Already using `deck.sv1`? Turn the board off, back up your deck and copy
**only `svenska/deck.sv1`** from the ZIP to your microSD card. Keep the
rest of the folder intact. [Step-by-step instructions](cards/README.md#change-words-without-reflashing).
The ZIP contains no firmware.

## Getting started

The preview needs only a V2 board and a USB data cable. For daily use,
this build adds a [502535 LiPo battery](https://www.amazon.se/dp/B0CW9SG4QK) and a FAT32 microSD card.

| Task | Guide |
| --- | --- |
| Try the [50 original cards](cards/pilot/) with sample weather, without flashing | [USB preview](preview/README.md) |
| Save progress and run on battery | [First install and Wi-Fi](firmware/README.md) |
| Upgrade the 60-card trainer without losing progress | [Application update](firmware/README.md#upgrade-an-existing-60-card-v2) |
| Change words or artwork | [Edit the deck](cards/README.md) |

**V2 only.** Never upgrade with the first-install image. It erases pairing and progress.

## Build the deck

On macOS, run these from the repository root. Stop after the second command for the USB preview.

```sh
python3 -m venv firmware/.venv
firmware/.venv/bin/python -m pip install -r firmware/requirements.txt
firmware/.venv/bin/python firmware/deck.py
```

The last command builds `firmware/build/sd/svenska/deck.sv1`.
Add `--study-only` for the 100 study entries and 50 pilot cards, all
illustrated. The full deck adds 2,900 suggestions reviewed by AI, not
certified by a Swedish teacher. [Browse the levels](dictionary/levels.csv).

The [B1+ vocabulary](dictionary/README.md) is licensed under
[CC BY-NC-SA 4.0](https://creativecommons.org/licenses/by-nc-sa/4.0/).
See [data attribution](dictionary/README.md#dictionary-attribution-and-reuse)
and [illustration and font credits](cards/README.md#pilot-sources-and-credits).
