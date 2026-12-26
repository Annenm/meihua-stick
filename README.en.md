# MEIHUA STICK firmware (CH592F)

[中文](README.md)

A fortune stick made of a single red PCB. Shake it and it casts a hexagram with Meihua Yishu (Plum Blossom Numerology): the 8×16 LED matrix shows the hexagram, its inner and changed forms, and then the fortune grade. Tap it with a phone to open the result page.

Status, version 0.2, 2026-12-26: it builds and passes the tests on a PC. **It has not run on a real board yet.**

## First flash (before soldering the battery)

1. Without a battery, hold the button and plug in USB. The chip starts its built-in bootloader.
2. In WCHISPStudio choose CH592 and load `meihua_full.hex`.
3. Open the web page in Chrome or Edge on a computer and press Connect. Run the self-test and the LED test under "Check and update".
4. Solder the battery, then set the clock. The clock must be set again whenever power is lost.

To update later, hold the button and plug in USB. Release the button when an up arrow appears, then load `app/build/meihua_app.bin` with WCHMcuIAP while it blinks.

**Do these two checks before soldering the battery:**

- Flash only `iap/build/meihua_iap.hex` and leave USB connected for over a minute. WCHMcuIAP should keep finding the stick (the LEDs stay dark, that is normal).
- Unplug USB halfway through an update and plug it in again. The update must still be possible.

## Use

| Action | Result |
| --- | --- |
| Pick up | A dim plum blossom. Sleeps after 8 s without a shake |
| Shake | Casts from random numbers and the lunar date and hour, about 13 s |
| Short press | Casts from time only. While something is shown, turns it off |
| Hold for 1 s | Replays the last cast |
| Tap with a phone | Opens the result page and replays the last cast |
| Plug in USB | Shows the battery for 10 s. Shakes are ignored while plugged in |

Easter eggs (extra pictures only, the result never changes):

- Draw 下下 (lowest) and turn the stick upside down in your hand: it reads 上上 (supreme). Not while USB is plugged in.
- Shake three times within a minute and a face with closed eyes shakes its head first, after the I Ching: "ask again and again, and there is no answer".
- The first cast on Chinese New Year's Day starts with fireworks. The clock must be set.
- Petals fall while the stick waits for a shake.

## NFC link

Every cast writes a new link. The whole result is after the `#`, so it is never sent to the web server, for example `#k=542&t=8.1.1.5&r=3.13.5`. The page is Chinese on Chinese phones and English everywhere else.

## Random numbers

A shake uses hardware noise. Before each cast the stick takes 1024 fresh ADC readings (512 from the chip's internal temperature sensor, 512 from the battery divider, about 10 ms). They are mixed with the noise in the accelerometer's lowest bits and the arrival times of its data, and three uniform numbers from 0 to 239 are drawn.

Whether the ADC is noisy enough has to be measured on a real board: send `R` from a serial terminal. For each source it returns the minimum, the maximum and the count of the most common value (top) over 4096 readings; the entropy per reading is about −log2(top/n) bits. If the self-test shows `rnd` as 0, the ADC readings hardly change; the accelerometer noise is still used.

## Folders

- `core/`: lunar calendar, casting, random numbers, shake detection, animation, NFC data. No hardware code
- `app/`: drivers and main program. Values to tune are in `app/src/params.h`
- `iap/`: USB update bootloader, 0x0000–0x0FFF
- `docs/`: the web pages, published with GitHub Pages. `index.html` shows a result and sets the clock, `cast.html` casts online without a stick (shake the phone or press the button), `yi-zh.js` and `yi-en.js` hold the I Ching text (English: James Legge, 1882, public domain)
- `tests/`: `sh run.sh` runs every PC test (gcc, node, Python with ephem and lunardate)
- `build.ps1`: builds both programs into `meihua_full.hex` (needs MounRiver Studio)

Never enable the internal DC-DC converter: VSW is wired straight to VDCID on this board. The USB ID 1209:0001 is a test ID, for prototypes only.

`sdk/` and `iap/` contain WCH's CH592 peripheral library and USB IAP example. They are copyright WCH and, as their file headers state, for use with WCH microcontrollers.
