// Resampler: streaming stereo sample-rate conversion for the analyzers.
// Copyright 2026, Blockparty contributors. GPL-3.0-or-later.
//
// Clementine's analyzers read the newest 512 frames and assume 44.1 kHz audio
// (what its music played at). A device running at 48, 96 or 192 kHz squeezes
// the spectrum to the left, so MicEngine converts every input to 44.1 kHz
// first. Windowed-sinc interpolation from a table of filter phases: when the
// rate drops, the filter cuts below the new Nyquist frequency, so ultrasonic
// content fades out instead of folding back into the picture.
#pragma once

#include <cmath>
#include <cstdint>
#include <vector>

class Resampler {
 public:
  // Starts afresh converting from in_rate to out_rate (Hz).
  void reset(int in_rate, int out_rate);
  bool passthrough() const { return passthrough_; }

  // Takes one input frame; calls out(left, right) for each output frame it
  // completes (none, one or several). (Not "emit": Qt defines that as an
  // empty macro, which would silently swallow the call.)
  template <class Out>
  void push(float l, float r, Out&& out) {
    if (passthrough_) {
      out(l, r);
      return;
    }
    const int len = 2 * half_;
    // Each frame is stored twice, len apart, so that the newest len frames are
    // always in one piece for compute().
    const size_t slot = static_cast<size_t>(n_in_ % len);
    hist_l_[slot] = hist_l_[slot + len] = l;
    hist_r_[slot] = hist_r_[slot + len] = r;
    ++n_in_;
    // An output at input position pos needs inputs up to floor(pos) + half.
    while (static_cast<int64_t>(pos_) + half_ <= n_in_ - 1) {
      float a, b;
      compute(&a, &b);
      out(a, b);
      pos_ += step_;
    }
    // Keep the position small, so the double never loses precision.
    if (n_in_ > (int64_t(1) << 40)) {
      const int64_t shift = (n_in_ / len - 1) * len;
      n_in_ -= shift;
      pos_ -= static_cast<double>(shift);
    }
  }

 private:
  void compute(float* l, float* r) const;

  static constexpr int kPhases = 256;
  bool passthrough_ = true;
  int half_ = 0;      // taps on each side of the output position (multiple of 4)
  double step_ = 1;   // input samples per output sample
  double pos_ = 0;    // position of the next output, in input samples
  int64_t n_in_ = 0;  // input frames taken so far
  std::vector<float> table_;  // (kPhases + 1) rows of 2 * half_ weights
  std::vector<float> hist_l_, hist_r_;  // 4 * half_ each, see push()
};
