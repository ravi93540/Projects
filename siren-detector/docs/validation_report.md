# Validation report (synthetic data)

Generated with `./build/evaluate --seeds 10` (6 s siren after 1 s of noise-only lead-in; siren frequency range, sweep period and tone spacing randomised per clip; 16 kHz). SNR is siren RMS over noise RMS, full band.

> These numbers come from **synthetic** sirens and noise. They validate the algorithm and the code, not real-world accuracy. See docs/real_world_check.md for a real recording.

> Results at 0 dB SNR and below sit on the detection threshold and can differ by a few percent between platforms and compilers (different libm rounding); the rows at 5 dB and above are stable.

### Detection rate by siren type / noise / SNR (n=10 clips per cell)

| siren | noise | SNR dB | detect % | type acc % | latency p50 s | latency p95 s |
|---|---|---|---|---|---|---|
| wail | white | 20 | 100 | 100 | 1.60 | 1.60 |
| wail | white | 10 | 100 | 100 | 1.61 | 1.61 |
| wail | white | 5 | 100 | 100 | 1.61 | 1.61 |
| wail | white | 0 | 100 | 100 | 1.61 | 1.62 |
| wail | white | -5 | 90 | 100 | 2.78 | 5.21 |
| wail | pink | 20 | 100 | 100 | 1.58 | 1.58 |
| wail | pink | 10 | 100 | 100 | 1.58 | 1.60 |
| wail | pink | 5 | 100 | 100 | 1.58 | 1.60 |
| wail | pink | 0 | 100 | 100 | 1.58 | 1.60 |
| wail | pink | -5 | 100 | 100 | 2.01 | 2.74 |
| wail | babble | 20 | 100 | 100 | 1.37 | 1.60 |
| wail | babble | 10 | 100 | 100 | 1.37 | 1.60 |
| wail | babble | 5 | 100 | 100 | 1.53 | 1.78 |
| wail | babble | 0 | 10 | 100 | 2.27 | 2.27 |
| wail | babble | -5 | 0 | 0 | 0.00 | 0.00 |
| yelp | white | 20 | 100 | 100 | 1.60 | 1.60 |
| yelp | white | 10 | 100 | 100 | 1.61 | 1.61 |
| yelp | white | 5 | 100 | 100 | 1.61 | 1.61 |
| yelp | white | 0 | 100 | 100 | 1.61 | 1.62 |
| yelp | white | -5 | 40 | 100 | 5.36 | 5.93 |
| yelp | pink | 20 | 100 | 100 | 1.58 | 1.58 |
| yelp | pink | 10 | 100 | 100 | 1.58 | 1.60 |
| yelp | pink | 5 | 100 | 100 | 1.58 | 1.60 |
| yelp | pink | 0 | 100 | 100 | 1.58 | 1.60 |
| yelp | pink | -5 | 100 | 90 | 1.96 | 4.23 |
| yelp | babble | 20 | 100 | 100 | 1.37 | 1.60 |
| yelp | babble | 10 | 100 | 100 | 1.37 | 1.60 |
| yelp | babble | 5 | 100 | 80 | 1.54 | 1.82 |
| yelp | babble | 0 | 10 | 0 | 2.28 | 2.28 |
| yelp | babble | -5 | 10 | 0 | 2.37 | 2.37 |
| hilo | white | 20 | 100 | 100 | 1.61 | 1.62 |
| hilo | white | 10 | 100 | 100 | 1.62 | 1.62 |
| hilo | white | 5 | 100 | 100 | 1.62 | 1.62 |
| hilo | white | 0 | 100 | 100 | 1.62 | 1.65 |
| hilo | white | -5 | 0 | 0 | 0.00 | 0.00 |
| hilo | pink | 20 | 100 | 100 | 1.58 | 1.60 |
| hilo | pink | 10 | 100 | 100 | 1.58 | 1.61 |
| hilo | pink | 5 | 100 | 100 | 1.58 | 1.62 |
| hilo | pink | 0 | 100 | 100 | 1.60 | 1.62 |
| hilo | pink | -5 | 50 | 100 | 4.82 | 5.85 |
| hilo | babble | 20 | 100 | 100 | 1.37 | 1.61 |
| hilo | babble | 10 | 100 | 100 | 1.39 | 1.61 |
| hilo | babble | 5 | 100 | 100 | 1.65 | 1.81 |
| hilo | babble | 0 | 30 | 100 | 2.48 | 5.20 |
| hilo | babble | -5 | 10 | 100 | 2.44 | 2.44 |

### Overall detection rate per SNR (all siren types and noise kinds)

| SNR dB | detect % |
|---|---|
| 20 | 100.0 |
| 10 | 100.0 |
| 5 | 100.0 |
| 0 | 72.2 |
| -5 | 44.4 |

Overall latency (onset to first siren decision): p50=1.60 s, p95=2.48 s, p99=5.20 s

### False alarms on negatives (siren label raised; 30 x 10 s clips each)

| negative | false-alarm % |
|---|---|
| white noise only | 0.0 |
| pink noise only | 0.0 |
| babble noise only | 3.3 |
| car horn (1.5 s, 350-520 Hz) | 0.0 |
