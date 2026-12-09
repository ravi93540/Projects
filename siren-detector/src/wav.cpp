#include "siren/wav.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <fstream>
#include <iterator>

namespace siren {

namespace {
uint16_t rd16(const std::vector<char>& b, std::size_t o) {
  return static_cast<uint16_t>(static_cast<uint8_t>(b[o]) | (static_cast<uint8_t>(b[o + 1]) << 8));
}
uint32_t rd32(const std::vector<char>& b, std::size_t o) {
  return static_cast<uint32_t>(rd16(b, o)) | (static_cast<uint32_t>(rd16(b, o + 2)) << 16);
}
void wr16(std::ofstream& f, uint16_t v) { f.put(char(v & 0xFF)); f.put(char(v >> 8)); }
void wr32(std::ofstream& f, uint32_t v) { wr16(f, uint16_t(v & 0xFFFF)); wr16(f, uint16_t(v >> 16)); }
}  // namespace

bool read_wav(const std::string& path, Wav& out, std::string& err) {
  std::ifstream f(path, std::ios::binary);
  if (!f) { err = "cannot open " + path; return false; }
  std::vector<char> b((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
  if (b.size() < 12 || std::memcmp(b.data(), "RIFF", 4) != 0 || std::memcmp(b.data() + 8, "WAVE", 4) != 0) {
    err = "not a RIFF/WAVE file";
    return false;
  }
  uint16_t fmt = 0, ch = 0, bits = 0;
  uint32_t sr = 0;
  bool have_fmt = false;
  std::size_t data_off = 0, data_len = 0;
  bool have_data = false;
  std::size_t pos = 12;
  while (pos + 8 <= b.size()) {
    const char* id = b.data() + pos;
    const std::size_t size = rd32(b, pos + 4);
    const std::size_t body = pos + 8;
    if (std::memcmp(id, "fmt ", 4) == 0 && body + 16 <= b.size()) {
      fmt = rd16(b, body);
      ch = rd16(b, body + 2);
      sr = rd32(b, body + 4);
      bits = rd16(b, body + 14);
      if (fmt == 0xFFFE && size >= 26 && body + 26 <= b.size()) fmt = rd16(b, body + 24);
      have_fmt = true;
    } else if (std::memcmp(id, "data", 4) == 0) {
      data_off = body;
      data_len = std::min(size, b.size() - body);
      have_data = true;
      break;
    }
    pos = body + size + (size & 1);
  }
  if (!have_fmt || !have_data || ch == 0) { err = "missing fmt/data chunk"; return false; }
  const bool pcm = (fmt == 1 && (bits == 16 || bits == 24));
  const bool flt = (fmt == 3 && bits == 32);
  if (!pcm && !flt) { err = "unsupported WAV format (need PCM16/24 or float32)"; return false; }

  const std::size_t bps = bits / 8;
  const std::size_t frames = data_len / (bps * ch);
  out.sample_rate = static_cast<int>(sr);
  out.samples.assign(frames, 0.0f);
  for (std::size_t i = 0; i < frames; ++i) {
    double acc = 0.0;
    for (std::size_t c = 0; c < ch; ++c) {
      const std::size_t o = data_off + (i * ch + c) * bps;
      double v = 0.0;
      if (fmt == 3) {
        float x; std::uint32_t u = rd32(b, o); std::memcpy(&x, &u, 4); v = x;
      } else if (bits == 16) {
        v = static_cast<int16_t>(rd16(b, o)) / 32768.0;
      } else {
        int32_t s = (static_cast<uint8_t>(b[o]) | (static_cast<uint8_t>(b[o + 1]) << 8) |
                     (static_cast<int8_t>(b[o + 2]) << 16));
        v = s / 8388608.0;
      }
      acc += v;
    }
    out.samples[i] = static_cast<float>(acc / ch);
  }
  return true;
}

bool write_wav(const std::string& path, const std::vector<float>& s, int sr, std::string& err) {
  std::ofstream f(path, std::ios::binary);
  if (!f) { err = "cannot write " + path; return false; }
  const uint32_t data_bytes = static_cast<uint32_t>(s.size() * 2);
  f.write("RIFF", 4); wr32(f, 36 + data_bytes); f.write("WAVE", 4);
  f.write("fmt ", 4); wr32(f, 16); wr16(f, 1); wr16(f, 1);
  wr32(f, static_cast<uint32_t>(sr)); wr32(f, static_cast<uint32_t>(sr) * 2); wr16(f, 2); wr16(f, 16);
  f.write("data", 4); wr32(f, data_bytes);
  for (float x : s) {
    const double c = std::max(-1.0, std::min(1.0, static_cast<double>(x)));
    wr16(f, static_cast<uint16_t>(static_cast<int16_t>(std::lround(c * 32767.0))));
  }
  return static_cast<bool>(f);
}

std::vector<float> resample(const std::vector<float>& in, int from, int to) {
  if (from == to || in.empty()) return in;
  std::vector<float> src = in;
  if (from > to) {  // crude anti-alias: moving average over the decimation ratio
    const int w = std::max(1, static_cast<int>(std::lround(double(from) / to)));
    if (w > 1) {
      std::vector<float> f(src.size());
      double acc = 0.0;
      for (std::size_t i = 0; i < src.size(); ++i) {
        acc += src[i];
        if (i >= std::size_t(w)) acc -= src[i - w];
        f[i] = static_cast<float>(acc / std::min<std::size_t>(i + 1, w));
      }
      src.swap(f);
    }
  }
  const double ratio = double(from) / to;
  const std::size_t n = static_cast<std::size_t>(src.size() / ratio);
  std::vector<float> out(n);
  for (std::size_t i = 0; i < n; ++i) {
    const double p = i * ratio;
    const std::size_t i0 = static_cast<std::size_t>(p);
    const std::size_t i1 = std::min(i0 + 1, src.size() - 1);
    const double fr = p - i0;
    out[i] = static_cast<float>(src[i0] * (1.0 - fr) + src[i1] * fr);
  }
  return out;
}

}  // namespace siren
