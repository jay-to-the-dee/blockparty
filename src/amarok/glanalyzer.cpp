// Copyright 2004, Adam Pigg <adam@piggz.co.uk> (Amarok 1.4, GLAnalyzer)
// Copyright 2026, Mic Analyzer contributors: QPainter port.
// GPL-2.0-or-later (original), used here under GPL-3.0-or-later.
//
// Ported from Amarok 1.4.10 src/analyzers/glanalyzer.cpp. The original drew
// each cube in one flat colour with the depth buffer on; here each cube's
// faces are sorted back to front instead, which looks the same. It ran on a
// 15 ms timer and its motion is per frame, so frames are stepped at 15 ms.
#include "glanalyzer.h"

#include <QMouseEvent>
#include <algorithm>

using GlPort::Blend;
using GlPort::Rgba;

const char* GLAnalyzer::kName = QT_TRANSLATE_NOOP("AnalyzerContainer", "3D Bars (Amarok)");

namespace {
// The unit cube's faces, as the original's drawCube() lists them.
const float kFaces[6][4][3] = {
    {{0, 1, 0}, {1, 1, 0}, {1, 1, 1}, {0, 1, 1}},  // top
    {{0, 0, 0}, {1, 0, 0}, {1, 1, 0}, {0, 1, 0}},  // front
    {{1, 0, 0}, {1, 0, 1}, {1, 1, 1}, {1, 1, 0}},  // right
    {{0, 0, 0}, {0, 0, 1}, {0, 1, 1}, {0, 1, 0}},  // left
    {{0, 0, 0}, {1, 0, 0}, {1, 0, 1}, {0, 0, 1}},  // bottom
    {{0, 0, 1}, {1, 0, 1}, {1, 1, 1}, {0, 1, 1}},  // back
};
// drawFrame() hands its 30 vertices to GL_LINES, which pairs them up.
const float kFrame[30][3] = {
    {0, 1, 0}, {1, 1, 0}, {1, 1, 1}, {0, 1, 1}, {0, 1, 0}, {0, 0, 0}, {1, 0, 0}, {1, 1, 0},
    {0, 1, 0}, {0, 0, 0}, {1, 0, 0}, {1, 0, 1}, {1, 1, 1}, {1, 1, 0}, {1, 0, 0}, {0, 0, 0},
    {0, 0, 1}, {0, 1, 1}, {0, 1, 0}, {0, 0, 0}, {0, 0, 0}, {1, 0, 0}, {1, 0, 1}, {0, 0, 1},
    {0, 0, 0}, {0, 0, 1}, {1, 0, 1}, {1, 1, 1}, {0, 1, 1}, {0, 0, 1},
};
}  // namespace

GLAnalyzer::GLAnalyzer(QWidget* parent)
    : GLBase(parent, 1600), oldy_(32, -10.0f), peaks_(32) {}

void GLAnalyzer::resized(const QSize&) {
  canvas_.projection.setToIdentity();
  canvas_.projection.ortho(-16.0f, 16.0f, -10.0f, 10.0f, -50.0f, 100.0f);
}

void GLAnalyzer::frame(const Analyzer::Scope& s) {
  pending_ = std::min(pending_ + tick(), 0.15);
  if (pending_ < 0.015) return;
  while (pending_ >= 0.015) {
    pending_ -= 0.015;
    step(s);
  }
}

void GLAnalyzer::cube(const QMatrix4x4& m, const Rgba& c) {
  for (const auto& f : kFaces) {
    Face face{0, {}, c};
    for (const auto& v : f) {
      face.eye.push_back(m.map(QVector3D(v[0], v[1], v[2])));
      face.depth += face.eye.back().z() / 4;
    }
    faces_.push_back(std::move(face));
  }
}

