# QBiT-K10

> [!CAUTION]
> ## 🚧🛑 Testing in progress: do not install 🛑🚧
> ⛔ This firmware is not recommended for installation by anyone. 🧪 It is unfinished and barely tested.
> 👉 Wait for a final F4HWN firmware for the K10 Pro ⏳ or for our stable release `v1.0.0<F7` ✅

Firmware for the Quansheng UV-K10 Pro, a fork of
[F4HWN](https://github.com/armel/uv-k1-k5v3-firmware-custom) v7.0.0 based on the
[K10 Pro port by f0c](https://github.com/f0c/uv-k10-pro-firmware-custom) 1.1.0 (`2e5a9629`).

Version `v0.4.0<F7` (PreStable).

## Hardware

| Part | Value |
|---|---|
| MCU | PY32F071, Cortex-M0+, 128 KiB flash, 16 KiB SRAM |
| Radio | BK4829; BK1080; Si4732 on some variants |
| External flash | 4 MiB SPI (from board photos); the firmware stays in the lower 2 MiB |
| Bootloader | `0x08000000`, 8 KiB, never written; tested with version 8.02.05 |
| Application | `0x08002000`, 120 KiB |
| Calibration | external flash `0x020000`, read only |
| Settings of this firmware | external flash from `0x0C0000` |

The power switch does not cut the supply; the firmware has to watch PB7.

<p align="center">
  <img src=".github/assets/uv-k10-pro.jpg" width="360" alt="Quansheng UV-K10 Pro">
  <br>
  <sub>Manufacturer's product image © Quansheng, showing the stock firmware. Not covered by this project's license.</sub>
</p>

## Changes to the port

- `K10Test` preset: transmit lock at the BK4829 register write.
- Squelch uses the factory calibration of the radio unchanged.
- Menu categories as eight icons with the name in the bottom bar. The categories Power,
  Timers and DTMF are gone, their settings remain under All.
- RGB colours for display, receive and transmit (menu Display: `ColDsp`, `ColRX`, `ColTX`),
  driven by timer PWM. Defaults: display 100/100/55, transmit 100/60/50, receive green.
- A/B view: channel number beside the marker, RSSI below it, a dark bar per VFO; memory
  channels show name and frequency stacked.
- System information as tabbed pages; animated icon menu.
- Small font: [Spleen](https://github.com/fcambus/spleen) 5x8.
- Read-only flash backup and a flasher with image checks (`tools/`).

## Build

Requires Docker.

```sh
./compile-firmware.sh K10Test                        # receive only
python3 tools/k10flash/check_image.py build/K10Test
```

The `K10` preset can transmit. Released binaries are receive only.

## Backup before flashing

Radio switched on with stock firmware, connected over USB-C (macOS or Linux):

```sh
python3 tools/k10backup/k10_backup.py --port /dev/cu.usbmodem...
```

This covers `0x000000-0x1FEFFF`. Keep the stock firmware file as well.

## Flashing

Switch the radio on while holding PTT to enter the bootloader, then write the `.bin` over
USB-C. Stock restore and a test build have been flashed with
[f0c's web flasher](https://f0c.github.io/uv-k10-pro-flasher/) and with `tools/k10flash`:

```sh
python3 tools/k10flash/flash_k10.py build/K10Test/QBiT-K10-test.bin
```

If the radio ignores the power switch: remove battery and USB for 30 s, set the switch to on,
hold PTT, insert the battery and connect USB.

## Radio and apps

The `K10Test` preset (the released and the transmit build) has one built-in radio screen and no
app loader, so flashing the firmware is the whole installation. Both radio actions can be put
on the side keys (menu `F1Shrt`, `F1Long`, `F2Shrt`, ...).

| Key | Broadcast FM | Shortwave (Si4732 variant) |
|---|---|---|
| `0` on the main screen | opens the radio as last used | |
| `F` `0` or hold `0` | switch to shortwave | switch to FM |
| side keys | `FM RADIO` action | `SW RADIO` action |
| BAND | FM band range | AM, LSB, USB, CW |
| V/M | VFO / memory | next broadcast or amateur band |
| A/B | - | bandwidth |
| `<` `>` | tune | tune by the step |
| `*` | scan | step size |
| digits, including `0` | frequency / channel | frequency in kHz, then MENU or `#` |
| EXIT | leave the radio | leave the radio |

The full `K10` preset keeps the overlay app loader instead. Its apps live in the external flash:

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
| Colour settings, icon menu, new screens | not yet confirmed |
| Broadcast FM (built into the `K10Test` preset) | plays |
| Shortwave screen, live view, app installer | not tested |
| Knobs, receive audio, power switch | open |
| Transmit, overlay apps, APRS, Bluetooth, GNSS | not tested |

## Transmitting

You are responsible for every transmission and must follow your local rules. With F Lock
`DEFAULT` the K10 port transmits on 144-148 MHz and 430-440 MHz only. Widening this is not
advised: the transmitter is not calibrated for other bands.

## License

[Apache License 2.0](LICENSE); attribution in [NOTICE](NOTICE). `tools/m5stack/` is
GPL-3.0. Not affiliated with or endorsed by Quansheng.

---

The **F7** in the version number stands for the author's name and the version of the
build this fork started from: F4HWN v7.0.0.
