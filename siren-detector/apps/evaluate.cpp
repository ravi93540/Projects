// evaluate: batch validation on synthetic data. Reports detection rate, false-alarm rate, latency
// and siren-type accuracy across noise types and SNRs.   evaluate [--seeds 10] [--csv results.csv]
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

#include "siren/detector.hpp"
#include "siren/synth.hpp"

using namespace siren;
using synth::NoiseKind;

namespace {
constexpr int kSr = 16000;
constexpr double kLead = 1.0, kSirenDur = 6.0;

struct Outcome { bool detected = false; double latency = 0.0; bool type_ok = false; bool horn_fp = false; };

struct Kind { const char* name; SirenType type; };

std::vector<float> make_siren(const char* name, synth::Rng& r) {
  const std::string n = name;
  if (n == "wail") { const double lo = r.uni(550, 750); return synth::wail(kSr, kSirenDur, lo, lo + r.uni(500, 900), r.uni(3, 7)); }
  if (n == "yelp") { const double lo = r.uni(550, 750); return synth::yelp(kSr, kSirenDur, lo, lo + r.uni(500, 900), r.uni(0.25, 0.4)); }
  const double lo = r.uni(500, 700);
  return synth::hilo(kSr, kSirenDur, lo, lo + r.uni(150, 300), r.uni(0.6, 1.2));
}

Outcome run_positive(const Kind& k, NoiseKind nk, double snr, unsigned seed) {
  synth::Rng r(seed * 7919u + 13u);
  const auto s = make_siren(k.name, r);
  const auto noise = synth::make_noise(nk, kSr, kLead + kSirenDur, seed);
  std::vector<float> sig(static_cast<std::size_t>(kLead * kSr), 0.0f);
  sig.insert(sig.end(), s.begin(), s.end());
  // Scale noise against the siren-only RMS (the lead-in is noise only), applied to the whole clip.
  std::vector<float> clip(sig.size());
  const double g = synth::rms(s) / (synth::rms(noise) * std::pow(10.0, snr / 20.0));
  for (std::size_t i = 0; i < clip.size(); ++i) clip[i] = sig[i] + static_cast<float>(g * noise[i]);

  Detector det;
  Outcome o;
  SirenType last = SirenType::Unknown;
  for (const auto& res : det.process(clip)) {
    if (res.label == Label::Siren && res.time_s >= kLead) {
      if (!o.detected) { o.detected = true; o.latency = res.time_s - kLead; }
      last = res.type;
    }
  }
  o.type_ok = o.detected && last == k.type;
  return o;
}

bool run_negative_noise(NoiseKind nk, unsigned seed, double dur = 10.0) {
  Detector det;
  for (const auto& r : det.process(synth::make_noise(nk, kSr, dur, seed)))
    if (r.label == Label::Siren) return true;
  return false;
}

double pct(std::vector<double> v, double p) {
  if (v.empty()) return 0;
  std::sort(v.begin(), v.end());
  return v[static_cast<std::size_t>(std::lround(p * (v.size() - 1)))];
}
}  // namespace

int main(int argc, char** argv) {
  int seeds = 10;
  std::string csv;
  for (int i = 1; i < argc; ++i) {
    const std::string a = argv[i];
    if (a == "--seeds" && i + 1 < argc) seeds = std::atoi(argv[++i]);
    else if (a == "--csv" && i + 1 < argc) csv = argv[++i];
  }
  const Kind kinds[] = {{"wail", SirenType::Wail}, {"yelp", SirenType::Yelp}, {"hilo", SirenType::HiLo}};
  const NoiseKind noises[] = {NoiseKind::White, NoiseKind::Pink, NoiseKind::Babble};
  const double snrs[] = {20, 10, 5, 0, -5};

  std::FILE* f = csv.empty() ? nullptr : std::fopen(csv.c_str(), "w");
  if (f) std::fputs("siren,noise,snr_db,n,detect_rate,type_acc,lat_p50_s,lat_p95_s\n", f);

  std::printf("## Detection rate by siren type / noise / SNR (n=%d clips per cell)\n\n", seeds);
  std::printf("| siren | noise | SNR dB | detect %% | type acc %% | latency p50 s | latency p95 s |\n");
  std::printf("|---|---|---|---|---|---|---|\n");
  std::vector<double> snr_hit(5, 0), snr_n(5, 0), all_lat;
  for (const auto& k : kinds) for (auto nk : noises) {
    for (std::size_t si = 0; si < 5; ++si) {
      int det = 0, tok = 0;
      std::vector<double> lat;
      for (int s = 1; s <= seeds; ++s) {
        const auto o = run_positive(k, nk, snrs[si], static_cast<unsigned>(s));
        det += o.detected; tok += o.type_ok;
        if (o.detected) { lat.push_back(o.latency); all_lat.push_back(o.latency); }
      }
      snr_hit[si] += det; snr_n[si] += seeds;
      std::printf("| %s | %s | %.0f | %.0f | %.0f | %.2f | %.2f |\n", k.name, synth::noise_name(nk), snrs[si],
                  100.0 * det / seeds, det ? 100.0 * tok / det : 0.0, pct(lat, 0.5), pct(lat, 0.95));
      if (f) std::fprintf(f, "%s,%s,%.0f,%d,%.3f,%.3f,%.3f,%.3f\n", k.name, synth::noise_name(nk), snrs[si], seeds,
                          double(det) / seeds, det ? double(tok) / det : 0.0, pct(lat, 0.5), pct(lat, 0.95));
    }
  }

  std::printf("\n## Overall detection rate per SNR (all siren types and noise kinds)\n\n| SNR dB | detect %% |\n|---|---|\n");
  for (std::size_t si = 0; si < 5; ++si) std::printf("| %.0f | %.1f |\n", snrs[si], 100.0 * snr_hit[si] / snr_n[si]);
  std::printf("\nOverall latency (onset to first siren decision): p50=%.2f s, p95=%.2f s, p99=%.2f s\n",
              pct(all_lat, 0.5), pct(all_lat, 0.95), pct(all_lat, 0.99));

  std::printf("\n## False alarms on negatives (siren label raised; %d x 10 s clips each)\n\n| negative | false-alarm %% |\n|---|---|\n", seeds * 3);
  for (auto nk : noises) {
    int fa = 0, n = seeds * 3;
    for (int s = 1; s <= n; ++s) fa += run_negative_noise(nk, static_cast<unsigned>(s));
    std::printf("| %s noise only | %.1f |\n", synth::noise_name(nk), 100.0 * fa / n);
  }
  {
    int fa = 0, n = seeds * 3;
    for (int s = 1; s <= n; ++s) {
      Detector det;
      synth::Rng r(static_cast<unsigned>(s));
      const auto h = synth::horn(kSr, 1.5, r.uni(350, 520));
      for (const auto& res : det.process(h)) if (res.label == Label::Siren) { ++fa; break; }
    }
    std::printf("| car horn (1.5 s, 350-520 Hz) | %.1f |\n", 100.0 * fa / n);
  }
  if (f) std::fclose(f);
  return 0;
}
