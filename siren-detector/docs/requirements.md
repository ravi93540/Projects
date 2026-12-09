# Requirements and traceability

| ID | Requirement | Verified by |
|---|---|---|
| REQ-DSP-01 | FFT is numerically correct (peak bin, amplitude, Parseval) and rejects non power-of-two sizes | `test_siren`: fft_peak_bin, fft_parseval, fft_rejects_non_pow2 |
| REQ-IO-01 | WAV I/O round-trips within 16-bit quantisation; unreadable files fail cleanly; arbitrary input rates are resampled to 16 kHz | wav_roundtrip, resample_length, `cli_*` tests (44.1 kHz stereo path checked manually / in CI script) |
| REQ-DET-01 | Detect wail, yelp and hi-lo sirens in clean audio and report the correct type | detects_clean_sirens |
| REQ-DET-02 | Detect sirens at SNR >= 5 dB (white, pink, babble noise) with >= 95 % detection rate | `evaluate` sweep (docs/validation_report.md) |
| REQ-DET-03 | Raise no siren alert on noise-only input (white, pink, speech-like babble): false-alarm rate <= 5 % per 10 s clip | noise_is_not_siren, `evaluate` negatives |
| REQ-DET-04 | A steady car horn is classified as `horn`, never as `siren` | horn_is_not_siren, `cli_horn` |
| REQ-RT-01 | Streaming results do not depend on how audio is chunked | streaming_chunk_invariance |
| REQ-RT-02 | Time from siren onset to alert <= 3 s (p95) at SNR >= 5 dB | `evaluate` latency columns |
| REQ-ALERT-01 | Alerts are debounced: ON after 0.5 s of consistent detection, OFF after 1.5 s; single-frame dropouts do not toggle | gate_debounce |
| REQ-QUAL-01 | No memory errors or undefined behaviour | ASan+UBSan CI job |
| REQ-PORT-01 | Builds and passes on macOS and Linux | CI matrix |
