// Copyright 2004, Enrico Ros (Amarok 1.4, GLAnalyzer3)
// Copyright 2026, Mic Analyzer contributors: QPainter port.
// GPL-2.0-or-later (original), used here under GPL-3.0-or-later.
#pragma once

#include <random>
#include <vector>

#include "glbase.h"

// Amarok's bouncing balls: sixteen balls bounce between two paddles that the
// music kicks, between a floor and ceiling; the camera rolls on the beat and
// a grid flashes past when the energy drops.
class GLAnalyzer3 : public GLBase {
  Q_OBJECT

 public:
  Q_INVOKABLE explicit GLAnalyzer3(QWidget* parent);
  ~GLAnalyzer3() override;
  static const char* kName;

 protected:
  void resized(const QSize& px) override;
  void frame(const Analyzer::Scope& s) override;
  void demo(QPainter& p) override;  // the original's paused()

 private:
  struct Ball;
  struct Paddle;

  void drawDot3s(float x, float y, float z, float size, const float color[3]);
  void drawHFace(float y);
  void drawScrollGrid(float scroll, const float color[4]);
  void renderPaddle(const Paddle& p);

  struct ShowProperties {
    double dT = 0;
    float colorK = 0;
    float gridScrollK = 0;
    float gridEnergyK = 0;
    float camRot = 0;
    float camRoll = 0;
    float peakEnergy = 1;
  } show;
  struct FrameProperties {
    bool silence = true;
    float energy = 0;
    float dEnergy = 0;
  } frame_;

  static const int NUMBER_OF_BALLS = 16;
  std::vector<Ball*> balls;
  Paddle *leftPaddle, *rightPaddle;
  float unitX = 0, unitY = 0;
  QImage ballTexture_, gridTexture_;
};
