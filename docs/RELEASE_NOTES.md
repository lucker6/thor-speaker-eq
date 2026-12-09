Files:
- `thor-speaker-eq-*.zip` - KernelSU module (install in the KernelSU / KernelSU-Next manager, reboot)
- `thor-speaker-eq-tile.apk` - optional quick settings tiles "Speaker EQ", "Saturation",
  "Fan curve", "Efficiency" (opens a list of the profiles) and "Keep visible apps" (app "Thor
  Tiles"; uses AYN's stock root service PServer, else KernelSU su; "Saturation" needs
  thor-tuner v0.3.1+, "Fan curve" and "Efficiency" v0.3.4+, "Keep visible apps" v0.3.5+)
- `SHA256SUMS`

Speaker tuning by Joey's Retro Handhelds (his recommended AYN Thor preset, see Credits in README.md).

Before installing: turn off JamesDSP in ThorTune (or any other tool that mounts JamesDSP),
otherwise it replaces this module's files after boot. See README.md.
