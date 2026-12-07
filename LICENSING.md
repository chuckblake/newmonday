# Licensing

GPL-3.0-only (`LICENSE`), as Felucca, SLOOP and Dinghy. Whoever gets a firmware built from this gets its source too.

| What                                                                                                                                                                                                        | Who                                                                                                                                                                                                                                                                                                                                         |
| ----------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- | ------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| `platform/hal/`, `platform/loader/`, `platform/src/`, `platform/crt0.S`, `platform/app.ld`, `tools/fm1pkg_make.py`, `tools/lz4blk.py`, `web/fm1ota.js`, `web/fm1pkg.js`, the FM-1 parts of `tools/build.py` | Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments ([Felucca](https://github.com/hugelton/Felucca)), with the changes of [SLOOP](https://github.com/isod89/sloop-fm1) (isod89), as [Dinghy](https://github.com/zvenson/dinghy) (zvenson) and [X0X](https://github.com/charlesvestal/fm1-x0x) (Charles Vestal) carry them |
| `platform/fm1.c`                                                                                                                                                                                            | Dinghy's `platform.c` (zvenson), rewired to `fm1.h`                                                                                                                                                                                                                                                                                         |
| `platform/fm1.h`, `platform/common.c`, `platform/clock.c`, `platform/web.c`, `web/` (the page, the emulator), `fm1`, `Dockerfile`, `src/main.c`                                                             | foma                                                                                                                                                                                                                                                                                                                                        |

`bigscreen/` (Big Screen: `bigscreen.h`, its test and README) is MIT, so any firmware or viewer can take it in, whatever
its own license: the notice is in `bigscreen.h`.

The USB audio from a computer in `platform/src/usb.c` (`FOMA_USB_AUDIO`) is ported from
[felucca-bsp](https://github.com/hugelton/felucca-bsp) (commit 5758857, MPL-2.0, by Leo Kuroshita), whose license lets
it be used under GPL-3.0; foma's version uses integer math. The TRS MIDI input (`platform/src/midi_uart.c`,
`platform/hal/fm1_uart.h`) is Felucca's.

Bluetooth MIDI on Felucca's platform (the `bluetooth` option):

- `platform/ble/`: Henri David's (hdavid) BLE stack from [Optimist](https://github.com/w0ts/optimist), as
  [fm1-base](https://github.com/charlesvestal/fm1-base) (Charles Vestal) carries it in `bt/ble` (commit 4039a8b, with
  its one fix in `ble_att.c`). Its files are `GPL-3.0-only OR MPL-2.0`
  ([w0ts/optimist#55](https://github.com/w0ts/optimist/issues/55)), used here under GPL-3.0-only.
- `platform/hal/fm1_ble.h`, `fm1_ble_rf.h`: the radio drivers, Optimist's, from
  [felucca-bsp](https://github.com/hugelton/felucca-bsp) (commit b0b2428), `GPL-3.0-only OR MPL-2.0`. The flash's
  unique-ID read (`fl_uid_ram` in `platform/hal/fm1_flash.h`) is felucca-bsp's too (MPL-2.0).
- `platform/hal/ble_rf_tables_v15.h` (the radio's start-up writes, recorded from M-VAVE's stock V15 firmware: JieLi's
  and M-VAVE's) and `platform/hal/fm1_rf_cal.h` (JieLi's radio calibration, rewritten in C by Charles Vestal), from
  felucca-bsp (b0b2428): Apache-2.0 (`LICENSES/Apache-2.0.txt`, which a firmware built with them ships). Their
  headers say where they come from and what changed.
- `platform/bt.c` (the glue) is foma's; the radio's constant trims in it are fm1-base's.

`platform/mvave` (the `"mvave"` platform) is from M-VAVE's [fm1_open](https://github.com/m-vave/fm1_open)
(commit in `platform/mvave/sdk/VERSION`): `board/`, `sdk/include`, `sdk/config` and the boot resources are GPLv3 with
M-VAVE's FM1 SDK linking exception or Apache-2.0, `sdk/lib/libfm1_engine.a` is M-VAVE's binary SDK under its own
terms (FM-1 devices only), as `platform/mvave/LICENSE.md` and `platform/mvave/THIRD_PARTY.md` say. `port.c`, `sdk.c`
and `bridge.h` are foma's; `tools/mvpack.py` is a Python port of fm1_open's `sdk/Package.cs` (MIT, kagaimiq and
M-VAVE).

NEW MONDAY: `src/main.c`, `src/engine.c`, `src/newmonday.h` (the sequencer, the screen, the pictures, the sounds'
settings, the three songs), `tools/songs.py`, `tests/`, `assets/` and `firmware.json`, Copyright (C) 2026 Chuck Blake,
written with Claude (Anthropic), from [TROBAR](https://github.com/chuckblake/trobar) on
[foma](https://github.com/konsumer/foma) (commit 885100f).

| In `src/dsp/` | From | Licence |
| --- | --- | --- |
| `drum808.c`, `drum808.h`, `fastmath.h`, `x0x_param.h`, unchanged | [X0X](https://github.com/charlesvestal/fm1-x0x) (commit 37dbb02), Copyright (C) 2026 Charles Vestal; the engine is a port of [8W8](https://github.com/athousanddetails/schwung-8W8) (athousanddetails and Gustavo Lima, GPL-3.0); its rim shot is Yoshinosuke Horiuchi's sc808 (MIT); the metal bank's step after [Optimist](https://github.com/w0ts/optimist) (GPL-3.0-only) | GPL-3.0-only |
| `obv_dsp.h`, `obv_tables.h`, unchanged | [OberVave](https://github.com/zvenson/obervave) (commit 9310ae5), Copyright (C) 2026 zvenson | GPL-3.0-only |

`src/engine.c`'s `env_tick`, `voice_block` and `voice_render` are adapted from OberVave's `obv_engine.h` (zvenson,
GPL-3.0-only). The FPU build flags in `tools/build.py` are X0X's. There are no samples: every sound is made in code.
No recording, factory sound or song of anyone else is in it.

## Third-party material

| What                                                                                      | Licence     | Where                                           |
| ----------------------------------------------------------------------------------------- | ----------- | ----------------------------------------------- |
| Terminus font (ter-u16n), rendered into `platform/gen/felucca_font.h`                     | SIL OFL 1.1 | `platform/gen/Terminus-LICENSE.txt`             |
| `platform/sdk/uboot.boot`, `cfg_tool.bin`, `eq_cfg_hw.bin` from JieLi's AC79NN_SDK_V1.2.1 | Apache-2.0  | <https://gitee.com/Jieli-Tech/fw-AC79_AIoT_SDK> |
| JieLi's toolchain, downloaded into the Docker image                                       | JieLi's     | <https://pkgman.jieliapp.com/s/linux-toolchain> |

"M-VAVE" and "FM-1" belong to their owners; "Felucca" and "Hügelton Instruments" to Hügelton Instruments. This project is not made or endorsed by them.
