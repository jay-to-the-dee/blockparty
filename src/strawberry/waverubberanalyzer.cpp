// Copyright 2024, Gustavo L Conte <suporte@gu.pro.br> (Strawberry, WaveRubber)
// GPL-3.0-or-later.
//
// From Strawberry's src/analyzer/waverubberanalyzer.cpp; the drawing is
// unchanged, only the base-class names differ.
#include "waverubberanalyzer.h"

#include <QColor>
#include <QPainter>
#include <QResizeEvent>

const char* WaveRubberAnalyzer::kName =
    QT_TRANSLATE_NOOP("AnalyzerContainer", "WaveRubber (Strawberry)");

WaveRubberAnalyzer::WaveRubberAnalyzer(QWidget* parent)
    : Analyzer::Base(parent, 9) {}

// Strawberry's AnalyzerBase::CreatePixmap: a pixmap at the screen's pixel
// density.
QPixmap WaveRubberAnalyzer::createPixmap(const QSize& size) const {
  const qreal dpr = devicePixelRatioF();
  QPixmap pixmap(size * dpr);
  pixmap.setDevicePixelRatio(dpr);
  return pixmap;
}

void WaveRubberAnalyzer::resizeEvent(QResizeEvent* e) {
  Q_UNUSED(e)

  // The same background color as for the frames, the analyzer shows the
  // canvas while paused.
  canvas_ = createPixmap(size());
  canvas_.fill(palette().color(QPalette::Window));
}

void WaveRubberAnalyzer::analyze(QPainter& p, const Analyzer::Scope& s,
                                 bool new_frame) {
  if (!new_frame || (engine_ && engine_->state() == Engine::Paused)) {
    p.drawPixmap(0, 0, canvas_);
    return;
  }

  // Clear the canvas, it's only allocated again when the size changed, not
  // for every frame.
  if (canvas_.deviceIndependentSize().toSize() != size() ||
      canvas_.devicePixelRatio() != devicePixelRatioF()) {
    canvas_ = createPixmap(size());
  }
  canvas_.fill(palette().color(QPalette::Window));

  QPainter canvas_painter(&canvas_);

  const QColor highlight_color = palette().color(QPalette::Highlight);

  const float* amplitude_data = s.data();

  const int mid_y = height() / 4;
  const size_t num_samples = s.size();

  const float x_scale =
      static_cast<float>(width()) / static_cast<float>(num_samples);
  float prev_y = static_cast<float>(mid_y);

  // Draw the waveform
  for (size_t i = 0; i < num_samples; ++i) {
    // Normalize amplitude to 0-1 range
    const float color_factor = amplitude_data[i] / 2.0F + 0.5F;
    const int rgb_value =
        qBound(0, static_cast<int>(255 - color_factor * 255), 255);
    // Blend blue and green with highlight color from the palette based on
    // amplitude
    canvas_painter.setPen(
        QColor(rgb_value, highlight_color.green(), highlight_color.blue()));

    const int x = static_cast<int>(static_cast<float>(i) * x_scale);
    const int y = static_cast<int>(static_cast<float>(mid_y) -
                                   (s[i] * static_cast<float>(mid_y)));

    canvas_painter.drawLine(
        x, static_cast<int>(prev_y + static_cast<float>(mid_y)),
        static_cast<int>(static_cast<float>(x) + x_scale), y + mid_y);
    prev_y = static_cast<float>(y);
  }

  canvas_painter.end();
  p.drawPixmap(0, 0, canvas_);
}

void WaveRubberAnalyzer::transform(Analyzer::Scope& scope) {
  // No need transformation for waveform analyzer
  Q_UNUSED(scope);
}

void WaveRubberAnalyzer::demo(QPainter& p) {
  analyze(p, Analyzer::Scope(static_cast<size_t>(fht_->size()), 0),
          new_frame_);
}
