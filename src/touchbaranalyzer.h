// Copyright 2026, Blockparty contributors. GPL-3.0-or-later.
#pragma once

#include <QImage>
#include <QList>
#include <QObject>
#include <QPair>
#include <QString>
#include <functional>
#include <memory>

#include "engines/engine_fwd.h"

class QWidget;
namespace Analyzer {
class Base;
}

// A second, never-shown copy of an analyzer, drawn into images on demand: the
// MacBook Touch Bar shows these. It follows the framerate and psychedelic
// setting the right-click menu saves, and the window's analyzer type unless
// the Touch Bar has one of its own (kSettingsType).
class TouchBarAnalyzer : public QObject {
  Q_OBJECT

 public:
  explicit TouchBarAnalyzer(EngineBase* engine, QObject* parent = nullptr);
  ~TouchBarAnalyzer() override;

  // Settings key for the Touch Bar's own analyzer: a class name as in the
  // Analyzer/type setting, or empty for the same as the window.
  static const char* kSettingsType;
  // Every analyzer it can show: class name and (translated) menu name.
  static QList<QPair<QString, QString>> types();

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
