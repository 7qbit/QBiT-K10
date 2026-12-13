> [!WARNING]
> ## 🧪 Experimental firmware: flash at your own risk
> It runs on a real UV-K10 Pro and is developed further on that radio. Radio amateurs and
> developers are still testing its functions until the stable release `v1.0.0<F7`.
> Back up your radio and keep the stock firmware before you flash it.

Version `v0.5.0<F7`, PreStable. Quansheng **UV-K10 Pro only**.

- Receive-only build (`K10Test`): transmitting is locked. The lock has not been verified by measurement.
- New: one radio screen for broadcast FM (now one range, 64-108 MHz) and shortwave
  (AM, LSB, USB, CW). Key `0` opens it, `F`+`0` or a long press switches, both can be put
  on the side keys. Shortwave frequencies are typed and shown down to the Hz.
  Not yet fully tested on the radio.
- Removed from this build: Bluetooth and the overlay app loader.
- A/B screen, tabbed system information, animated icon menu, RGB colour settings.
- Squelch uses the factory calibration unchanged; confirmed on one radio.
- Based on F4HWN v7.0.0 and f0c's K10 Pro port 1.1.0.

Back up the radio and keep the stock firmware before flashing, see the README.
No warranty; Apache-2.0.
