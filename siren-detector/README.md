# siren-detector

Real-time **emergency-vehicle siren detection from audio**, written in dependency-free C++17. Part of an ADAS-style
in-cabin/exterior audio perception exercise: detect a siren early, tell it apart from a car horn and speech, and raise a
debounced alert. Works on **macOS and Linux**; includes a validation suite (unit, functional, sanitizers, synthetic
accuracy sweep, CI).

## How it works

```
 audio ─► 32 ms Hann frames (8 ms hop) ─► FFT ─► dominant peak in 350-2000 Hz
                                              │      + tonality = peak energy / band energy
                                              ▼
              2 s sliding window of the peak-frequency track (median filtered)
                 • active fraction (enough tonal frames?)
                 • range p90-p10 (>= 150 Hz  → sweeping / alternating tone → SIREN)
                 • step jumps  → hi-lo      • sweep rate → wail vs yelp
              1 s window: tonal and steady (<= 50 Hz range) → HORN
                                              ▼
                       AlertGate (debounce: on 0.5 s, off 1.5 s)
```

Why this works: sirens are strongly tonal (peak holds most of the band energy) and move through a wide frequency range
in a structured way; speech and road noise are not tonal enough, and horns are tonal but static.

## Build and run

Prerequisites
- macOS: `xcode-select --install && brew install cmake ffmpeg`
- Ubuntu/Debian: `sudo apt install build-essential cmake ffmpeg`

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j
ctest --test-dir build --output-on-failure

# synthesise test audio and detect
./build/gen_signal --type yelp --noise pink --snr 5 -o yelp.wav
./build/siren_detect yelp.wav                     # [ 2.52s] ALERT ON  siren yelp ...

# any audio file / format via ffmpeg (16 kHz mono s16le on stdin)
ffmpeg -i some_clip.mp3 -f s16le -ar 16000 -ac 1 - | ./build/siren_detect --stdin

# live microphone (macOS: avfoundation, Linux: pulse/alsa)
./scripts/live_mic.sh build/siren_detect
```

`gen_signal --type` accepts `wail yelp hilo horn white pink babble`.

### VS Code
Open the folder, install the recommended extensions (CMake Tools, C/C++, CodeLLDB), then use **Terminal → Run Task**:
`build`, `test`, `validate (synthetic sweep)`, `sanitizer build + test`. Debug configs exist for gdb (Linux) and lldb (macOS).

## Validation

| Layer | What | How |
|---|---|---|
| Unit | FFT correctness, WAV I/O, resampler, debounce gate, config checks | `ctest` → `test_siren` |
| Functional | each siren type detected and typed correctly; horn ≠ siren; noise/silence quiet | `test_siren` |
| Streaming | results independent of chunk size | `test_siren` |
| End-to-end | WAV → CLI → exit code | CTest `cli_*` |
| Accuracy | detection rate, type accuracy, latency vs SNR and noise type; false-alarm rate | `./build/evaluate` or `cmake --build build --target validate` |
| Memory/UB | ASan + UBSan | `-DSIREN_SANITIZE=address,undefined`, CI |
| Portability | Linux + macOS | GitHub Actions matrix |

A short check on a real phone-speaker recording is in [docs/real_world_check.md](docs/real_world_check.md).

Requirements are traced to tests in [docs/requirements.md](docs/requirements.md); the latest sweep is in
[docs/validation_report.md](docs/validation_report.md).

Headline results on synthetic data: 100 % detection at SNR ≥ 5 dB for all siren types and noise kinds, median
onset-to-decision latency about 1.6 s (alert about 2.1 s after onset with the debounce), 0 % false alarms on white/pink
noise and car horns, 3.3 % on speech-like babble. Detection degrades below 0 dB SNR, and babble at ≤ 0 dB is the weak
spot (it masks the siren's peak); the report shows exactly where.

## Layout

```
include/siren/  fft.hpp wav.hpp detector.hpp synth.hpp
src/            fft.cpp wav.cpp detector.cpp
apps/           siren_detect (CLI/stream)  gen_signal (test audio)  evaluate (validation sweep)
tests/          test_main.cpp  cli_check.cmake
docs/           requirements.md  validation_report.md
scripts/        live_mic.sh
```

## Limitations and next steps

- Rule-based and tuned on **synthetic** sirens. Real sirens have Doppler shift, reverberation, and region-specific
  patterns (US, EU, India), so thresholds in `Config` will need re-tuning.
- Next: validate on real recordings (UrbanSound8K `siren` class, ESC-50 `siren`, freesound clips), report ROC curves, and
  add a hard-negative set (speech, music, horns, bells, alarms).
- Then: add a small learned classifier on log-mel features and compare it against this baseline, port the inner loop to
  fixed-point (Q15) and measure accuracy loss, and add a direction/Doppler estimate with a mic array.
- Latency/robustness trade-off: `Config::window_sec` (longer = fewer false alarms, slower alert).

## License
MIT
