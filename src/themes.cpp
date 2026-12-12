// Copyright 2026, Mic Analyzer contributors. GPL-3.0-or-later.
#include "themes.h"

#include <QCoreApplication>
#include <QStyle>
#include <QStyleFactory>

namespace {

QColor mix(const QColor& a, const QColor& b, qreal t) {
  return QColor::fromRgbF(a.redF() + (b.redF() - a.redF()) * t,
                          a.greenF() + (b.greenF() - a.greenF()) * t,
                          a.blueF() + (b.blueF() - a.blueF()) * t);
}

}  // namespace

const QList<Theme>& Themes::all() {
  static const QList<Theme> themes = {
      // Clementine's look: Qt Fusion's own palette.
      {"classic", QT_TRANSLATE_NOOP("Themes", "Classic"), QColor(0xef, 0xef, 0xef),
       QColor(0x30, 0x8c, 0xc6)},
      {"dark", QT_TRANSLATE_NOOP("Themes", "Dark"), QColor(0x35, 0x35, 0x35),
       QColor(0x2a, 0x82, 0xda)},
      // Clementine's "Use Psychedelic Colors", on Classic's background, where
      // its colours (worked out around mid-grey) show best.
      {"psychedelic", QT_TRANSLATE_NOOP("Themes", "Psychedelic"), QColor(0xef, 0xef, 0xef),
       QColor(0x30, 0x8c, 0xc6), true},
      // A hi-fi's vacuum fluorescent display.
      {"vfd", QT_TRANSLATE_NOOP("Themes", "Hi-Fi Display"), QColor(0x02, 0x12, 0x14),
       QColor(0x3d, 0xf2, 0xe0)},
      {"amber", QT_TRANSLATE_NOOP("Themes", "Amber Terminal"), QColor(0x14, 0x0c, 0x00),
       QColor(0xff, 0xb0, 0x00)},
      {"phosphor", QT_TRANSLATE_NOOP("Themes", "Green Phosphor"), QColor(0x03, 0x10, 0x05),
       QColor(0x39, 0xff, 0x6a)},
      {"synthwave", QT_TRANSLATE_NOOP("Themes", "Synthwave"), QColor(0x1d, 0x0b, 0x36),
       QColor(0xff, 0x3c, 0xac)},
      {"ultraviolet", QT_TRANSLATE_NOOP("Themes", "Ultraviolet"), QColor(0x10, 0x05, 0x24),
       QColor(0xa8, 0x6b, 0xff)},
      {"deepsea", QT_TRANSLATE_NOOP("Themes", "Deep Sea"), QColor(0x03, 0x1b, 0x2d),
       QColor(0x1f, 0xc8, 0xdc)},
      {"sunset", QT_TRANSLATE_NOOP("Themes", "Sunset"), QColor(0x2b, 0x0f, 0x14),
       QColor(0xff, 0x7a, 0x3d)},
      {"forest", QT_TRANSLATE_NOOP("Themes", "Forest"), QColor(0x10, 0x1e, 0x13),
       QColor(0x8c, 0xd4, 0x6a)},
      {"mono", QT_TRANSLATE_NOOP("Themes", "Monochrome"), QColor(0x00, 0x00, 0x00),
       QColor(0xf2, 0xf2, 0xf2)},
      // Light ones, like Classic.
      {"paper", QT_TRANSLATE_NOOP("Themes", "Paper & Ink"), QColor(0xf3, 0xec, 0xdc),
       QColor(0xb3, 0x26, 0x1e)},
      {"rose", QT_TRANSLATE_NOOP("Themes", "Rose"), QColor(0xfb, 0xee, 0xf1),
       QColor(0xd6, 0x33, 0x6c)},
  };
  return themes;
}

const Theme& Themes::byId(const QString& id) {
  for (const Theme& t : all())
    if (t.id == id) return t;
  return all().front();
}

QString Theme::name() const { return QCoreApplication::translate("Themes", label); }

QPalette Theme::palette() const {
  QStyle* fusion = QStyleFactory::create("Fusion");
  QPalette p = fusion->standardPalette();
  delete fusion;
  if (id == "classic" || id == "psychedelic") return p;  // exactly Clementine's

  const QColor text = isDark() ? mix(QColor(0xe6, 0xe6, 0xe6), highlight, 0.15)
                               : mix(QColor(0x20, 0x20, 0x20), highlight, 0.15);
  const QColor up = isDark() ? Qt::white : Qt::black;
  p.setColor(QPalette::Window, window);
  p.setColor(QPalette::WindowText, text);
  p.setColor(QPalette::Base, mix(window, isDark() ? Qt::black : Qt::white, 0.35));
  p.setColor(QPalette::AlternateBase, window);
  p.setColor(QPalette::Text, text);
  p.setColor(QPalette::Button, mix(window, up, isDark() ? 0.10 : 0.04));
  p.setColor(QPalette::ButtonText, text);
  p.setColor(QPalette::Light, mix(window, up, 0.25));
  p.setColor(QPalette::Midlight, mix(window, highlight, 0.30));
  p.setColor(QPalette::Mid, mix(window, up, 0.18));
  p.setColor(QPalette::Dark, mix(window, isDark() ? Qt::black : up, 0.45));
  p.setColor(QPalette::Shadow, Qt::black);
  p.setColor(QPalette::Highlight, highlight);
  p.setColor(QPalette::HighlightedText, highlight.lightnessF() > 0.6 ? Qt::black : Qt::white);
  p.setColor(QPalette::PlaceholderText, mix(window, text, 0.55));
  p.setColor(QPalette::ToolTipBase, mix(window, up, 0.12));
  p.setColor(QPalette::ToolTipText, text);
  return p;
}
