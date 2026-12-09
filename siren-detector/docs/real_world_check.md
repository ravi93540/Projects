# Real-world check: phone speaker -> MacBook microphone

Setup: an ambulance siren video played on a phone next to a MacBook Air, captured with
`python scripts/live_mic.py build/siren_detect --debug --save session1.wav`, then replayed offline with
`./build/siren_detect session1.wav --debug`. 44.9 s, 16 kHz mono. The author's voice ("hello") was added
for a few seconds after the siren.

| Time | What was happening | Detector output (current build) |
|---|---|---|
| 0-2 s | room noise | nothing |
| 2-14 s | siren sweeping 700-1470 Hz | `ALERT ON siren wail` at 2.52 s |
| 14-21 s | siren holding a steady ~1400 Hz tone | `ALERT ON horn` at 15.30 s (steady tone) |
| 22-25 s | spoken "hello" (peaks 400-490 Hz, very tonal) | no siren / horn alert |

## Findings

1. **The siren was recorded very quietly (about -44 dBFS RMS, roughly the room noise floor).** The original
   -45 dBFS level gate discarded about half of the siren frames, so nothing was detected. The gate was lowered to
   -60 dBFS (tonality is independent of level), and `quiet_siren_detected` was added as a regression test
   (it fails with the old gate).
2. **Octave errors.** The strongest peak sometimes flips between the siren's fundamental and its second harmonic
   (for example 1600 Hz to 780 Hz). That produced "hi-lo" jumps and mislabelled this wail. Jumps of about 2x are now
   ignored when counting hi-lo steps; the wail is typed correctly.
3. A sustained voice did not trigger a siren alert in this recording. An earlier live session did raise one on a
   longer, pitch-gliding "hello", so voice remains the main false-alarm risk (see README, next steps).

Caveat: one recording, one device, one speaker. Treat this as a sanity check, not an accuracy figure.
