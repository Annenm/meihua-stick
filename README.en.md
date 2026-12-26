# MEIHUA STICK firmware (CH592F)

[中文](README.md)

A fortune stick made of a single red PCB. Shake it and it casts a hexagram with Meihua Yishu (Plum Blossom Numerology): the 8×16 LED matrix shows the hexagram, its inner and changed forms, and then the fortune grade. Tap it with a phone to open the result page.

- Cast online: https://annenm.github.io/meihua-stick/cast.html
- Result page and clock setting: https://annenm.github.io/meihua-stick/
- Current version: firmware 0.2, PCB in production

## First flash (before soldering the battery)

1. Without a battery, hold the button and plug in USB. The chip starts its built-in bootloader.
2. In WCHISPStudio choose CH592 and load `meihua_full.hex`.
3. Open the web page in Chrome or Edge on a computer and press Connect. Run the self-test and the LED test under "Check and update".
4. Test the update: unplug USB halfway through one, plug it in again and check that the update can be repeated.
5. Solder the battery, then set the clock. The clock must be set again whenever power is lost.

To update later, hold the button and plug in USB. Release the button when an up arrow appears, then load `app/build/meihua_app.bin` with WCHMcuIAP while it blinks.

## Use

| Action | Result |
| --- | --- |
| Pick up | A dim plum blossom. Sleeps after 8 s without a shake |
| Shake | Casts from random numbers and the lunar date and hour, about 13 s. Waits 5 s before sleeping, so you can shake again right away |
| Short press | Casts from time only. While something is shown, turns it off |
| Hold for 1 s | Replays the last cast |
| Tap with a phone | Opens the result page and replays the last cast |
| Plug in USB | Shows the battery for 10 s. The button works while plugged in, shaking is for battery use |

Below 3.55 V a battery icon blinks after a cast. Below 3.35 V the LEDs stay off, and casts and links keep working.

Easter eggs:

- Draw 下下 (lowest) and turn the stick upside down in your hand: it reads 上上 (supreme). Works on battery power.
- Shake three times within a minute and a face with closed eyes shakes its head first, after the I Ching: "ask again and again, and there is no answer".
- The first cast on Chinese New Year's Day starts with fireworks, once the clock is set.
- Petals fall while the stick waits for a shake.

## NFC link

Every cast writes a new link. The whole result is after the `#`, so it is never sent to the web server, for example `#k=542&t=8.1.1.5&r=3.13.5`. The page is Chinese on Chinese phones and English everywhere else.

## Random numbers

A shake uses hardware noise. Before each cast the stick takes 1024 fresh ADC readings (512 from the chip's internal temperature sensor, 512 from the battery divider, about 10 ms). They are mixed with the noise in the accelerometer's lowest bits and the arrival times of its data, and three uniform numbers from 0 to 239 are drawn.

To see how noisy the ADC is, send `R` from a serial terminal. For each source it returns the minimum, the maximum and the count of the most common value (top) over 4096 readings; the entropy per reading is about −log2(top/n) bits.

## Folders

- `core/`: lunar calendar, casting, random numbers, shake detection, animation, NFC data. No hardware code
- `app/`: drivers and main program. Values to tune are in `app/src/params.h`
- `iap/`: USB update bootloader, 0x0000–0x0FFF. The app's valid mark is written only after a complete update, so an interrupted one can be repeated
- `docs/`: the web pages, published with GitHub Pages. `index.html` shows a result and sets the clock, `cast.html` casts online without a stick (shake the phone or press the button), `yi-zh.js` and `yi-en.js` hold the I Ching text (English: James Legge, 1882, public domain)
- `tests/`: `sh run.sh` runs every PC test (gcc, node, Python with ephem and lunardate)
- `build.ps1`: builds both programs into `meihua_full.hex` (needs MounRiver Studio)

## Tuning on the board

| Item | Parameter |
| --- | --- |
| LED brightness | `LED_GCC` |
| Shake strength | `SHAKE_THS_MG` |
| Pick-up sensitivity | `WAKE_THS_MIN` |
| 32.768 kHz clock rate | `LSE_CAP` |
| Battery voltage reading | `BAT_CAL` |

VSW is wired straight to VDCID on this board, so the internal DC-DC converter stays off. The USB ID 1209:0001 is the pid.codes test ID; use your own for production.

## Contributors

- [Annenm](https://github.com/Annenm): idea, hardware design, PCB routing, interaction and look
- Claude Opus (Anthropic): schematic, first PCB placement, firmware, web pages and tests
- GPT Astra (OpenAI Codex): code review of firmware 0.2 and the web pages

## Third-party code

`sdk/` and `iap/` use WCH's CH592 peripheral library and USB IAP example. They are copyright WCH and, as their file headers state, for use with WCH microcontrollers.
