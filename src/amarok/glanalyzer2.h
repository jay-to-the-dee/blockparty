// Copyright 2004, Enrico Ros (Amarok 1.4, GLAnalyzer2)
// Copyright 2026, Blockparty contributors: QPainter port.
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

  // Blockparty: draw the 4x upscale of Amarok's swirl textures instead of
  // the ones redrawn at 1024 px (the --swirls-upscaled option). Set it before
  // any Swirls analyzer is made.
  static void setUpscaled(bool on);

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


  QImage w1_, w2_;
  QImage green_, red_, blue_, pause_;  // the dot texture in each colour
  float unitX = 0, unitY = 0;
};
