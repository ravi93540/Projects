// gen_signal: write synthetic test audio (siren / horn / noise), optionally mixed at a given SNR.
//   gen_signal --type wail|yelp|hilo|horn|white|pink|babble [--dur 8] [--noise white|pink|babble]
//              [--snr 5] [--seed 1] -o out.wav
#include <cstdio>
#include <cstdlib>
#include <string>

#include "siren/synth.hpp"
#include "siren/wav.hpp"

using namespace siren;

static synth::NoiseKind parse_noise(const std::string& s) {
  return s == "white" ? synth::NoiseKind::White : (s == "babble" ? synth::NoiseKind::Babble : synth::NoiseKind::Pink);
}

int main(int argc, char** argv) {
  std::string type = "wail", noise, out = "out.wav";
  double dur = 8.0, snr = 10.0;
  unsigned seed = 1;
  for (int i = 1; i < argc; ++i) {
    const std::string a = argv[i];
    auto next = [&]() -> std::string { return i + 1 < argc ? argv[++i] : ""; };
    if (a == "--type") type = next();
    else if (a == "--dur") dur = std::atof(next().c_str());
    else if (a == "--noise") noise = next();
    else if (a == "--snr") snr = std::atof(next().c_str());
    else if (a == "--seed") seed = static_cast<unsigned>(std::atoi(next().c_str()));
    else if (a == "-o") out = next();
    else { std::fprintf(stderr, "unknown arg %s\n", a.c_str()); return 2; }
  }
  const int sr = 16000;
  std::vector<float> y;
  if (type == "wail") y = synth::wail(sr, dur);
  else if (type == "yelp") y = synth::yelp(sr, dur);
  else if (type == "hilo") y = synth::hilo(sr, dur);
  else if (type == "horn") y = synth::horn(sr, dur);
  else if (type == "white" || type == "pink" || type == "babble") y = synth::make_noise(parse_noise(type), sr, dur, seed);
  else { std::fprintf(stderr, "unknown type %s\n", type.c_str()); return 2; }
  if (!noise.empty()) y = synth::mix_at_snr(y, synth::make_noise(parse_noise(noise), sr, dur, seed), snr);
  std::string err;
  if (!write_wav(out, y, sr, err)) { std::fprintf(stderr, "%s\n", err.c_str()); return 1; }
  std::printf("wrote %s (%.1f s, %s%s)\n", out.c_str(), dur, type.c_str(), noise.empty() ? "" : (" + " + noise + " noise").c_str());
  return 0;
}
