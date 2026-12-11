// Copyright 2026, Mic Analyzer contributors. GPL-3.0-or-later.
#pragma once

#include <QGraphicsView>

class QGraphicsProxyWidget;

// Shows one widget magnified by a whole-number factor, with nearest-pixel
// scaling: the widget is laid out at 1/zoom of the view's size and every
// pixel drawn zoom times as big. Used for the "Size" setting, so Clementine's
// 4x2 blocks can become 8x4 or 12x6 at once, without touching their code or
// the rest of the window. Mouse events (the right-click menu, double-click
// for full screen) reach the widget as usual.
class ZoomView : public QGraphicsView {
  Q_OBJECT

 public:
  ZoomView(QWidget* inner, QWidget* parent = nullptr);
  void setZoom(int zoom);
  int zoom() const { return zoom_; }

 protected:
  void resizeEvent(QResizeEvent* e) override;

 private:
  void relayout();

  QGraphicsProxyWidget* proxy_;
  int zoom_ = 1;
};
