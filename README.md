<p align="center">
  <img alt="Thor Speaker EQ" src="artwork/banner.svg" width="100%">
</p>

Better sound from the **AYN Thor**'s built-in speakers, without the JamesDSP app. This
KernelSU module plays the recommended Thor speaker preset by
[Joey's Retro Handhelds](#credits) as a native Android audio effect: no app, no engine and no
background service run, and headphones, USB, Bluetooth and HDMI stay untouched.

The same release has **Thor Tiles**, an optional app with quick settings tiles for the
speaker EQ and for the [`thor-tuner`](https://github.com/lucker6/ayn-thor-gki) module
(colour saturation, fan curve, efficiency profiles).

<p align="center">
  <a href="https://github.com/lucker6/thor-speaker-eq/releases/download/v0.2.1/thor-speaker-eq-v0.2.1.zip"><img src="https://img.shields.io/badge/Download-Speaker%20EQ%20v0.2.1-2f6fed?style=for-the-badge" alt="Download the Speaker EQ KernelSU module v0.2.1"></a>
  <a href="https://github.com/lucker6/thor-speaker-eq/releases/latest/download/thor-speaker-eq-tile.apk"><img src="https://img.shields.io/badge/Download-Thor%20Tiles%20app-2f6fed?style=for-the-badge" alt="Download the Thor Tiles app"></a>
</p>

<p align="center">
  <a href="https://github.com/lucker6/thor-speaker-eq/releases"><img src="https://img.shields.io/github/downloads/lucker6/thor-speaker-eq/total?style=for-the-badge&label=Total%20downloads&color=2f6fed" alt="Total downloads"></a>
</p>

> Unofficial. Not affiliated with AYN or JamesDSP. Needs root through KernelSU or
> KernelSU-Next (for example with the [ayn-thor-gki](https://github.com/lucker6/ayn-thor-gki)
> kernel). Only download from this repository's
> [Releases](https://github.com/lucker6/thor-speaker-eq/releases).

## Which download

| Download | What it is | Needed |
|---|---|---|
| **`thor-speaker-eq-v0.2.1.zip`** | KernelSU module: the speaker effect | yes |
| **`thor-speaker-eq-tile.apk`** ("Thor Tiles") | Quick settings tiles "Speaker EQ", "Saturation", "Fan curve", "Efficiency" and "Keep visible apps" | optional |

## Install

1. Turn off JamesDSP in ThorTune (or anything else that mounts JamesDSP into
   `/vendor/lib64/soundfx`), otherwise it replaces this module's files after boot.
2. Install `thor-speaker-eq-*.zip` in the KernelSU manager and reboot.
3. Optional: install `thor-speaker-eq-tile.apk` and add the tiles you want. On AYN's stock
   firmware the tiles use AYN's own root service (PServer), so no root grant is needed; without
   it they fall back to KernelSU's `su` (grant root to "Thor Tiles" when asked).

Switch the EQ with the tile, the module's action button, or
`su -c setprop persist.vendor.audio.thoreq.enable 0|1` (persists across reboots, takes effect
within about 70 ms with a 20 ms cross-fade). To remove it, uninstall the module and reboot: all
mounts are made at boot and vanish.

## What it does

| JamesDSP (before) | thor-speaker-eq |
|---|---|
| GraphicEQ, 19 nodes, 8192-tap minimum-phase FIR (FFT convolution) | 10 RBJ biquads fitted to the same curve: max 0.6 dB off the JamesDSP curve from 100 Hz to 16 kHz in the host test (fit: 0.93 dB max, 0.17 dB RMS on a dense grid); biquads are minimum phase as well |
| Liveprog `stereowide.eel`, width 2.0 | same mid/side matrix |
| Post gain +15 dB, limiter -0.1 dB / 500 ms | same formulas (JamesDSP `dynamic.c`); release 60 ms instead of 500 ms (won a blind listening test on the Thor speakers, 2026-12-09); `setprop persist.vendor.audio.thoreq.limiter_release_ms 500` restores the preset value |
| Global effect held by the JamesDSP app (foreground service) | declared in `audio_effects.xml` as a device effect for the built-in speaker; audioserver creates and attaches it itself, no app involved. The AYN stock audioserver runs it as a global (session 0) effect that follows the active music output, so the effect also checks the output device (`EFFECT_CMD_SET_DEVICE`) and processes only on the built-in speaker; headphones, USB, Bluetooth and HDMI pass through bit-exact |

Processing runs in double precision inside the audio HAL.

<p align="center"><img src="artwork/eq_response.svg" alt="The fitted EQ follows the JamesDSP curve within 0.6 dB from 100 Hz to 16 kHz" width="100%"></p>

The chart is drawn by `tools/make_readme_charts.py` from `tests/expected.h`, the same numbers
the host test checks.

### The tiles

| Tile | Tap | Needs |
|---|---|---|
| **Speaker EQ** | EQ on / off | this module |
| **Saturation** | configured saturation (shown in percent) / stock 100 %; replaces the ThorTune app | `thor-tuner` v0.3.1+, `DISPLAY_SATURATION` set |
| **Fan curve** | the tuner's measured fan curve (off below 48 °C, levels up to 100 %) / AYN's fan control | `thor-tuner` v0.3.4+ |
| **Efficiency** | opens a list like AYN's mode tile: "Off", "Efficient" (e.g. CPU gold 2.32 · prime 2.84 GHz · GPU 550 MHz, ~80-90 % of the performance), "Max efficiency" (e.g. CPU gold 1.92 · prime 2.09 GHz · GPU 401 MHz, best performance per watt); each entry shows the caps read from `thor-tuner.conf` | `thor-tuner` v0.3.4+ |
| **Keep visible apps** | Android's low memory killer spares visible apps (the app on the other screen) / stock | `thor-tuner` v0.3.5+ |

The choices survive reboots. AYN's own fan tile and fan settings only work while "Fan curve" is
off; the efficiency profiles only lower the limits of AYN's performance mode. The tiles run only
while the quick settings panel is open or a tile is tapped. Details and measurements are in the
[ayn-thor-gki README](https://github.com/lucker6/ayn-thor-gki).

## What has been tested

On the author's AYN Thor (8 GB, stock Android 13, firmware `Thor_V1.0.0.377`), v0.1.2,
2026-12-06:

- Loaded by the audio HAL at boot, attached by audioserver without any app (`dumpsys
  media.audio_flinger`: "Thor Speaker EQ", float, 48 kHz).
- CPU: audio HAL process with the same 440 Hz test file on the speaker, 3 x 15 s each:
  EQ on 2.4-2.8 %, EQ off 0.8-0.9 % of one core, so about 1.6 % of one core for the effect while
  audio plays on the speaker; nothing while nothing plays. JamesDSP was not measured.
- Listening test (EQ on vs. JamesDSP before) and tile switching: OK. The "Fan curve" and
  "Efficiency" tiles (v0.2.1) were checked on the same device on 2026-12-09.

Other handhelds have not been tried. The effect is tuned for the Thor's speakers.

<details>
<summary><b>How it is mounted</b></summary>

KernelSU-Next 3.x mounts module `system/` trees only with a metamodule, so `post-fs-data.sh`
does it itself before the audio HAL starts: a tmpfs copy of `/vendor/lib64/soundfx` plus
`libthoreq.so` (~1.8 MB RAM) and a bind mount of `audio_effects.xml` (the stock file plus one
library, one effect and a `<deviceEffects>` entry for `AUDIO_DEVICE_OUT_SPEAKER`).
Nothing is written to any partition.

</details>

<details>
<summary><b>Risks and limits</b></summary>

- Streams that bypass the Android mixer (AAudio MMAP, compressed offload) get no effects;
  this was the same with JamesDSP.
- As a global effect it sits on one output thread at a time (the one playing music), like
  JamesDSP did.
- JamesDSP mounted by another tool replaces this module's files; turn it off first.
- The tiles need root (AYN's PServer or KernelSU); without it they show an error and change
  nothing. AYN's PServer accepts commands from every app on the device; Thor Tiles only sends
  its fixed thor-tuner and EQ commands.
- Without KernelSU (for example on the stock kernel) the app starts the thor-tuner module at
  boot through PServer, if the module files are in `/data/adb/modules/thor-tuner`. The speaker
  effect itself still needs KernelSU, which mounts its audio files.

</details>

<details>
<summary><b>For developers</b></summary>

```
effect/       the effect library (C, NDK, arm64)
tests/        host_test.c: frequency response, limiter, widener, switch, formats, denormals
tools/        fit_eq.py (biquad fit, docs/eq_fit.json), gen_headers.py (effect/thoreq_params.h,
              tests/expected.h), build_apk.sh, package_module.py, make_readme_charts.py
module/       KernelSU module
app/          Thor Tiles: quick settings tiles "Speaker EQ", "Saturation", "Fan curve",
              "Efficiency" and "Keep visible apps", root through AYN's PServer or su
              (built without Gradle)
artwork/      banner and chart of this page
```

Everything is built in GitHub Actions (`.github/workflows/build.yml`): header check, host test,
`libthoreq.so` with the NDK, the signed APK and the module zip. A `v*` tag publishes a release.

</details>

## Credits

- **Speaker tuning: [Joey's Retro Handhelds](https://www.youtube.com/@JoeysRetroHandhelds).** The
  EQ curve (19 nodes), stereo width, output gain and limiter settings are his recommended AYN Thor
  speaker preset ("Joeys_Retro_Handhelds") from the
  [AYN Thor Setup Guide, "JamesDSP – Improve the sound!"](https://www.joeysretrohandhelds.com/guides/ayn-thor-setup-guide/#jamesdsp-improve-the-sound).
  This project only turns that preset into a native effect; the sound design is his.
- [JamesDSP](https://github.com/james34602/JamesDSPManager): the limiter and the processing
  order follow its engine source (`dynamic.c`, GPL-3.0, published for example in
  [JDSP4Linux](https://github.com/Audio4Linux/JDSP4Linux)).
- The layout of this page follows
  [asa07-salihg/AynRamScript](https://github.com/asa07-salihg/AynRamScript).

AYN and Thor belong to their owners.

## Licence

[GPL-3.0-or-later](LICENSE): use, change and share it for anything, as long as changed versions
you pass on stay under the same licence with their source, and the copyright notices stay with
it. If you build on it, a link back to this repository is appreciated. The limiter follows
JamesDSP's GPL-3.0 engine code, so this project cannot use a more permissive licence.
`effect/effect_api.h` reproduces Android audio effect ABI definitions (AOSP, Apache-2.0).
