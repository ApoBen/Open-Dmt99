[English](README.md) | [Türkçe](README.tr.md)

<h1 align="center">Open-DMT99</h1>

<p align="center">
  Open source firmware for the FNIRSI DMT-99 multimeter, written from scratch.<br>
  Clean interface · Turkish and English · four themes · two original fonts
</p>

<p align="center">
  <img alt="Version" src="https://img.shields.io/badge/version-0.2.4%20alpha%20of%20the%20alpha-orange?style=flat-square">
  <img alt="License" src="https://img.shields.io/badge/license-GPL--3.0--or--later-blue?style=flat-square">
  <img alt="Device" src="https://img.shields.io/badge/device-FNIRSI%20DMT--99-1f6feb?style=flat-square">
  <img alt="MCU" src="https://img.shields.io/badge/MCU-RISC--V-283272?style=flat-square&logo=riscv&logoColor=white">
  <img alt="Language" src="https://img.shields.io/badge/UI-Turkish%20%2B%20English-58c8f8?style=flat-square">
  <img alt="Built with" src="https://img.shields.io/badge/built%20with-C11-00599C?style=flat-square&logo=c&logoColor=white">
</p>

<p align="center">
  <img src="docs/img/boot.gif" width="640" alt="Boot animation: a half wolf, half deer logo in front of a waveform, with the word Türk in Old Turkic letters">
  <br><sub>The device firmware booting in an emulator. The logo is held longer here so it can be read.</sub>
</p>

> **Version 0.2.4 "Alpha of the Alpha":** A test build boots on a real DMT-99, takes readings, and responds to the buttons. Its accuracy has not been compared with a second multimeter yet. **Do not trust it on mains voltage, and never touch a conductor because it shows no voltage.**

Docs: [Roadmap (Turkish)](docs/yol-haritasi.md)

---

## What is Open-DMT99?

The DMT-99 has solid hardware behind a cluttered interface. Open-DMT99 aims to keep the hardware and replace the firmware with something calm, readable, and professional.

| Component | Current status |
|---|---|
| Interface design | Done: main, graph, settings, live wire, and charging screens. |
| Drawing engine | Works on PC. Draws in 24-line bands, because a full frame does not fit in the RAM. |
| Fonts | `walcf` and `daecer`, drawn from scratch in code. |
| Screens, menu, settings | Working. Settings and the last mode are not saved yet and reset at power-off. |
| Hardware support | Display, buttons, sound, battery, and charger detection are written. The firmware runs on the device. |
| Measurement | Auto, voltage, current, resistance, diode/continuity, capacitance, frequency, temperature, NCV, and live wire modes are in. Accuracy checks are in progress. |

## Features

| Feature | Description |
|---|---|
| Main screen | Large value with min, average, and max. No analog bars. |
| Graph | The last 60 seconds. |
| Themes | Navy, Paper, Orange, and Green. |
| Last mode (planned) | Starts in the mode you used last, including auto. |
| Diode / continuity | One mode, with a steady tone on a short. |
| Slow measurements | Shows "Measuring" with elapsed time instead of a blank screen. |
| Charging | A warning screen replaces measurements. |
| Boot screen | Two built-in designs. Your own `LOGO.jpg` is planned. |

<p align="center">
  <img src="docs/img/ekranlar-en.png" width="800" alt="Main, graph, settings, live wire and charging screens in different themes">
</p>

These screens are drawn by the firmware UI code running on a PC. [All screenshots](screenshots/).

## Where are we?

**Working**
- [x] The firmware boots on a real DMT-99
- [x] Display, buttons, menu, graph, and charging screen
- [x] Communication with the measurement chip, and measurement modes
- [x] USB installation from Linux

**Known issues**
- [ ] The continuity tone keeps sounding after the probes are separated
- [ ] In capacitance mode, "Measuring" appears late and the value vanishes before it can be read when the probes are lifted
- [ ] Auto mode is slower than the original
- [ ] Settings and the last mode are not saved

**Next**
- [ ] Oscilloscope and logic analyzer captures of the original firmware and ours
- [ ] Use those captures to fix the sound, latency, and capacitance issues
- [ ] Keep the last reading on screen, clearly marked as old
- [ ] Rust trial (`no_std`, Embassy, `ch32-hal`): the test screen first, then communication
- [ ] Persistent settings
- [ ] Compare every mode with a second multimeter
- [ ] First downloadable release

**Long term**
- [ ] Smart auto mode
- [ ] Identify the measurement chip and find out whether it can be controlled directly
- [ ] Custom boot image, NES, and small games

## Fonts

`walcf` has soft shapes. `daecer` is inspired by the Old Turkic letters of the Orkhon inscriptions. Digits have equal widths, so the reading does not jump as it changes.

<p align="center">
  <img src="docs/img/fonts.png" width="640" alt="Samples of walcf and daecer">
</p>

## Hardware

<p align="center">
  <img src="docs/img/board-en.jpg" width="800" alt="Labeled photo of the DMT-99 board: main processor, measurement chip, flash, buzzer, fuses, and connection pads">
</p>

Labels marked (?) are assumptions. The pinout of the pads has not been measured, so do not connect a programmer based on this picture.

## Architecture

| Path | Purpose |
|---|---|
| `ui/` | Hardware-independent interface in C |
| `meter/` | Turns measurement chip packets into readings |
| `hw/` | Startup code, drivers, and the device main program |
| `host/` | Runs the interface on a PC |
| `tests/` | Tests, built with address and undefined behavior sanitizers |
| `tools/` | Font, logo, and screenshot generators |
| `assets/` | Generated fonts and logo |
| `docs/` | Roadmap and images |

## Build

Requires `gcc`, `make`, and Python 3 with Pillow and fontTools.

```sh
make test    # run the tests
make fonts   # regenerate font and logo data
make app     # build the device image: build/app.bin (CROSS=riscv gcc prefix)
```

## Safety

- This firmware is not certified and comes with no warranty. A wrong voltage reading can kill.
- Do not use it on mains voltage until a verified release exists.
- The charging screen does not electrically disconnect the probes. Do not measure while charging.

## License

Open-DMT99 is licensed under [GPL-3.0-or-later](LICENSE). The measurement packet parser and the captured packets come from [POTAT-99](https://github.com/smhgzll/dmt-99-multimeter-custom-firmware) under the [MIT license](third_party/potat99/LICENSE).

This project is not affiliated with or endorsed by FNIRSI. The names FNIRSI and DMT-99 only identify the compatible device. The repository contains no FNIRSI code, images, or firmware files.
