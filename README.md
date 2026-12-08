# thor-speaker-eq

Speaker correction for the **AYN Thor** (stock Android 13, KernelSU / KernelSU-Next) as a
native Android audio effect. It reproduces the recommended Thor speaker preset by
[Joey's Retro Handhelds](#credits) without the JamesDSP app, its engine or any background service.

## What it does
| JamesDSP (before) | thor-speaker-eq |
|---|---|
| GraphicEQ, 19 nodes, 8192-tap minimum-phase FIR (FFT convolution) | 10 RBJ biquads fitted to the same curve: max 0.6 dB off the JamesDSP curve from 100 Hz to 16 kHz in the host test (fit: 0.93 dB max, 0.17 dB RMS on a dense grid); biquads are minimum phase as well |
| Liveprog `stereowide.eel`, width 2.0 | same mid/side matrix |
| Post gain +15 dB, limiter -0.1 dB / 500 ms | same formulas (JamesDSP `dynamic.c`) |
| Global effect held by the JamesDSP app (foreground service) | declared in `audio_effects.xml` as a device effect for the built-in speaker; audioserver creates and attaches it itself, no app involved. The AYN stock audioserver runs it as a global (session 0) effect that follows the active music output, so the effect also checks the output device (`EFFECT_CMD_SET_DEVICE`) and processes only on the built-in speaker; headphones, USB, Bluetooth and HDMI pass through bit-exact |

Processing runs in double precision inside the audio HAL. No app runs; the quick settings tile
is only started while the panel is open.

## Measured on the device (v0.1.2, 2026-12-06)
- Loaded by the audio HAL at boot, attached by audioserver without any app (`dumpsys
  media.audio_flinger`: "Thor Speaker EQ", float, 48 kHz).
- CPU: audio HAL process with the same 440 Hz test file on the speaker, 3 x 15 s each:
  EQ on 2.4-2.8 %, EQ off 0.8-0.9 % of one core, so about 1.6 % of one core for the effect while
  audio plays on the speaker; nothing while nothing plays. JamesDSP was not measured.
- Listening test (EQ on vs. JamesDSP before) and tile switching: OK.

## Install
1. Turn off JamesDSP in ThorTune (or anything else that mounts JamesDSP into
   `/vendor/lib64/soundfx`), otherwise it replaces this module's files after boot.
2. Install `thor-speaker-eq-*.zip` in the KernelSU manager and reboot.
3. Optional: install `thor-speaker-eq-tile.apk` ("Thor Tiles"), add the "Speaker EQ" tile and
   grant root to "Thor Tiles" in KernelSU when asked.

The same APK has a second tile, "Saturation", for the display colour saturation of the
[`thor-tuner`](https://github.com/lucker6/ayn-thor-gki/tree/main/companion/thor-tuner) module
(v0.3.1+, `DISPLAY_SATURATION` in `/data/adb/thor-tuner.conf`): on = configured value (shown in
percent), off = stock 100 %; the choice survives reboots. It replaces the ThorTune app.

Two more tiles control `thor-tuner` v0.3.4+ features (measured on the Thor, see its FINDINGS.md):
- "Fan curve": on = the module's fan controller (off below 48 C, measured levels up to 100 %),
  off = AYN's fan control (AYN's fan tile and fan settings only work while this is off).
- "Efficiency": each tap cycles off -> "Efficient" (CPU 2.32/2.84 GHz, GPU 550 MHz, ~80-90 % of
  the performance) -> "Max efficiency" (CPU 1.92/2.09 GHz, GPU 401 MHz, best performance per
  watt) -> off. Works on top of AYN's performance mode (only lowers its limits).

Switch: tile, the module's action button, or
`su -c setprop persist.vendor.audio.thoreq.enable 0|1` (persists across reboots; takes effect
within about 70 ms, with a 20 ms cross-fade).

Uninstall: remove the module and reboot (all mounts are made at boot and vanish).

## How it is mounted
KernelSU-Next 3.x mounts module `system/` trees only with a metamodule, so `post-fs-data.sh`
does it itself before the audio HAL starts: a tmpfs copy of `/vendor/lib64/soundfx` plus
`libthoreq.so` (~1.8 MB RAM) and a bind mount of `audio_effects.xml` (the stock file plus one
library, one effect and a `<deviceEffects>` entry for `AUDIO_DEVICE_OUT_SPEAKER`).
Nothing is written to any partition.

## Limits
- Streams that bypass the Android mixer (AAudio MMAP, compressed offload) get no effects;
  this was the same with JamesDSP.
- As a global effect it sits on one output thread at a time (the one playing music), like
  JamesDSP did.

## Repository
- `tools/fit_eq.py` - biquad fit of the GraphicEQ curve (`docs/eq_fit.json`)
- `tools/gen_headers.py` - generates `effect/thoreq_params.h` and `tests/expected.h`
- `effect/` - the effect library (C, NDK, arm64)
- `tests/host_test.c` - frequency response, limiter, widener, switch, formats, denormals
- `module/` - KernelSU module, `app/` - quick settings tiles "Speaker EQ", "Saturation",
  "Fan curve" and "Efficiency"
  (built without Gradle)

## Credits
- **Speaker tuning: [Joey's Retro Handhelds](https://www.youtube.com/@JoeysRetroHandhelds).** The
  EQ curve (19 nodes), stereo width, output gain and limiter settings are his recommended AYN Thor
  speaker preset ("Joeys_Retro_Handhelds") from the
  [AYN Thor Setup Guide, "JamesDSP – Improve the sound!"](https://www.joeysretrohandhelds.com/guides/ayn-thor-setup-guide/#jamesdsp-improve-the-sound).
  This project only turns that preset into a native effect; the sound design is his.

License: GPL-3.0-or-later. `effect/effect_api.h` reproduces Android audio effect ABI
definitions (AOSP, Apache-2.0).
