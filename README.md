# طبعة للشاشة / Tabaa Screen

An upright Arabic and English interface for the touchscreen of a Klipper printer, made for the Ender-3 V3 KE (Nebula pad). It draws straight to the screen (LVGL) and talks to Moonraker on the same machine. Klipper itself is not changed.

![](docs/screens.png)

- `tools/build.py pc|ke`: test build with sanitizers, or the static MIPS program `out/tabaa-screen` for the printer.
- `tools/fonts.py`: makes the font files from Alexandria.
- `test/actions.py [port] [command…]`: every button against a pretend printer (`../printer-app/tools/fake_printer.py`); the G-code must match exactly. Give `qemu-mipsel-static out/tabaa-screen` as the command to test the printer's own binary.
- `test/states.py` (needs the pretend printer on 7125), `test/many.py`, `test/tour.py [en] [light]`: pictures in `test/run`.

## Not known until the real printer is seen
How the screen is mounted (0–3, the "Turn the screen" button changes it), its colour depth, the touch axes, and how Creality's interface is started and stopped. So there is no install script yet: it is written after looking at the printer, with a backup and a way back.

Replacing Creality's interface also loses its own Wi-Fi setup, cloud, self-test and camera/AI pages.

## Made with
LVGL (MIT), cJSON (MIT), the Alexandria font (SIL OFL, `fonts/`). Icons come with LVGL (Font Awesome Free, OFL). Nothing is taken from other printer interfaces.
