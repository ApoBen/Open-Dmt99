[English](README.md) | [Türkçe](README.tr.md)

<h1 align="center">Open-DMT99</h1>

<p align="center">
  Open source firmware for the FNIRSI DMT-99 multimeter, written from scratch.<br>
  Clean interface · Turkish and English · four themes · two original fonts
</p>

<p align="center">
  <img alt="Status" src="https://img.shields.io/badge/status-in%20development-orange?style=flat-square">
  <img alt="License" src="https://img.shields.io/badge/license-GPL--3.0--or--later-blue?style=flat-square">
  <img alt="Device" src="https://img.shields.io/badge/device-FNIRSI%20DMT--99-1f6feb?style=flat-square">
  <img alt="MCU" src="https://img.shields.io/badge/MCU-RISC--V-283272?style=flat-square&logo=riscv&logoColor=white">
  <img alt="Language" src="https://img.shields.io/badge/UI-Turkish%20%2B%20English-58c8f8?style=flat-square">
  <img alt="Built with" src="https://img.shields.io/badge/built%20with-C11-00599C?style=flat-square&logo=c&logoColor=white">
</p>

<p align="center">
  <img src="docs/img/boot.png" width="640" alt="Boot screen: a half wolf, half deer logo in front of a waveform, with the word Türk in Old Turkic letters">
</p>

> **Development status:** No firmware has been released and nothing here can be flashed yet. The interface is being developed on a PC and has not run on a real device.

Docs: [Roadmap (Turkish)](docs/yol-haritasi.md)

---

## What is Open-DMT99?

The DMT-99 has solid hardware behind a cluttered interface. Open-DMT99 aims to keep the hardware and replace the firmware with something calm, readable, and professional.

| Component | Current status |
|---|---|
| Interface design | Done: main, graph, settings, live wire, and charging screens. |
| Drawing engine | Works on PC. Draws in 24-line bands, because a full frame does not fit in the RAM. |
| Fonts | `walcf` and `daecer`, drawn from scratch in code. |
| Screens, menu, settings | Work on PC, covered by tests. |
| Hardware support | Pin map mostly done. Next: a tested return to the original firmware. |
| Measurement | The packet decoder passes tests with real captures. Every mode will be checked on the device against a second multimeter. |

## Planned features

| Feature | Description |
|---|---|
| Main screen | Large value with min, average, and max. No analog bars. |
| Graph | The last 60 seconds. |
| Themes | Navy, Paper, Orange, and Green. |
| Last mode | Starts in the mode you used last, including auto. |
| Diode short | Two quick beeps. |
| Slow measurements | Shows "Measuring" with elapsed time instead of a blank screen. |
| Charging | A warning screen replaces measurements. |
| Boot screen | Two built-in designs, or your own `LOGO.jpg`. |

<p align="center">
  <img src="docs/img/ekranlar-en.png" width="800" alt="Main, graph, settings, live wire and charging screens in different themes">
</p>

These screens are drawn by the firmware UI code running on a PC. [All screenshots](screenshots/).

## Fonts

`walcf` has soft shapes. `daecer` is inspired by the Old Turkic letters of the Orkhon inscriptions. Digits have equal widths, so the reading does not jump as it changes.

<p align="center">
  <img src="docs/img/fonts.png" width="640" alt="Samples of walcf and daecer">
</p>

## Architecture

| Path | Purpose |
|---|---|
| `ui/` | Hardware-independent interface in C |
| `meter/` | Turns measurement chip packets into readings |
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
```

## Safety

- This firmware is not certified and comes with no warranty. A wrong voltage reading can kill.
- Do not use it on mains voltage until a verified release exists.
- The charging screen does not electrically disconnect the probes. Do not measure while charging.

## License

Open-DMT99 is licensed under [GPL-3.0-or-later](LICENSE). The measurement packet parser and the captured packets come from [POTAT-99](https://github.com/smhgzll/dmt-99-multimeter-custom-firmware) under the [MIT license](third_party/potat99/LICENSE).

This project is not affiliated with or endorsed by FNIRSI. The names FNIRSI and DMT-99 only identify the compatible device. The repository contains no FNIRSI code, images, or firmware files.
