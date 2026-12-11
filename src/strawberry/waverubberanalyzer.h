// Copyright 2024, Gustavo L Conte <suporte@gu.pro.br> (Strawberry, WaveRubber)
// GPL-3.0-or-later.
//
// Strawberry Music Player's WaveRubber analyzer, moved onto Clementine's
// Analyzer::Base: the waveform itself (no transform), coloured by amplitude.
#pragma once

#include <QPixmap>

#include "analyzers/analyzerbase.h"

class WaveRubberAnalyzer : public Analyzer::Base {
  Q_OBJECT

 public:
  Q_INVOKABLE explicit WaveRubberAnalyzer(QWidget* parent);

  static const char* kName;

 protected:
  void resizeEvent(QResizeEvent* e) override;
  void analyze(QPainter& p, const Analyzer::Scope& s, bool new_frame) override;
  void transform(Analyzer::Scope& scope) override;
  void demo(QPainter& p) override;

 private:
  QPixmap createPixmap(const QSize& size) const;

  QPixmap canvas_;
};
