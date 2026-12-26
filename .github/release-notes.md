> [!WARNING]
> ## Flash at your own risk
> Back up your radio and keep the stock firmware before you flash it.

**`v1.3.0<F7`.** Quansheng **UV-K10 Pro only**. Report bugs, problems and wishes in the
[Discussions](https://github.com/7qbit/QBiT-K10/discussions) or as an
[issue](https://github.com/7qbit/QBiT-K10/issues).

## Changes since `v1.2.0<F7`

- Shortwave: LSB, USB, CW and AM each keep their own bandwidth; CW no longer changes that of SSB
- Shortwave: `BW` is in order of width, right is wider
- Shortwave: V/M always steps AM, LSB, USB, CW, without jumping to the last mode used
- Shortwave: side band filter set to match the SSB bandwidth; the CW tone fits the 0.5 kHz filter
- The level of the last reception stays visible: in the A / B view on the centre line with an
  arrow to its VFO, on the S-meter screen below the needle
- Smaller level and noise numbers in the A / B view and on the S-meter screen

Tested by the owner on one radio; feedback with different HF antennas is welcome.

**This build can transmit.** F Lock `DEFAULT` allows 144-148 and 430-440 MHz only. Transmit power
matched the stock firmware on one radio; harmonics have not been verified. Use it only with a
licence, start with a dummy load and low power.

Back up the radio and keep the stock firmware before flashing, see the README.
No warranty; Apache-2.0.
