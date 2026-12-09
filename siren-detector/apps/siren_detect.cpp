// siren_detect: detect emergency-vehicle sirens / horns in a WAV file or a live PCM stream.
//   siren_detect clip.wav [--expect siren|horn|none]
//   <pcm source> | siren_detect --stdin        (raw signed 16-bit little-endian, mono, 16 kHz)
#include <cstdio>
#include <cstring>
#include <iostream>
#include <string>
#include <vector>

#include "siren/detector.hpp"
#include "siren/wav.hpp"

using namespace siren;

namespace {
struct Summary { bool siren = false, horn = false; bool debug = false; unsigned n = 0; };

void handle(const std::vector<Result>& rs, AlertGate& gate, Summary& sum) {
  AlertEvent ev;
  for (const auto& r : rs) {
    if (sum.debug && (sum.n++ % 31) == 0) {  // ~4 lines per second
      std::printf("  t=%6.2fs  peak=%5.0f Hz  tonality=%.2f %s  -> %s\n", r.time_s, r.peak_hz, r.tonality,
                  r.tonality >= 0.5 ? "(tonal)" : "       ", label_name(r.label));
      std::fflush(stdout);
    }
    if (!gate.step(r, ev)) continue;
    if (ev.on) {
      (ev.label == Label::Siren ? sum.siren : sum.horn) = true;
      std::printf("[%7.2fs] ALERT ON  %-5s %-5s conf=%.2f f=%6.0f Hz\n", ev.time_s, label_name(ev.label),
                  ev.label == Label::Siren ? type_name(ev.type) : "-", ev.confidence, ev.peak_hz);
    } else {
      std::printf("[%7.2fs] ALERT OFF %s\n", ev.time_s, label_name(ev.label));
    }
    std::fflush(stdout);
  }
}
}  // namespace

int main(int argc, char** argv) {
  std::string path, expect;
  bool use_stdin = false, debug = false;
  for (int i = 1; i < argc; ++i) {
    const std::string a = argv[i];
    if (a == "--stdin") use_stdin = true;
    else if (a == "--expect" && i + 1 < argc) expect = argv[++i];
    else if (a == "--debug") debug = true;
    else if (a == "-h" || a == "--help") {
      std::puts("usage: siren_detect <file.wav> [--expect siren|horn|none] [--debug]\n"
                "       <pcm s16le mono 16k> | siren_detect --stdin [--debug]");
      return 0;
    } else path = a;
  }
  if (!use_stdin && path.empty()) { std::fputs("error: give a WAV file or --stdin (see --help)\n", stderr); return 2; }

  Config cfg;
  Detector det(cfg);
  AlertGate gate(cfg.hop_sec());
  Summary sum;
  sum.debug = debug;

  if (use_stdin) {
    std::vector<int16_t> raw(2048);
    std::vector<float> chunk;
    std::size_t got;
    while ((got = std::fread(raw.data(), sizeof(int16_t), raw.size(), stdin)) > 0) {
      chunk.resize(got);
      for (std::size_t i = 0; i < got; ++i) chunk[i] = raw[i] / 32768.0f;
      handle(det.process(chunk), gate, sum);
    }
  } else {
    Wav w;
    std::string err;
    if (!read_wav(path, w, err)) { std::fprintf(stderr, "error: %s\n", err.c_str()); return 2; }
    const auto x = resample(w.samples, w.sample_rate, cfg.sample_rate);
    for (std::size_t off = 0; off < x.size(); off += 4096)
      handle(det.process(x.data() + off, std::min<std::size_t>(4096, x.size() - off)), gate, sum);
    std::printf("summary: siren=%s horn=%s (%.1f s audio)\n", sum.siren ? "yes" : "no", sum.horn ? "yes" : "no",
                x.size() / double(cfg.sample_rate));
  }

  if (expect.empty()) return 0;
  const bool ok = (expect == "siren" && sum.siren) || (expect == "horn" && sum.horn && !sum.siren) ||
                  (expect == "none" && !sum.siren && !sum.horn);
  if (!ok) std::fprintf(stderr, "expectation '%s' not met\n", expect.c_str());
  return ok ? 0 : 1;
}
