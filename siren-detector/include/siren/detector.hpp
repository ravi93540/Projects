#pragma once
#include <complex>
#include <cstddef>
#include <deque>
#include <vector>

namespace siren {

enum class Label { None, Siren, Horn };
enum class SirenType { Unknown, Wail, Yelp, HiLo };

const char* label_name(Label l);
const char* type_name(SirenType t);

struct Config {
  int sample_rate = 16000;
  std::size_t frame_size = 512;  // 32 ms, must be a power of two
  std::size_t hop = 128;         // 8 ms

  // Spectral peak search band (Hz)
  double band_lo = 350.0;
  double band_hi = 2000.0;
  int peak_halfwidth_bins = 3;   // energy around the peak counts as "tonal"

  // Per-frame gating
  double tonal_thresh = 0.50;    // peak energy / band energy
  double min_level_db = -60.0;   // frame RMS in dBFS (tonality is level-independent; real mics can be quiet)

  // Siren decision (long window)
  double window_sec = 2.0;
  double siren_min_active = 0.80;     // fraction of frames with a tonal peak
  double siren_min_range_hz = 150.0;  // p90 - p10 of the peak-frequency track
  int hilo_min_jumps = 2;             // step changes in track => hi-lo
  double yelp_min_rate_hz = 1.5;      // sweep rate separating wail / yelp

  // Horn / steady tone decision (short window)
  double horn_window_sec = 1.0;
  double horn_min_active = 0.85;
  double horn_max_range_hz = 50.0;

  double hop_sec() const { return static_cast<double>(hop) / sample_rate; }
};

struct Result {
  double time_s = 0.0;  // end time of the analysed frame
  Label label = Label::None;
  SirenType type = SirenType::Unknown;
  double confidence = 0.0;
  double peak_hz = 0.0;
  double tonality = 0.0;
};

// Streaming detector: push audio in arbitrary chunk sizes, get one Result per hop.
class Detector {
 public:
  explicit Detector(Config cfg = Config());
  std::vector<Result> process(const float* samples, std::size_t n);
  std::vector<Result> process(const std::vector<float>& v) { return process(v.data(), v.size()); }
  void reset();
  const Config& config() const { return cfg_; }

 private:
  struct FrameInfo { bool active = false; double freq = 0.0; double tonality = 0.0; };
  struct Track {
    std::size_t nactive = 0;
    double active_frac = 0.0, mean_tonality = 0.0, range = 0.0;
    int crossings = 0, jumps = 0;
  };
  FrameInfo analyze(const float* x);
  bool summarize(std::size_t len, Track& t) const;
  Result evaluate(double t) const;

  Config cfg_;
  std::vector<double> win_, mag2_;
  std::vector<std::complex<double>> fbuf_;
  std::size_t lo_bin_ = 0, hi_bin_ = 0, long_frames_ = 0, short_frames_ = 0;
  std::vector<float> buf_;
  std::deque<FrameInfo> hist_;
  std::size_t frames_ = 0;
};

struct AlertEvent {
  double time_s = 0.0;
  bool on = false;
  Label label = Label::None;
  SirenType type = SirenType::Unknown;
  double confidence = 0.0;
  double peak_hz = 0.0;
};

// Debounce: an alert turns ON after `on_sec` of consistent detections, OFF after `off_sec` of silence.
class AlertGate {
 public:
  explicit AlertGate(double hop_sec, double on_sec = 0.5, double off_sec = 1.5);
  bool step(const Result& r, AlertEvent& ev);  // true when an event was emitted
  Label state() const { return current_; }

 private:
  Label current_ = Label::None, cand_ = Label::None;
  int count_ = 0, on_n_, off_n_;
};

}  // namespace siren
