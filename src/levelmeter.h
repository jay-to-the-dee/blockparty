// LevelMeter: a segmented stereo peak meter in the block analyzer's style.
// Copyright 2026, Mic Analyzer contributors. GPL-3.0-or-later.
#pragma once

#include <QElapsedTimer>
#include <QWidget>

class LevelMeter : public QWidget {
  Q_OBJECT

 public:
  explicit LevelMeter(QWidget* parent = nullptr);

  // Linear peak levels (0..1) since the last call. Call at a steady rate.
  void setPeaks(float left, float right);
  // No input: blank the meter.
  void reset();

  QSize sizeHint() const override { return QSize(170, 15); }
  QSize minimumSizeHint() const override { return QSize(70, 11); }

 protected:
  void paintEvent(QPaintEvent*) override;

 private:
  struct Channel {
    float shown_db = kFloorDb;  // falls back slowly after a peak
    float hold_db = kFloorDb;   // peak-hold marker
    qint64 hold_until = 0;      // ms
  };
  static constexpr float kFloorDb = -60.f;
  static constexpr float kFallDbPerSec = 24.f;
  static constexpr int kHoldMs = 1500;
  static constexpr int kClipMs = 2000;

  void step(Channel& c, float peak, float dt, qint64 now);

  Channel ch_[2];
  QElapsedTimer clock_;
  qint64 last_ = 0;
  qint64 clip_until_ = 0;
};
