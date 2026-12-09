// Minimal dependency-free test runner (swap for GoogleTest later if you like).
#include <cmath>
#include <cstdio>
#include <functional>
#include <string>
#include <vector>

#include "siren/detector.hpp"
#include "siren/fft.hpp"
#include "siren/synth.hpp"
#include "siren/wav.hpp"

using namespace siren;
namespace sy = siren::synth;

static int g_fail = 0;
#define CHECK(cond)                                                                \
  do { if (!(cond)) { std::printf("    FAIL %s:%d  %s\n", __FILE__, __LINE__, #cond); ++g_fail; } } while (0)

constexpr int kSr = 16000;

static bool any_label(const std::vector<Result>& rs, Label l, double after = 0.0) {
  for (const auto& r : rs) if (r.label == l && r.time_s >= after) return true;
  return false;
}
static SirenType last_type(const std::vector<Result>& rs) {
  SirenType t = SirenType::Unknown;
  for (const auto& r : rs) if (r.label == Label::Siren) t = r.type;
  return t;
}

// ---- REQ-DSP-01 -------------------------------------------------------------------------------
static void fft_peak_bin() {
  const std::size_t n = 1024, k0 = 37;
  std::vector<std::complex<double>> a(n);
  for (std::size_t i = 0; i < n; ++i) a[i] = std::sin(2 * sy::kPi * k0 * i / n);
  fft(a);
  std::size_t pk = 0;
  for (std::size_t k = 1; k < n / 2; ++k) if (std::abs(a[k]) > std::abs(a[pk])) pk = k;
  CHECK(pk == k0);
  CHECK(std::abs(std::abs(a[k0]) - n / 2.0) < 1e-6);   // amplitude 1 => |X[k0]| = N/2
}
static void fft_rejects_non_pow2() {
  std::vector<std::complex<double>> a(100);
  bool threw = false;
  try { fft(a); } catch (const std::invalid_argument&) { threw = true; }
  CHECK(threw);
}
static void fft_parseval() {
  std::vector<std::complex<double>> a(256);
  sy::Rng r(5);
  double et = 0;
  for (auto& v : a) { v = r.uni() - 0.5; et += std::norm(v); }
  fft(a);
  double ef = 0;
  for (const auto& v : a) ef += std::norm(v);
  CHECK(std::fabs(ef / a.size() - et) < 1e-9 * et);
}

// ---- REQ-IO-01 --------------------------------------------------------------------------------
static void wav_roundtrip() {
  const auto x = sy::wail(kSr, 1.0);
  std::string err;
  CHECK(write_wav("/tmp/siren_test_rt.wav", x, kSr, err));
  Wav w;
  CHECK(read_wav("/tmp/siren_test_rt.wav", w, err));
  CHECK(w.sample_rate == kSr);
  CHECK(w.samples.size() == x.size());
  double maxerr = 0;
  for (std::size_t i = 0; i < x.size() && i < w.samples.size(); ++i) maxerr = std::max(maxerr, double(std::fabs(x[i] - w.samples[i])));
  CHECK(maxerr < 1.0 / 16384);  // 16-bit quantisation
  CHECK(!read_wav("/tmp/definitely_missing.wav", w, err));
}
static void resample_length() {
  const auto x = sy::wail(44100, 1.0);
  const auto y = resample(x, 44100, 16000);
  CHECK(std::abs(int(y.size()) - 16000) <= 2);
}

// ---- REQ-DET-01..04 ---------------------------------------------------------------------------
static void detects_clean_sirens() {
  Detector d1; auto r1 = d1.process(sy::wail(kSr, 6));
  CHECK(any_label(r1, Label::Siren)); CHECK(last_type(r1) == SirenType::Wail);
  Detector d2; auto r2 = d2.process(sy::yelp(kSr, 6));
  CHECK(any_label(r2, Label::Siren)); CHECK(last_type(r2) == SirenType::Yelp);
  Detector d3; auto r3 = d3.process(sy::hilo(kSr, 6));
  CHECK(any_label(r3, Label::Siren)); CHECK(last_type(r3) == SirenType::HiLo);
}
static void horn_is_not_siren() {
  Detector d; auto r = d.process(sy::horn(kSr, 2.0));
  CHECK(any_label(r, Label::Horn));
  CHECK(!any_label(r, Label::Siren));
}
static void noise_is_not_siren() {
  for (auto k : {sy::NoiseKind::White, sy::NoiseKind::Pink, sy::NoiseKind::Babble}) {
    Detector d; auto r = d.process(sy::make_noise(k, kSr, 10, 3));
    CHECK(!any_label(r, Label::Siren));
  }
}
static void silence_is_quiet() {
  Detector d; auto r = d.process(std::vector<float>(kSr * 3, 0.0f));
  CHECK(!any_label(r, Label::Siren)); CHECK(!any_label(r, Label::Horn));
}
static void siren_in_pink_noise_5db() {
  Detector d;
  const auto s = sy::wail(kSr, 6);
  auto r = d.process(sy::mix_at_snr(s, sy::pink(kSr, 6, 9), 5.0));
  CHECK(any_label(r, Label::Siren));
}

// Regression from a real recording: a siren played quietly (~ -48 dBFS RMS, near the noise floor)
// was missed when the level gate was -45 dBFS.
static void quiet_siren_detected() {
  auto s = sy::wail(kSr, 8);
  auto n = sy::white(kSr, 8, 11);
  sy::set_rms(s, 0.004);   // -48 dBFS
  sy::set_rms(n, 0.0013);  // ~10 dB SNR
  std::vector<float> x(s.size());
  for (std::size_t i = 0; i < x.size(); ++i) x[i] = s[i] + n[i];
  Detector d;
  CHECK(any_label(d.process(x), Label::Siren));
}

// ---- REQ-RT-01: streaming must not depend on chunking -----------------------------------------
static void streaming_chunk_invariance() {
  const auto x = sy::mix_at_snr(sy::yelp(kSr, 5), sy::white(kSr, 5, 4), 10.0);
  Detector a; const auto ra = a.process(x);
  Detector b; std::vector<Result> rb;
  for (std::size_t off = 0; off < x.size(); off += 137) {
    auto part = b.process(x.data() + off, std::min<std::size_t>(137, x.size() - off));
    rb.insert(rb.end(), part.begin(), part.end());
  }
  CHECK(ra.size() == rb.size());
  bool same = ra.size() == rb.size();
  for (std::size_t i = 0; same && i < ra.size(); ++i) same = ra[i].label == rb[i].label && ra[i].type == rb[i].type;
  CHECK(same);
}

// ---- REQ-ALERT-01: debounce -------------------------------------------------------------------
static void gate_debounce() {
  AlertGate g(0.008, 0.5, 1.5);
  AlertEvent ev;
  Result siren; siren.label = Label::Siren; siren.type = SirenType::Wail;
  Result none;
  int on_at = -1, off_at = -1;
  for (int i = 0; i < 40; ++i) if (g.step(none, ev)) CHECK(false);        // quiet: no events
  for (int i = 0; i < 200; ++i) if (g.step(siren, ev) && ev.on && on_at < 0) on_at = i;
  CHECK(on_at >= 60 && on_at <= 64);                                       // ~0.5 s / 8 ms = 62
  for (int i = 0; i < 300; ++i) if (g.step(none, ev) && !ev.on && off_at < 0) off_at = i;
  CHECK(off_at >= 185 && off_at <= 190);                                   // ~1.5 s / 8 ms = 188
  // a one-frame dropout must not switch the alert off
  AlertGate g2(0.008);
  for (int i = 0; i < 100; ++i) g2.step(siren, ev);
  bool off = false;
  g2.step(none, ev); for (int i = 0; i < 50; ++i) if (g2.step(siren, ev) && !ev.on) off = true;
  CHECK(!off);
}

static void config_validation() {
  Config c; c.frame_size = 500;
  bool threw = false;
  try { Detector d(c); } catch (const std::invalid_argument&) { threw = true; }
  CHECK(threw);
}

int main() {
  struct T { const char* name; std::function<void()> fn; };
  const std::vector<T> tests = {
      {"fft_peak_bin", fft_peak_bin}, {"fft_rejects_non_pow2", fft_rejects_non_pow2}, {"fft_parseval", fft_parseval},
      {"wav_roundtrip", wav_roundtrip}, {"resample_length", resample_length},
      {"detects_clean_sirens", detects_clean_sirens}, {"horn_is_not_siren", horn_is_not_siren},
      {"noise_is_not_siren", noise_is_not_siren}, {"silence_is_quiet", silence_is_quiet},
      {"siren_in_pink_noise_5db", siren_in_pink_noise_5db}, {"quiet_siren_detected", quiet_siren_detected},
      {"streaming_chunk_invariance", streaming_chunk_invariance}, {"gate_debounce", gate_debounce},
      {"config_validation", config_validation}};
  for (const auto& t : tests) {
    const int before = g_fail;
    t.fn();
    std::printf("[%s] %s\n", g_fail == before ? " OK " : "FAIL", t.name);
  }
  std::printf("\n%s (%d failed checks)\n", g_fail ? "FAILED" : "ALL PASSED", g_fail);
  return g_fail ? 1 : 0;
}
