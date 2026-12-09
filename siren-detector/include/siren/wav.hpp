#pragma once
#include <string>
#include <vector>

namespace siren {

struct Wav {
  int sample_rate = 0;
  std::vector<float> samples;  // mono, [-1, 1]
};

// Reads PCM16 / PCM24 / float32 WAV, down-mixes to mono.
bool read_wav(const std::string& path, Wav& out, std::string& err);
// Writes mono 16-bit PCM WAV.
bool write_wav(const std::string& path, const std::vector<float>& samples, int sample_rate,
               std::string& err);

// Simple resampler (box-filter anti-alias when down-sampling + linear interpolation).
std::vector<float> resample(const std::vector<float>& in, int from_rate, int to_rate);

}  // namespace siren
