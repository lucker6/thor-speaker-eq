# thor-speaker-eq

Minimal speaker correction for the AYN Thor (stock Android 13) as a native Android audio
effect, replacing a JamesDSP setup with the same sound at a fraction of the cost.

Reproduced JamesDSP chain (preset "Joeys_Retro_Handhelds"):
1. GraphicEQ (19 nodes) - JamesDSP builds an 8192-tap minimum-phase FIR; here a cascade of
   10 RBJ biquads (`docs/eq_fit.json`, fitted by `tools/fit_eq.py`, max deviation 0.93 dB
   from 100 Hz to 16 kHz, RMS 0.17 dB). Biquads are minimum phase, so the phase matches too.
2. Stereo widener (Liveprog `stereowide.eel`, width 2.0): mid/side matrix.
3. Post gain +15 dB and JamesDSP's peak limiter (threshold -0.1 dB, release 500 ms).

Status: step 1 (curve fit) done. Planned: effect library + KernelSU module + quick settings tile.
