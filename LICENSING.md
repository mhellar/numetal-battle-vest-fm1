# Licensing

NU//METAL SKRATCHMASTER: TOUGH GUY VEST EDITION is free software under the GNU General Public License, version 3 only
(`GPL-3.0-only`, full text in `LICENSE`). You may use, study, change and share it. If you give someone a firmware built
from it, give them its complete source under the same licence too.

## Who made what

| | |
| --- | --- |
| The platform: `firmware/hal/`, `firmware/loader/`, `crt0.S`, `app.ld`, `firmware/src/` (`usb.c`, `ota.c`, `recovery.c`, `lcd.c`, `gfx.c`, `libc.c`, `bootguard.h`, `uac_fir.h`), `tools/`, and the Web MIDI update protocol `docs/fm1ota.js` | Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments ([Felucca](https://github.com/hugelton/Felucca)), with the changes of [SLOOP](https://github.com/isod89/sloop-fm1) (isod89) |
| The tape and the DSP under it: `firmware/src/pd/` | Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments ([Pendel](https://github.com/hugelton/pendel)), with the deck and the changes of [NIGHTSHADE](https://github.com/mhellar/nightshade-pocketamp) (Mark Hellar) |
| The wiring `platform.c`, the host mode `tests/host.c`, `docs/API.md`, `docs/RULES.md`, `docs/MAKE-IT-YOURS.md` ([Dinghy](https://github.com/zvenson/dinghy)) | zvenson |
| The app `firmware/src/dinghy.c`, `firmware/src/punch.h`, `README.md`, the logo, `tests/night.py`, the changes to `tools/build.py`, the installer page `docs/index.html`, its package reader `docs/fwsc.js`, the photos and screens in `docs/img/` | Copyright (C) 2026 Mark Hellar |

## Third-party material

| What | Licence | Where |
| --- | --- | --- |
| The USB audio output (the computer plays into the FM-1) in `usb.c` is written after felucca-bsp by Leo Kuroshita, Hügelton Instruments | MPL-2.0 (the original) | <https://github.com/hugelton/felucca-bsp> |
| FM-1 screen mirror by Patrick F. Kellogg | MIT | `firmware/src/screen_mirror/LICENSE` |
| Terminus font 8x16 (ter-u16n), rendered into `firmware/gen/felucca_font.h` | SIL OFL 1.1 | `assets/fonts/Terminus-LICENSE.txt` |
| JieLi AC79 SDK: `uboot.boot`, `cfg_tool.bin`, `eq_cfg_hw.bin` are read from your SDK checkout at build time and placed in the package; no SDK files are in this tree | Apache-2.0 | <https://gitee.com/Jieli-Tech/fw-AC79_AIoT_SDK> |

## Trademarks

"Felucca" and "Hügelton Instruments" are names of Hügelton Instruments; "M-VAVE" and "FM-1" belong to their owners.
This firmware is not made or endorsed by them.
