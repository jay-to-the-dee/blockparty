// Copyright 2026, Mic Analyzer contributors. GPL-3.0-or-later.
#include "levelmeter.h"

#include <QPainter>
#include <algorithm>
#include <cmath>

namespace {
constexpr float kAmberDb = -9.f;
constexpr float kRedDb = -3.f;
constexpr float kClipLinear = 0.999f;  // 32735/32767, i.e. at the int16 rail

float toDb(float linear) {
  return linear > 0.f ? 20.f * std::log10(linear) : -120.f;
}
}  // namespace

LevelMeter::LevelMeter(QWidget* parent) : QWidget(parent) {
  setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Fixed);
  setAttribute(Qt::WA_OpaquePaintEvent);
  clock_.start();
  reset();
}

void LevelMeter::reset() {
  ch_[0] = ch_[1] = Channel();
  clip_until_ = 0;
  setToolTip(tr("Level after gain: no input"));
  update();
}

void LevelMeter::step(Channel& c, float peak, float dt, qint64 now) {
  const float db = std::max(kFloorDb, toDb(peak));
  c.shown_db = std::max(db, c.shown_db - kFallDbPerSec * dt);
  if (db >= c.hold_db || now >= c.hold_until) {
    c.hold_db = db;
    c.hold_until = now + kHoldMs;
  }
}

void LevelMeter::setPeaks(float left, float right) {
  const qint64 now = clock_.elapsed();
  const float dt = last_ ? (now - last_) / 1000.f : 0.f;
  last_ = now;
  step(ch_[0], left, dt, now);
  step(ch_[1], right, dt, now);
  if (std::max(left, right) >= kClipLinear) clip_until_ = now + kClipMs;

  auto fmt = [](float db) {
    return db <= kFloorDb ? QStringLiteral("below −60") : QString::number(qRound(db));
  };
  setToolTip(tr("Level after gain (peak hold): L %1 dB, R %2 dB%3")
                 .arg(fmt(ch_[0].hold_db), fmt(ch_[1].hold_db),
                      now < clip_until_ ? tr(" · clipping") : QString()));
  update();
}

void LevelMeter::paintEvent(QPaintEvent*) {
  QPainter p(this);
  const QColor bg = palette().color(QPalette::Window);
  const QColor off = bg.darker(112);  // the block analyzer's unlit blocks
  const QColor blue = palette().color(QPalette::Highlight);
  const QColor amber(0xe0, 0x9a, 0x1e);
  const QColor red(0xd8, 0x30, 0x30);
  p.fillRect(rect(), bg);

  // Clip light on the right, then segments filling the rest.
  const int clip_w = 6, gap = 1, seg_w = 3;
  const int meter_w = width() - clip_w - 3;
  const int segs = std::max(1, (meter_w + gap) / (seg_w + gap));
  const int row_h = std::max(2, (height() - gap) / 2);
  const qint64 now = clock_.elapsed();

  auto segDb = [&](int i) {  // the level at which segment i lights
    return kFloorDb + (i + 1) * (0.f - kFloorDb) / segs;
  };
  auto colourFor = [&](float db) {
    return db > kRedDb ? red : db > kAmberDb ? amber : blue;
  };

  for (int c = 0; c < 2; ++c) {
    const int y = c * (row_h + gap);
    const Channel& ch = ch_[c];
    const int hold_seg =
        ch.hold_db > kFloorDb
            ? std::clamp(int((ch.hold_db - kFloorDb) / (0.f - kFloorDb) * segs) - 1, 0, segs - 1)
            : -1;
    for (int i = 0; i < segs; ++i) {
      const float db = segDb(i);
      const bool lit = ch.shown_db >= db - 1e-3f;
      const QColor col = (lit || i == hold_seg) ? colourFor(db) : off;
      p.fillRect(i * (seg_w + gap), y, seg_w, row_h, col);
    }
  }

  const QRect clip(width() - clip_w, 0, clip_w, 2 * row_h + gap);
  p.fillRect(clip, now < clip_until_ ? red : off);
}
