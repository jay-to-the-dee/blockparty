// Copyright 2026, Mic Analyzer contributors. GPL-3.0-or-later.
#include "glbase.h"

GLBase::GLBase(QWidget* parent, int max_width)
    : Analyzer::Base(parent, 7), max_width_(max_width) {
  clock_.start();
}

double GLBase::tick() { return clock_.restart() / 1000.0; }

void GLBase::analyze(QPainter& p, const Analyzer::Scope& s, bool new_frame) {
  QSize px = (QSizeF(size()) * devicePixelRatioF()).toSize();
  if (px.width() > max_width_)
    px = QSize(max_width_, qMax(1, px.height() * max_width_ / px.width()));
  if (px.isEmpty()) return;
  if (canvas_.size() != px) {
    canvas_.resize(px);
    resized(px);
  }
  if (new_frame) {
    canvas_.begin();
    frame(s);
    canvas_.end();
  }
  p.setRenderHint(QPainter::SmoothPixmapTransform, true);
  p.setCompositionMode(QPainter::CompositionMode_Source);
  p.drawImage(rect(), canvas_.image());
}
