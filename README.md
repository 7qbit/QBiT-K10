# QBiT-K10

> [!WARNING]
> ## 🧪 Experimental firmware: flash at your own risk
> It runs on a real UV-K10 Pro and is developed further on that radio. Radio amateurs and
> developers are still testing its functions until the stable release `v1.0.0<F7`.
> Back up your radio and keep the stock firmware before you flash it.

Firmware for the Quansheng UV-K10 Pro, a fork of
[F4HWN](https://github.com/armel/uv-k1-k5v3-firmware-custom) v7.0.0 based on the
[K10 Pro port by f0c](https://github.com/f0c/uv-k10-pro-firmware-custom) 1.1.0 (`2e5a9629`).

Version `v1.1.0<F7` (PreStable). Releases can transmit, see [Transmitting](#transmitting).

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

## Changes to the port

- Squelch uses the factory calibration of the radio unchanged.
- Menu categories as eight icons with the name in the bottom bar. The categories Power,
  Timers and DTMF are gone, their settings remain under All.
- RGB colours for display, receive and transmit (menu Display: `ColDsp`, `ColRX`, `ColTX`),
  driven by timer PWM. Defaults: display 100/100/55, transmit 100/60/50, receive green.
- A/B view: channel number beside the marker, RSSI below it, a dark bar per VFO; memory
  channels show name and frequency stacked.
- System information as tabbed pages; animated icon menu.
- One radio screen for broadcast FM (64-108 MHz) and shortwave, see below.
- `K10Test` preset: no Bluetooth and no overlay app loader.
- Text style: F4HWN's CAPS / Terminus.
- Menu `BW`: 14 receive bandwidth steps in place of `W/N` and `SetNFM`. `W 14k` and `N 9k` are
  the stock filter settings and show as `WIDE` / `NAR`; transmit always uses these two. The kHz
  names are nominal, not measured.
- Menu category Radio: `BW`, `Power`, `Step`; `SysInf` is the last menu item.
- Side keys, set once on the first start: F1 Monitor / Main only, F2 Scan / Spectrum,
  F3 FM radio / SW radio (short / long).
- Time zones show a city name (standard time, no automatic summer time).
- Read-only flash backup and a flasher with image checks (`tools/`).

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
| side keys | `FM RADIO` / `SW RADIO` open their receiver; while the radio plays, both switch over | shortwave opens in AM, the first BAND press returns to the last SSB or CW mode |
| BAND | next FM range: 64-108, 87.5-108, 76-108, 76-90, 64-76 MHz | next band tab: LW, MW, SW, 40m, 20m, 15m, 10m |
| V/M | VFO / memory | modulation: AM, LSB, USB, CW |
| A/B | - | setting: BW, STEP, BFO, SHIFT, RIT; arrows change it, EXIT or 10 s ends it |
| `<` `>` | tune, faster when held | tune by the step, faster when held |
| `*` | scan | step size (1 Hz to 9/10 kHz); decimal point while typing |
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
| Transmit, GNSS; APRS, apps and Bluetooth of the `K10` preset | not tested |

## What `v1.1.0<F7` adds

- Single-watch screen with an analog S-meter and a dark bottom bar (`VFO A`, `VFO B`, `M-A`, `M-B`).
- Shortwave screen: seven band tabs, modulation column, `BW` / `STEP` / `BFO` / `SHIFT` / `RIT`
  on the A/B key, reliable typed entry.
- FM range on the BAND key.
- Auto power off really switches the radio off (switch off and on to wake it).
- Battery in percent; arrow keys tune in the right direction; GNSS setting kept over restarts.
- The radio comes back after a reception that interrupted it.
- Power-on voltage screen with a smaller font.

## Transmitting

Since `v0.7.0<F7` the released builds can transmit. You need the licence for it, you are
responsible for every transmission and must follow your local rules. Transmit power and
spectrum have not been measured. With F Lock
`DEFAULT` the K10 port transmits on 144-148 MHz and 430-440 MHz only. Widening this is not
advised: the transmitter is not calibrated for other bands.

## License

[Apache License 2.0](LICENSE); attribution in [NOTICE](NOTICE). `tools/m5stack/` is
GPL-3.0. Not affiliated with or endorsed by Quansheng.

---

The **F7** in the version number stands for the author's name and the version of the
build this fork started from: F4HWN v7.0.0.
