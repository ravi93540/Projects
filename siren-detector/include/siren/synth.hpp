#pragma once
// Deterministic synthetic signals for tests and validation (no <random> distributions, so results
// are identical on libstdc++ (Linux) and libc++ (macOS)).
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <functional>
#include <random>
#include <vector>

namespace siren::synth {

constexpr double kPi = 3.14159265358979323846;

struct Rng {
  std::mt19937 g;
  explicit Rng(unsigned seed) : g(seed) {}
  double uni() { return (g() >> 8) * (1.0 / 16777216.0); }          // [0,1)
  double uni(double a, double b) { return a + (b - a) * uni(); }
};

inline double rms(const std::vector<float>& x) {
  if (x.empty()) return 0.0;
  double e = 0.0;
  for (float v : x) e += double(v) * v;
  return std::sqrt(e / x.size());
}

inline void set_rms(std::vector<float>& x, double target) {
  const double r = rms(x);
  if (r <= 0) return;
  const float g = static_cast<float>(target / r);
  for (auto& v : x) v *= g;
}

// Harmonic tone following an instantaneous-frequency curve f(t).
inline std::vector<float> tone(int sr, double dur, const std::function<double(double)>& f,
                               const std::vector<double>& harm = {1.0, 0.5, 0.25}) {
  std::vector<float> y(static_cast<std::size_t>(dur * sr));
  double ph = 0.0;
  for (std::size_t i = 0; i < y.size(); ++i) {
    const double t = double(i) / sr;
    ph += 2.0 * kPi * f(t) / sr;
    double s = 0.0;
    for (std::size_t h = 0; h < harm.size(); ++h) s += harm[h] * std::sin((h + 1) * ph);
    y[i] = static_cast<float>(s);
  }
  set_rms(y, 0.1);
  return y;
}

inline std::vector<float> wail(int sr, double dur, double lo = 650, double hi = 1500, double period = 5.0) {
  const double mid = 0.5 * (lo + hi), half = 0.5 * (hi - lo);
  return tone(sr, dur, [=](double t) { return mid + half * std::sin(2 * kPi * t / period - kPi / 2); });
}
inline std::vector<float> yelp(int sr, double dur, double lo = 650, double hi = 1500, double period = 0.33) {
  return wail(sr, dur, lo, hi, period);
}
inline std::vector<float> hilo(int sr, double dur, double lo = 600, double hi = 800, double period = 0.9) {
  return tone(sr, dur, [=](double t) { return std::fmod(t, period) < period / 2 ? lo : hi; });
}
inline std::vector<float> horn(int sr, double dur, double f0 = 440) {
  return tone(sr, dur, [=](double) { return f0; }, {1.0, 0.6, 0.3, 0.15});
}

inline std::vector<float> white(int sr, double dur, unsigned seed) {
  Rng r(seed);
  std::vector<float> y(static_cast<std::size_t>(dur * sr));
  for (auto& v : y) v = static_cast<float>(r.uni() - 0.5);
  set_rms(y, 0.1);
  return y;
}

// Paul Kellet's pink-noise filter (a rough stand-in for road/engine noise).
inline std::vector<float> pink(int sr, double dur, unsigned seed) {
  Rng r(seed);
  std::vector<float> y(static_cast<std::size_t>(dur * sr));
  double b0 = 0, b1 = 0, b2 = 0, b3 = 0, b4 = 0, b5 = 0, b6 = 0;
  for (auto& v : y) {
    const double w = r.uni() - 0.5;
    b0 = 0.99886 * b0 + w * 0.0555179;  b1 = 0.99332 * b1 + w * 0.0750759;
    b2 = 0.96900 * b2 + w * 0.1538520;  b3 = 0.86650 * b3 + w * 0.3104856;
    b4 = 0.55000 * b4 + w * 0.5329522;  b5 = -0.7616 * b5 - w * 0.0168980;
    v = static_cast<float>(b0 + b1 + b2 + b3 + b4 + b5 + b6 + w * 0.5362);
    b6 = w * 0.115926;
  }
  set_rms(y, 0.1);
  return y;
}

// Speech-like babble: gliding-pitch harmonic bursts with random formants. A hard negative.
inline std::vector<float> babble(int sr, double dur, unsigned seed) {
  Rng r(seed);
  std::vector<float> y(static_cast<std::size_t>(dur * sr), 0.0f);
  std::size_t pos = 0;
  while (pos < y.size()) {
    const double len = r.uni(0.12, 0.30);
    const std::size_t n = std::min(y.size() - pos, static_cast<std::size_t>(len * sr));
    if (r.uni() < 0.8) {
      const double f0a = r.uni(90, 250), f0b = f0a * r.uni(0.8, 1.25);
      const double f1 = r.uni(300, 800), f2 = r.uni(800, 2200);
      double ph = 0.0;
      for (std::size_t i = 0; i < n; ++i) {
        const double u = double(i) / n;
        const double f0 = f0a + (f0b - f0a) * u;
        ph += 2 * kPi * f0 / sr;
        const double env = std::sin(kPi * u);
        double s = 0.0;
        for (int h = 1; h * f0 < 4000; ++h) {
          const double fh = h * f0;
          const double g = std::exp(-std::pow((fh - f1) / 150.0, 2)) + 0.6 * std::exp(-std::pow((fh - f2) / 250.0, 2)) + 0.05;
          s += g * std::sin(h * ph);
        }
        y[pos + i] += static_cast<float>(env * s);
      }
    }
    pos += n;
  }
  set_rms(y, 0.1);
  return y;
}

enum class NoiseKind { White, Pink, Babble };

inline std::vector<float> make_noise(NoiseKind k, int sr, double dur, unsigned seed) {
  switch (k) {
    case NoiseKind::White: return white(sr, dur, seed);
    case NoiseKind::Pink: return pink(sr, dur, seed);
    default: return babble(sr, dur, seed);
  }
}

inline const char* noise_name(NoiseKind k) {
  return k == NoiseKind::White ? "white" : (k == NoiseKind::Pink ? "pink" : "babble");
}

// signal + noise scaled so that RMS(signal)/RMS(noise) = snr_db. Lengths must match.
inline std::vector<float> mix_at_snr(const std::vector<float>& sig, const std::vector<float>& noise, double snr_db) {
  std::vector<float> out(sig.size());
  const double g = rms(sig) / (std::max(1e-12, rms(noise)) * std::pow(10.0, snr_db / 20.0));
  for (std::size_t i = 0; i < out.size(); ++i) out[i] = sig[i] + static_cast<float>(g * noise[i]);
  return out;
}

}  // namespace siren::synth
