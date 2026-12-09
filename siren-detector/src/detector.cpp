#include "siren/detector.hpp"

#include <algorithm>
#include <cmath>
#include <stdexcept>

#include "siren/fft.hpp"

namespace siren {

namespace {
constexpr double kPi = 3.14159265358979323846;
double clamp01(double x) { return x < 0 ? 0 : (x > 1 ? 1 : x); }

std::vector<double> median5(const std::vector<double>& v) {
  if (v.size() < 5) return v;
  std::vector<double> o(v.size());
  for (std::size_t i = 0; i < v.size(); ++i) {
    const std::size_t a = i < 2 ? 0 : i - 2, b = std::min(v.size() - 1, i + 2);
    double w[5] = {0, 0, 0, 0, 0};
    std::size_t m = 0;
    for (std::size_t k = a; k <= b; ++k) {  // insertion sort into w
      double x = v[k];
      std::size_t j = m++;
      while (j > 0 && w[j - 1] > x) { w[j] = w[j - 1]; --j; }
      w[j] = x;
    }
    o[i] = w[m / 2];
  }
  return o;
}

double percentile(std::vector<double> v, double p) {
  std::sort(v.begin(), v.end());
  return v[static_cast<std::size_t>(std::lround(p * (v.size() - 1)))];
}
}  // namespace

const char* label_name(Label l) {
  switch (l) { case Label::Siren: return "siren"; case Label::Horn: return "horn"; default: return "none"; }
}
const char* type_name(SirenType t) {
  switch (t) { case SirenType::Wail: return "wail"; case SirenType::Yelp: return "yelp";
               case SirenType::HiLo: return "hi-lo"; default: return "-"; }
}

Detector::Detector(Config cfg) : cfg_(cfg) {
  if (!is_pow2(cfg_.frame_size)) throw std::invalid_argument("frame_size must be a power of two");
  if (cfg_.hop == 0 || cfg_.hop > cfg_.frame_size) throw std::invalid_argument("bad hop");
  win_.resize(cfg_.frame_size);
  for (std::size_t i = 0; i < cfg_.frame_size; ++i)
    win_[i] = 0.5 - 0.5 * std::cos(2.0 * kPi * i / cfg_.frame_size);  // periodic Hann
  fbuf_.resize(cfg_.frame_size);
  mag2_.resize(cfg_.frame_size / 2 + 1);
  const double bin_hz = double(cfg_.sample_rate) / cfg_.frame_size;
  lo_bin_ = static_cast<std::size_t>(std::ceil(cfg_.band_lo / bin_hz));
  hi_bin_ = std::min(static_cast<std::size_t>(std::floor(cfg_.band_hi / bin_hz)), cfg_.frame_size / 2 - 1);
  long_frames_ = static_cast<std::size_t>(std::ceil(cfg_.window_sec / cfg_.hop_sec()));
  short_frames_ = static_cast<std::size_t>(std::ceil(cfg_.horn_window_sec / cfg_.hop_sec()));
}

void Detector::reset() { buf_.clear(); hist_.clear(); frames_ = 0; }

Detector::FrameInfo Detector::analyze(const float* x) {
  const std::size_t n = cfg_.frame_size;
  double e = 0.0;
  for (std::size_t i = 0; i < n; ++i) {
    e += double(x[i]) * x[i];
    fbuf_[i] = std::complex<double>(x[i] * win_[i], 0.0);
  }
  FrameInfo fi;
  const double level_db = 20.0 * std::log10(std::sqrt(e / n) + 1e-12);
  if (level_db < cfg_.min_level_db) return fi;

  fft(fbuf_);
  for (std::size_t k = 0; k <= n / 2; ++k) mag2_[k] = std::norm(fbuf_[k]);

  double band = 0.0;
  std::size_t pk = lo_bin_;
  for (std::size_t k = lo_bin_; k <= hi_bin_; ++k) {
    band += mag2_[k];
    if (mag2_[k] > mag2_[pk]) pk = k;
  }
  if (band <= 0.0) return fi;

  const std::size_t hw = static_cast<std::size_t>(cfg_.peak_halfwidth_bins);
  const std::size_t a = pk > hw ? pk - hw : 0, b = std::min(pk + hw, n / 2);
  double pe = 0.0;
  for (std::size_t k = a; k <= b; ++k) pe += mag2_[k];
  fi.tonality = std::min(1.0, pe / band);

  double delta = 0.0;  // parabolic interpolation on log-magnitude
  if (pk > 0 && pk < n / 2 && mag2_[pk - 1] > 0 && mag2_[pk + 1] > 0 && mag2_[pk] > 0) {
    const double l = std::log(mag2_[pk - 1]), c = std::log(mag2_[pk]), r = std::log(mag2_[pk + 1]);
    const double den = l - 2 * c + r;
    if (den < 0) delta = std::max(-0.5, std::min(0.5, 0.5 * (l - r) / den));
  }
  fi.freq = (pk + delta) * double(cfg_.sample_rate) / n;
  fi.active = fi.tonality >= cfg_.tonal_thresh;
  return fi;
}

bool Detector::summarize(std::size_t len, Track& t) const {
  if (hist_.size() < len) return false;
  std::vector<double> f;
  double ton = 0.0;
  for (std::size_t i = hist_.size() - len; i < hist_.size(); ++i) {
    if (hist_[i].active) { f.push_back(hist_[i].freq); ton += hist_[i].tonality; }
  }
  t = Track();
  t.nactive = f.size();
  t.active_frac = double(f.size()) / len;
  if (f.size() < 10) return true;
  t.mean_tonality = ton / f.size();

  const auto m = median5(f);
  t.range = percentile(m, 0.9) - percentile(m, 0.1);
  double mean = 0.0;
  for (double x : m) mean += x;
  mean /= m.size();

  const double thr = 0.25 * t.range;
  int state = 0;
  for (double x : m) {
    if (x > mean + thr) { if (state == -1) ++t.crossings; state = 1; }
    else if (x < mean - thr) { if (state == 1) ++t.crossings; state = -1; }
  }
  for (std::size_t i = 1; i < m.size(); ++i) {
    if (t.range <= 0 || std::fabs(m[i] - m[i - 1]) <= 0.4 * t.range) continue;
    // A ~2x (octave) jump means the peak moved between a harmonic and the fundamental, not that the
    // siren switched tones; real hi-lo sirens alternate by a much smaller ratio.
    const double ratio = m[i] > m[i - 1] ? m[i] / m[i - 1] : m[i - 1] / m[i];
    if (ratio > 1.75 && ratio < 2.3) continue;
    ++t.jumps;
  }
  return true;
}

Result Detector::evaluate(double t) const {
  Result r;
  r.time_s = t;
  r.peak_hz = hist_.back().active ? hist_.back().freq : 0.0;
  r.tonality = hist_.back().tonality;

  Track lt;
  if (summarize(long_frames_, lt) && lt.active_frac >= cfg_.siren_min_active &&
      lt.range >= cfg_.siren_min_range_hz) {
    r.label = Label::Siren;
    if (lt.jumps >= cfg_.hilo_min_jumps) r.type = SirenType::HiLo;
    else {
      const double rate = lt.crossings / 2.0 / cfg_.window_sec;
      r.type = rate >= cfg_.yelp_min_rate_hz ? SirenType::Yelp : SirenType::Wail;
    }
    r.confidence = clamp01(lt.active_frac / 0.9) * clamp01(lt.mean_tonality / 0.5);
    return r;
  }
  Track st;
  if (summarize(short_frames_, st) && st.active_frac >= cfg_.horn_min_active &&
      st.range <= cfg_.horn_max_range_hz) {
    r.label = Label::Horn;
    r.confidence = clamp01(st.active_frac) * clamp01(st.mean_tonality / 0.5);
  }
  return r;
}

std::vector<Result> Detector::process(const float* x, std::size_t n) {
  std::vector<Result> out;
  buf_.insert(buf_.end(), x, x + n);
  std::size_t pos = 0;
  while (buf_.size() - pos >= cfg_.frame_size) {
    hist_.push_back(analyze(&buf_[pos]));
    if (hist_.size() > long_frames_) hist_.pop_front();
    pos += cfg_.hop;
    ++frames_;
    const double t = ((frames_ - 1) * cfg_.hop + cfg_.frame_size) / double(cfg_.sample_rate);
    out.push_back(evaluate(t));
  }
  buf_.erase(buf_.begin(), buf_.begin() + static_cast<std::ptrdiff_t>(pos));
  return out;
}

AlertGate::AlertGate(double hop_sec, double on_sec, double off_sec)
    : on_n_(std::max(1, static_cast<int>(std::lround(on_sec / hop_sec)))),
      off_n_(std::max(1, static_cast<int>(std::lround(off_sec / hop_sec)))) {}

bool AlertGate::step(const Result& r, AlertEvent& ev) {
  if (r.label == current_) { cand_ = current_; count_ = 0; return false; }
  if (r.label == cand_) ++count_; else { cand_ = r.label; count_ = 1; }
  const int need = (cand_ == Label::None) ? off_n_ : on_n_;
  if (count_ < need) return false;
  ev = AlertEvent();
  ev.time_s = r.time_s;
  ev.on = (cand_ != Label::None);
  ev.label = ev.on ? cand_ : current_;
  ev.type = r.type;
  ev.confidence = r.confidence;
  ev.peak_hz = r.peak_hz;
  current_ = cand_;
  count_ = 0;
  return true;
}

}  // namespace siren
