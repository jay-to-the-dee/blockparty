// Copyright 2026, Blockparty contributors. GPL-3.0-or-later.
#include "resampler.h"

#include <algorithm>
#include <numbers>

void Resampler::reset(int in_rate, int out_rate) {
  passthrough_ = in_rate <= 0 || out_rate <= 0 || in_rate == out_rate;
  n_in_ = 0;
  pos_ = 0;
  if (passthrough_) return;

  step_ = static_cast<double>(in_rate) / out_rate;
  // Cutoff, as a fraction of the input's Nyquist frequency: a little below
  // the lower of the two rates' Nyquist frequencies.
  const double fc = std::min(1.0, static_cast<double>(out_rate) / in_rate) * 0.92;
  half_ = static_cast<int>(std::ceil(16.0 / fc));
  const int len = 2 * half_;

  // Row p holds the weights for an output p/kPhases of the way between two
  // inputs; tap j sits at input offset k = j - half_ + 1 from the earlier one.
  table_.assign(static_cast<size_t>(kPhases + 1) * len, 0.0f);
  const double pi = std::numbers::pi;
  for (int p = 0; p <= kPhases; ++p) {
    const double frac = static_cast<double>(p) / kPhases;
    double sum = 0;
    for (int j = 0; j < len; ++j) {
      const double u = frac - (j - half_ + 1);        // distance in inputs
      const double x = fc * u;
      const double sinc = x == 0 ? 1.0 : std::sin(pi * x) / (pi * x);
      const double w = u / half_;                      // Blackman window
      const double win =
          std::abs(w) >= 1 ? 0.0 : 0.42 + 0.5 * std::cos(pi * w) + 0.08 * std::cos(2 * pi * w);
      const double h = fc * sinc * win;
      table_[static_cast<size_t>(p) * len + j] = static_cast<float>(h);
      sum += h;
    }
    // Unity gain at every phase, so steady sound doesn't ripple.
    for (int j = 0; j < len; ++j) table_[static_cast<size_t>(p) * len + j] /= static_cast<float>(sum);
  }
  hist_l_.assign(len, 0.0f);
  hist_r_.assign(len, 0.0f);
  // Start where a full window of (silent) history is behind the first output.
  pos_ = 0;
}

void Resampler::compute(float* l, float* r) const {
  const int len = 2 * half_;
  const int64_t i0 = static_cast<int64_t>(pos_);
  const double fpos = (pos_ - static_cast<double>(i0)) * kPhases;
  const int p = std::min(kPhases - 1, static_cast<int>(fpos));
  const float a = static_cast<float>(fpos - p);
  const float* row0 = &table_[static_cast<size_t>(p) * len];
  const float* row1 = row0 + len;
  float sl = 0, sr = 0;
  for (int j = 0; j < len; ++j) {
    const int64_t i = i0 + j - half_ + 1;  // input index of this tap
    const float w = row0[j] + (row1[j] - row0[j]) * a;
    if (i < 0) continue;                   // before the first input: silence
    const size_t slot = static_cast<size_t>(i % len);
    sl += hist_l_[slot] * w;
    sr += hist_r_[slot] * w;
  }
  *l = sl;
  *r = sr;
}
