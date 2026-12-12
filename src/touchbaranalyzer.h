// Copyright 2026, Mic Analyzer contributors. GPL-3.0-or-later.
#pragma once

#include <QImage>
#include <QObject>
#include <QString>
#include <functional>
#include <memory>

#include "engines/engine_fwd.h"

class QWidget;
namespace Analyzer {
class Base;
}

// A second, never-shown copy of the chosen analyzer, drawn into images on
// demand: the MacBook Touch Bar shows these. It follows the analyzer type,
// framerate and psychedelic setting the right-click menu saves.
class TouchBarAnalyzer : public QObject {
  Q_OBJECT

 public:
  explicit TouchBarAnalyzer(EngineBase* engine, QObject* parent = nullptr);
  ~TouchBarAnalyzer() override;

  // Re-read the analyzer settings; rebuilds the analyzer if they changed.
  void sync();
  int framerate() const { return framerate_; }
  // Nyanalyzer Cat, Rainbow Dash and the Sonogram draw their newest content
  // at the right-hand end, so they belong at the right of the Touch Bar.
  bool anchoredRight() const {
    return type_ == QLatin1String("Sonogram") || type_.startsWith(QLatin1String("Rainbow::"));
  }

  // Advance one frame and draw it, size in points at the given scale.
  QImage frame(const QSize& size, qreal scale);

 private:
  EngineBase* engine_;
  std::unique_ptr<QWidget> host_;
  Analyzer::Base* analyzer_ = nullptr;
  std::function<void()> next_frame_;
  QString type_ = "-";
  QString theme_;
  bool psychedelic_ = false;
  int framerate_ = 25;
};
