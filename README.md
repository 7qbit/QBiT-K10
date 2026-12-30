# QBiT-K10

> [!WARNING]
> ## Flash at your own risk
> Back up your radio and keep the stock firmware before you flash it, see
> [Backup before flashing](#backup-before-flashing).

Firmware for the Quansheng UV-K10 Pro, a fork of
[F4HWN](https://github.com/armel/uv-k1-k5v3-firmware-custom) v7.0.0 based on the
[K10 Pro port by f0c](https://github.com/f0c/uv-k10-pro-firmware-custom) 1.1.0 (`2e5a9629`).

Version `v1.5.0<F7`, stable. It has been tested on a real radio.
Releases can transmit, see [Transmitting](#transmitting).

**Help to make it better:** please test it, and report bugs, problems and wishes in the
[Discussions](https://github.com/7qbit/QBiT-K10/discussions) or as an
[issue](https://github.com/7qbit/QBiT-K10/issues).

## Our philosophy

QBiT-K10 is amateur radio firmware: it is made by and for radio amateurs and does what belongs to
a radio. We work on the user interface and experience, using the room that open firmware gives to
customise a handheld. The goal is not to turn the radio into something else just because it has a
processor and a display. That programming got much faster with AI, so that work which used to take
weeks now takes hours, does not mean a handheld radio should become a vacuum cleaner.

We look forward to the opinions of interested radio amateurs in the communities.

### A few lines from the AI

*Written by Claude, the AI that helps to program this firmware.* I can write code quickly, but I do
not hear the band. Whether a signal is readable, whether a key feels right and whether a feature is
worth its flash memory is decided by the people who use the radio. Writing a function fast is not a
reason to build it. And what has not been tried on a real radio, I call untested.

## Rules and law

- We follow the IARU regulations and band plans.
- The laws of your country apply to everyone who uses this software and hardware. Know them and
  follow them. Transmitting needs an amateur radio licence.
- Receiving is not free everywhere either: find out what your country allows before you listen to
  the air band or other services.
- Do not unlock transmitting outside the amateur bands. The radio has no filters for those
  frequencies: much of the energy goes into harmonics and spurious signals, very little reaches the
  wanted frequency, you disturb others and you can damage the radio.

> **Warning** (from the UV-K5 / K6 community, about transmitting out of band): *"Most of the radio's
> TX energy is concentrated into the harmonics and other spurious carriers rather than within the
> fundamental."*

## Hardware

| Part | Value |
|---|---|
| MCU | PY32F071, Cortex-M0+, 128 KiB flash, 16 KiB SRAM |
| Radio | BK4829; BK1080; Si4732 on some variants |
| External flash | 4 MiB SPI; the firmware stays in the lower 2 MiB, the upper 2 MiB read as empty (one radio) |
| Bootloader | `0x08000000`, 8 KiB, never written; tested with version 8.02.05 |
| Application | `0x08002000`, 120 KiB |
| Calibration | external flash `0x020000`, read only |
| Settings of this firmware | external flash from `0x0C0000` |

The power switch does not cut the supply; the firmware has to watch PB7.

<p align="center">
  <img src=".github/assets/screens.jpg" width="820" alt="Six screens of QBiT-K10 on the radio: A/B view with memory channels, A/B view with VFOs, shortwave, menu categories, colour setting, system information">
</p>

<p align="center">
  <img src=".github/assets/uv-k10-pro.jpg" width="360" alt="Quansheng UV-K10 Pro">
  <br>
  <sub>Manufacturer's product image © Quansheng, showing the stock firmware. Not covered by this project's license.</sub>
</p>

## Changelog

### `v1.5.0<F7` (changes since `v1.4.0<F7`)

- Clock: the set-time screen uses the small font, so time and key hint no longer overlap
- Clock: date and time in the menu preview fit beside the menu list
- System information (menu preview): the name on a dark bar, version and voltage in a new
  medium-size font

### `v1.4.0<F7` (changes since `v1.3.0<F7`)

- Scan (VFO and memory): `MENU` stays where the scan is, `EXIT` returns to where it started; a
  smooth `SCAN` marker runs while it searches
- Shortwave: hold `*` to search for stations over all bands. It stays 7 s on a station, the
  arrows go on at once, `MENU` keeps the station and `EXIT` returns
- Shortwave and FM: held arrows keep their pace, the step sets the speed
- Shortwave: `SPD` shows `N`, `F` or `S`; changed settings are saved after 1 s
- New start animation (power-on message mode) and a new voltage screen
- Status bar with slightly lower symbols and a small battery percentage, blinking clock colon,
  `DBM` behind the level, rounded dark boxes
- System information: small tab names, voltage in the menu preview, credits under `ABOUT`
- README: philosophy, rules and law, keeping forks open, thanks

### `v1.3.0<F7` (changes since `v1.2.0<F7`)

- Shortwave: LSB, USB, CW and AM each keep their own bandwidth; CW no longer changes that of SSB
- Shortwave: `BW` is in order of width, right is wider
- Shortwave: V/M always steps AM, LSB, USB, CW, without jumping to the last mode used
- Shortwave: side band filter set to match the SSB bandwidth; the CW tone fits the 0.5 kHz filter
- The level of the last reception stays visible: in the A / B view on the centre line with an
  arrow to its VFO, on the S-meter screen below the needle
- Smaller level and noise numbers in the A / B view and on the S-meter screen

### `v1.2.0<F7` (changes since `v1.1.1<F7`)

- Shortwave: `ATT` on the A/B key: AGC (default) or a fixed gain step 0-37 with the AGC off
- Shortwave: `SPD` sets the AGC release: `NORM`, `FAST`, `SLOW`
- Shortwave: fixed the BFO sign. Fine tuning in SSB and CW ran backwards within each kHz
- Shortwave: `RIT` and `SHIFT` removed, a receive-only radio does not need them

### `v1.1.1<F7` (changes since `v1.1.0<F7`)

- Transmit power now follows the factory calibration like the stock firmware: PA gain per band
  and correct interpolation between the calibration frequencies. Before, both differed from stock
  on 2 m and 70 cm.
- RSSI and S-meter on the same scale as F4HWN on the K5 / K1

### `v1.1.0<F7` (changes since `v0.7.0<F7`)

- Analog S-meter on the single-watch screen, dark bottom bar with `VFO A`, `VFO B`, `M-A`, `M-B`
- Shortwave: seven band tabs (LW, MW, SW, 40m, 20m, 15m, 10m), mode column, `BW` / `STEP` /
  `BFO` / `SHIFT` / `RIT` on the A/B key, reliable frequency entry
- FM radio: frequency range on the BAND key
- Auto power off now really powers off
- Battery shown in percent
- Arrow keys tune in the right direction
- GNSS setting kept over restarts
- Back to the radio after a reception
- System information adjusted

### `v0.7.0<F7`

- Menu `BW` with 14 receive bandwidth steps, radio menu with `BW`, `Power`, `Step`
- New side key defaults, FM and SW keys switch over
- Releases can transmit

## Build

Requires Docker.

```sh
./compile-firmware.sh K10Test
python3 tools/k10flash/check_image.py build/K10Test
```

## Backup before flashing

Radio switched on with stock firmware, connected over USB-C (macOS or Linux):

```sh
python3 tools/k10backup/k10_backup.py --port /dev/cu.usbmodem...
```

This covers `0x000000-0x1FEFFF`. Keep the stock firmware file as well.

With this firmware on the radio (from the build after `v0.7.0<F7`), `--full` reads the whole
chip, `0x000000-0x3FFFFF`. It only reads:

```sh
python3 tools/k10backup/k10_backup.py --port /dev/cu.usbmodem... --full
```

On the one radio read so far (2026-12-13, two identical passes) the upper half
`0x200000-0x3FFFFF` and the sector at `0x1FF000` held only `0xFF`. It is meant for later
extensions; nothing writes there yet. Do not publish your dump, it is specific to your radio.

## Flashing

Switch the radio on while holding PTT to enter the bootloader, then write the `.bin` over
USB-C. Stock restore and a test build have been flashed with
[f0c's web flasher](https://f0c.github.io/uv-k10-pro-flasher/) and with `tools/k10flash`:

```sh
python3 tools/k10flash/flash_k10.py build/K10Test/QBiT-K10-test.bin --allow-tx
```

If the radio ignores the power switch: remove battery and USB for 30 s, set the switch to on,
hold PTT, insert the battery and connect USB.

## Radio and apps

The `K10Test` preset (the released build) has one built-in radio screen and no
app loader, so flashing the firmware is the whole installation. Both radio actions can be put
on the side keys (menu `F1Shrt`, `F1Long`, `F2Shrt`, ...).

**No Multiboot.** F4HWN's Multiboot menu (`MENU` at power-on) is not part of this build. If you
start it from the Multiboot of another firmware, that menu is gone while it runs; to go back,
flash the other firmware again through the bootloader (hold `PTT` at power-on).

| Key | Broadcast FM | Shortwave (Si4732 variant) |
|---|---|---|
| `0` on the main screen | opens the radio as last used | |
| `F` `0` or hold `0` | switch to shortwave | switch to FM |
| side keys | `FM RADIO` / `SW RADIO` open their receiver; while the radio plays, both switch over | shortwave opens in AM |
| BAND | next FM range: 64-108, 87.5-108, 76-108, 76-90, 64-76 MHz | next band tab: LW, MW, SW, 40m, 20m, 15m, 10m |
| V/M | VFO / memory | modulation: AM, LSB, USB, CW |
| A/B | - | setting: BW, STEP, BFO, ATT, SPD; arrows change it, EXIT or 10 s ends it |
| `<` `>` | tune, repeats at the same pace when held | tune by the step, also repeats when held |
| `*` | scan | step size (1 Hz to 9/10 kHz); decimal point while typing; hold to search for a station over all bands (EXIT returns, other keys stay) |
| digits, including `0` | frequency / channel | frequency as shown: MHz, kHz, Hz |
| MENU or `#` | confirm a short entry | confirm a short entry |
| EXIT | cancel the entry / leave the radio | cancel the entry / leave the radio |

Typing shortwave frequencies: eight digits are MHz (2), kHz (3) and Hz (3) and need no
confirmation, for example `14430200`; `00` `531` is 531 kHz. What is typed is also taken over
after 8 seconds without a key. A leading zero is added by itself where only one MHz digit
is possible (`7432150`). Shorter entries are filled with zeros: `7` MENU is 7 MHz, `1` `*` `8`
MENU is 1.8 MHz. Frequencies outside 0.150-30 MHz show `INVALID` and keep the old one. AM tunes
in whole kHz; the 1 Hz steps of LSB, USB and CW are only as accurate as the chip's crystal.

The full `K10` preset keeps Bluetooth and the overlay app loader instead. Its apps live in the
external flash:


```sh
APP_TARGET=k10 ./compile-app.sh siradio
python3 tools/k10flash/install_apps.py --port <serial port> build/Apps-K10/SWRadio.app
```

Without a file the tool only lists the installed apps. Apps do not resume after a power cycle
on the K10, so the flash security registers are never written.

**Live view:** the `K10Test` preset works with [K5Viewer](https://armel.github.io/k5viewer/).

## Test status (one radio, Si4732 variant)

| Area | State |
|---|---|
| Stock backup and restore, flashing, start-up, keys | tested |
| Squelch | tested |
| VFO and memory mode, `BW` menu, CAPS font | tested |
| Colour settings, icon menu, A/B screen | in use, not fully confirmed |
| Broadcast FM (built into the `K10Test` preset) | plays |
| Live view in K5Viewer | tested; the viewer has no buttons for the new K10 keys |
| Shortwave, typed entry, app installer | not yet confirmed |
| Knobs, receive audio, power switch | open |
| Transmit on 2 m and 70 cm | tested; power matches stock on one radio, harmonics not verified |
| GNSS; APRS, apps and Bluetooth of the `K10` preset | not tested |

## Transmitting

Since `v0.7.0<F7` the released builds can transmit. You need the licence for it, you are
responsible for every transmission and must follow your local rules. Transmit power matched
the stock firmware on one radio; harmonics have not been verified. With F Lock
`DEFAULT` the K10 port transmits on 144-148 MHz and 430-440 MHz only. Widening this is not
advised: the transmitter is not calibrated for other bands.

## Keeping forks open

This repository is a fork of the F4HWN custom firmware, which was a fork of the Egzumer custom
firmware. F4HWN extends the work done for the UV-K5 V1, based on the DP32G030 MCU, and adapts it
to the newer UV-K1 and UV-K5 V3 built around the PY32F071 MCU. It is the result of the joint work
of @muzkr and @armel.

A big thanks to DualTachyon, who paved the way by releasing the very first open-source firmware
for the UV-K5 V1. None of this would have been possible without that initial work!

**A note for developers who intend to fork this project**

This firmware is distributed under the Apache 2.0 License, carrying forward the original
copyright of DualTachyon, whose work laid the foundation for the UV-K5 open-source ecosystem. If
you create a fork or a derived version, we strongly encourage you to keep your work open source.
Keeping your fork open:

- aligns with the intent and spirit of the Apache 2.0 License
- supports the amateur-radio and embedded-development community
- avoids unnecessary fragmentation
- allows others to study, audit and improve the firmware

It is also very much in line with the ham spirit: sharing knowledge, experimenting together and
helping each other, rather than closing things off or claiming them as your own. Maintaining an
open-source fork is the best way to help build a healthy and sustainable ecosystem for everyone.

## Thanks

Many thanks to various people: Muzkr, Mrkusypl, Andrej, Egzumer, OneOfEleven, DualTachyon,
Mikhail, Manuel, @wagner, @Lohtse Shar, @Matoz, @Davide, @Ismo OH2FTG, @d1ced95 and others I
forget.

## License

[Apache License 2.0](LICENSE); attribution in [NOTICE](NOTICE). `tools/m5stack/` is
GPL-3.0. Not affiliated with or endorsed by Quansheng.

---

The **F7** in the version number stands for the author's name and the version of the
build this fork started from: F4HWN v7.0.0.
