> [!WARNING]
> ## Flash at your own risk
> Back up your radio and keep the stock firmware before you flash it.

**`v1.4.0<F7`.** Quansheng **UV-K10 Pro only**. Report bugs, problems and wishes in the
[Discussions](https://github.com/7qbit/QBiT-K10/discussions) or as an
[issue](https://github.com/7qbit/QBiT-K10/issues).

## Changes since `v1.3.0<F7`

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

The station search is new and its stop level is an estimate; feedback is welcome.

**This build can transmit.** F Lock `DEFAULT` allows 144-148 and 430-440 MHz only. Transmit power
matched the stock firmware on one radio; harmonics have not been verified. Use it only with a
licence, start with a dummy load and low power.

Back up the radio and keep the stock firmware before flashing, see the README.
No warranty; Apache-2.0.
