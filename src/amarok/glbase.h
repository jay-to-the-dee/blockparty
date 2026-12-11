// Copyright 2026, Mic Analyzer contributors. GPL-3.0-or-later.
#pragma once

#include <QElapsedTimer>

#include "analyzers/analyzerbase.h"
#include "glport.h"

// Base for the Amarok 1.4 OpenGL analyzers as Clementine analyzers: each
// new frame is drawn into a canvas (capped at max_width device pixels; the
// soft ones need no more), which is then scaled into the widget.
class GLBase : public Analyzer::Base {
  Q_OBJECT

 protected:
  GLBase(QWidget* parent, int max_width);

  // The canvas was (re)sized, in pixels: the old resizeGL().
  virtual void resized(const QSize& px) = 0;
  // Draw one new frame on the canvas (already begun).
  virtual void frame(const Analyzer::Scope& s) = 0;

  void analyze(QPainter& p, const Analyzer::Scope& s, bool new_frame) final;
  // Seconds since the last call (the originals used gettimeofday()).
  double tick();

  GlPort::Canvas canvas_;

 private:
  int max_width_;
  QElapsedTimer clock_;
};