void GLAnalyzer::step(const Analyzer::Scope& s) {
  if (s.size() < 32) return;
  const uint offset = s.size() == 64 ? 8 : 0;

  if (!dragging_) scene_.rotate(0.25f, 0.0f, 1.0f, 0.5f);  // rotate the scene
  faces_.clear();
  lines_.clear();
  drawFloor();
  if (++drawcount_ > 25) {
    drawcount_ = 0;
    peak_ = 0.0f;
  }
  for (uint i = 0; i < 32; ++i) peak_ = std::max(peak_, s[i]);
  // (The original divides by zero here in silence; keep the bars down.)
  const float mfactor = peak_ > 0 ? 20 / peak_ : 0;

  for (uint i = 0; i < 32; ++i) {
    const float x = -16.0f + i;
    float y = s[i + offset] * mfactor;
    y = std::clamp(y, 0.0f, 30.0f);
    if ((y - oldy_[i]) < -0.6f) y = oldy_[i] - 0.7f;  // going down too much
    if (y < 0.0f) y = 0.0f;
    oldy_[i] = y;

    Peak& pk = peaks_[i];
    if (oldy_[i] > pk.level) {
      pk.level = oldy_[i];
      pk.delay = 30;
    }
    if (pk.delay > 0) pk.delay--;
    if (pk.level > 1.0f && pk.delay <= 0) pk.level -= 0.4f;

    drawBar(x, y);
    drawPeak(x, pk.level);
  }

  // Depth testing, by drawing the faces back to front. (The faces are
  // already in eye space, so no further model-view transform.)
  std::stable_sort(faces_.begin(), faces_.end(),
                   [](const Face& a, const Face& b) { return a.depth < b.depth; });
  canvas_.modelview.setToIdentity();
  for (const Face& f : faces_) canvas_.polygon(f.eye, f.color, Blend::Opaque);
  for (const auto& l : lines_) canvas_.line(l.first, l.second, {0.0f, 0.0f, 1.0f});

  // paintGL(): fade everything towards dark blue, leaving trails.
  canvas_.fillAll({0.0f, 0.0f, 0.1f, 0.08f}, Blend::Alpha);
}

void GLAnalyzer::drawBar(float xPos, float height) {
  QMatrix4x4 m = scene_;
  m.translate(xPos, -10.0f, 0.0f);
  m.scale(1.0f, height, 3.0f);
  // The colour depends on the height of the bar.
  if (height > 0) cube(m, {(height / 40) + 0.5f, (height / 40) + 0.625f, 1.0f});
}

void GLAnalyzer::drawFloor() {
  QMatrix4x4 m = scene_;
  m.translate(-16.0f, -11.0f, -4.0f);
  m.scale(32.0f, 1.0f, 10.0f);
  cube(m, {0.5f, 0.625f, 1.0f});  // Amarok blue
  for (int i = 0; i + 1 < 30; i += 2)
    lines_.push_back({m.map(QVector3D(kFrame[i][0], kFrame[i][1], kFrame[i][2])),
                      m.map(QVector3D(kFrame[i + 1][0], kFrame[i + 1][1], kFrame[i + 1][2]))});
}

void GLAnalyzer::drawPeak(float xPos, float ypos) {
  QMatrix4x4 m = scene_;
  m.translate(xPos, ypos - 10.0f, 0.0f);
  m.scale(1.0f, 1.0f, 3.0f);
  cube(m, {1.0f, 0.0f, 0.0f});  // red
}

void GLAnalyzer::mousePressEvent(QMouseEvent* e) {
  if (e->button() != Qt::LeftButton) return e->ignore();
  dragging_ = true;
  dragged_ = false;
  press_ = last_ = e->position();
  e->accept();
}

void GLAnalyzer::mouseMoveEvent(QMouseEvent* e) {
  if (!dragging_ || !(e->buttons() & Qt::LeftButton)) return e->ignore();
  if (!dragged_ && (e->position() - press_).manhattanLength() < 4) return e->accept();
  dragged_ = true;
  const QPointF d = e->position() - last_;
  last_ = e->position();
  // Turn in screen space: across the window about the vertical axis, up and
  // down about the horizontal one, half a degree per pixel.
  QMatrix4x4 r;
  r.rotate(d.x() * 0.5f, 0, 1, 0);
  r.rotate(d.y() * 0.5f, 1, 0, 0);
  scene_ = r * scene_;
  e->accept();
}

void GLAnalyzer::mouseReleaseEvent(QMouseEvent* e) {
  if (e->button() != Qt::LeftButton || !dragging_) return e->ignore();
  dragging_ = false;
  // A drag is ours; a plain click goes on to the container.
  if (dragged_) e->accept(); else e->ignore();
}

// QWidget's default turns a double-click into a press; leave it to the
// container instead (full screen).
void GLAnalyzer::mouseDoubleClickEvent(QMouseEvent* e) { e->ignore(); }
