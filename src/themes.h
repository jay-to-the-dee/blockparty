// Copyright 2026, Mic Analyzer contributors. GPL-3.0-or-later.
//
// The colour themes in the Colours list. The analyzers take their colours
// from the palette: Window behind them, Highlight for the blocks and bars.
// "Psychedelic" also turns on Clementine's frequency-driven colours.
#pragma once

#include <QColor>
#include <QList>
#include <QPalette>
#include <QString>

struct Theme {
  QString id;
  const char* label;  // translated in the "Themes" context
  QColor window;      // behind the analyzer (and the window)
  QColor highlight;   // the analyzer itself
  bool psychedelic = false;

  bool isDark() const { return window.lightnessF() < 0.5; }
  QPalette palette() const;
  QString name() const;  // translated label
};

namespace Themes {
const QList<Theme>& all();
// The theme with this id, or Classic.
const Theme& byId(const QString& id);
}  // namespace Themes
