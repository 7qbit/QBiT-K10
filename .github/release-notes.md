> [!WARNING]
> ## Flash at your own risk
> Back up your radio and keep the stock firmware before you flash it.

**`v1.2.0<F7`.** Quansheng **UV-K10 Pro only**. Report bugs, problems and wishes in the
[Discussions](https://github.com/7qbit/QBiT-K10/discussions) or as an
[issue](https://github.com/7qbit/QBiT-K10/issues).

## Changes since `v1.1.1<F7`

- Shortwave: `ATT` on the A/B key: AGC (default) or a fixed gain step 0-37 with the AGC off
- Shortwave: `SPD` sets the AGC release: `NORM`, `FAST`, `SLOW`
- Shortwave: fixed the BFO sign. Fine tuning in SSB and CW ran backwards within each kHz
- Shortwave: `RIT` and `SHIFT` removed, a receive-only radio does not need them

The shortwave changes have had a short test on one radio; feedback with different HF antennas is
welcome.

**This build can transmit.** F Lock `DEFAULT` allows 144-148 and 430-440 MHz only. Transmit power
matched the stock firmware on one radio; harmonics have not been verified. Use it only with a
licence, start with a dummy load and low power.

Back up the radio and keep the stock firmware before flashing, see the README.
No warranty; Apache-2.0.
