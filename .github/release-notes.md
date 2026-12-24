> [!WARNING]
> ## Flash at your own risk
> Back up your radio and keep the stock firmware before you flash it.

**`v1.1.1<F7`.** Quansheng **UV-K10 Pro only**. An update is recommended for everyone who
transmits with `v1.1.0<F7` or older. Report bugs, problems and wishes in the
[Discussions](https://github.com/7qbit/QBiT-K10/discussions) or as an
[issue](https://github.com/7qbit/QBiT-K10/issues).

## Changes since `v1.1.0<F7`

- Transmit power now follows the factory calibration like the stock firmware: PA gain per band
  and correct interpolation between the calibration frequencies. Before, both differed from stock
  on 2 m and 70 cm.
- RSSI and S-meter on the same scale as F4HWN on the K5 / K1

Tested on one radio on 145.525 and 433.535 MHz.

**This build can transmit.** F Lock `DEFAULT` allows 144-148 and 430-440 MHz only. Transmit power
and spectrum have not been measured: use it only with a licence, start with a dummy load and
low power.

Back up the radio and keep the stock firmware before flashing, see the README.
No warranty; Apache-2.0.
