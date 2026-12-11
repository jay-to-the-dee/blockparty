// Copyright 2004, Enrico Ros (Amarok 1.4, GLAnalyzer2)
// Copyright 2026, Mic Analyzer contributors: QPainter port.
// GPL-2.0-or-later (original), used here under GPL-3.0-or-later.
#pragma once

#include "glbase.h"

// Amarok's swirls: two counter-rotating swirl textures and three glowing dots
// that swell with the music's energy; in silence a slow blue pulse.
class GLAnalyzer2 : public GLBase {
  Q_OBJECT

 public:
  Q_INVOKABLE explicit GLAnalyzer2(QWidget* parent);
  static const char* kName;

  // Which swirl textures to draw (Mic Analyzer): "original" (Amarok's 128 px
  // ones), "upscaled" (a 4x AI upscale of those) or "redrawn" (repainted at
  // 1024 px by tools/make-swirls.py; the default). Kept in the settings and
  // picked up by every Swirls analyzer on its next frame.
  static QString textureSet();
  static void setTextureSet(const QString& set);

 protected:
  void resized(const QSize& px) override;
  void frame(const Analyzer::Scope& s) override;
  void demo(QPainter& p) override;  // the original's paused()

 private:
  void drawDot(float x, float y, float size, const QImage& tinted_dot);
  void drawFullDot(const QImage& tinted_dot);
  void drawSwirl(const QImage& tex, float rot, float scale, qreal opacity);

  struct ShowProperties {
    bool paused = true;
    double dT = 0;
    double pauseTimer = 0;
    float rotDegrees = 0;
  } show;
  struct FrameProperties {
    float energy = 0;
    float dEnergy = 0;
    float meanBand = 0;
    float rotDegrees = 0;
    bool silence = true;
  } frame_;

  void loadTextures();

  QImage w1_, w2_;
  int loaded_generation_ = -1;
  QImage green_, red_, blue_, pause_;  // the dot texture in each colour
  float unitX = 0, unitY = 0;
};
