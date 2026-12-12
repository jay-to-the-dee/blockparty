// Copyright 2004, Adam Pigg <adam@piggz.co.uk> (Amarok 1.4, GLAnalyzer)
// Copyright 2026, Blockparty contributors: QPainter port.
// GPL-2.0-or-later (original), used here under GPL-3.0-or-later.
#pragma once

#include <vector>

#include "glbase.h"

// Amarok's "3D bars": 32 bars and red peak blocks on a floor, in a slowly
// tumbling orthographic scene that leaves fading trails.
class GLAnalyzer : public GLBase {
  Q_OBJECT

 public:
  Q_INVOKABLE explicit GLAnalyzer(QWidget* parent);
  static const char* kName;

 protected:
  void resized(const QSize& px) override;
  void frame(const Analyzer::Scope& s) override;
  // Blockparty addition: drag with the left button to turn the scene; it
  // carries on turning from there when let go. A click without a drag still
  // reaches the container (menu, double-click for full screen).
  void mousePressEvent(QMouseEvent* e) override;
  void mouseMoveEvent(QMouseEvent* e) override;
  void mouseReleaseEvent(QMouseEvent* e) override;
  void mouseDoubleClickEvent(QMouseEvent* e) override;

 private:
  struct Peak {
    float level = 0;
    int delay = 0;
  };
  struct Face {
    float depth;
    std::vector<QVector3D> eye;
    GlPort::Rgba color;
    int layer = 0;  // drawn in layer order, then back to front
  };

  void step(const Analyzer::Scope& s);  // one of the original 15 ms frames
  void draw();  // the last step's scene
  // Adds the cube's faces that face the camera; returns whether its top does.
  bool cube(const QMatrix4x4& m, const GlPort::Rgba& c, int layer = 0);
  void drawBar(float x, float height);
  void drawPeak(float x, float y);
  void drawFloor();

  std::vector<float> oldy_;
  std::vector<Peak> peaks_;
  std::vector<Face> faces_;  // this step's cubes, drawn back to front
  std::vector<std::pair<QVector3D, QVector3D>> lines_;
  QMatrix4x4 scene_;  // the accumulated rotation
  float peak_ = 0;
  int drawcount_ = 0;
  double pending_ = 0;  // seconds not yet stepped
  bool dragging_ = false, dragged_ = false;
  QPointF press_, last_;
};
