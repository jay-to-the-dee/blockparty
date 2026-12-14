// Copyright 2026, Blockparty contributors. GPL-3.0-or-later.
#pragma once

#include <QGraphicsView>

class QGraphicsProxyWidget;

// Shows one widget magnified by a whole-number factor, with nearest-pixel
// scaling: the widget is laid out at 1/zoom of the view's size and every
// pixel drawn zoom times as big. Used for the "Size" setting, so Clementine's
// 4x2 blocks can become 8x4 or 12x6 at once, without touching their code or
// the rest of the window. Mouse events (the right-click menu, double-click
// for full screen) go straight to the widget, not through the scene, and its
// menus stay ordinary popup windows rather than items in the scene.
class ZoomView : public QGraphicsView {
  Q_OBJECT

 public:
  // Amarok 1.4's player window drew its analyzers 56 px tall: below that
  // they have too few rows to read. The view keeps at least that many
  // analyzer pixels, so at 2x it is at least 112 px tall.
  static constexpr int kMinAnalyzerHeight = 56;

  ZoomView(QWidget* inner, QWidget* parent = nullptr);
  void setZoom(int zoom);
  int zoom() const { return zoom_; }

 signals:
  // An analyzer in the view is about to start a new frame.
  void frameTick();

 protected:
  bool eventFilter(QObject* o, QEvent* e) override;
  void resizeEvent(QResizeEvent* e) override;
  void mousePressEvent(QMouseEvent* e) override;
  void mouseReleaseEvent(QMouseEvent* e) override;
  void mouseDoubleClickEvent(QMouseEvent* e) override;
  void mouseMoveEvent(QMouseEvent* e) override;
  void wheelEvent(QWheelEvent* e) override;

 private:
  void relayout();
  void hookAnalyzer(QObject* o);
  void forward(QMouseEvent* e);

  QWidget* inner_;
  QWidget* grabber_ = nullptr;  // the widget that took the last button press

  QGraphicsProxyWidget* proxy_;
  // Stalled-analyzer detection (see eventFilter).
  QObject* last_ticked_ = nullptr;
  QObject* stalled_ = nullptr;
  bool painted_ = true;
  bool probing_ = false;
  int missed_ = 0;
  unsigned ticks_ = 0;
  int zoom_ = 1;
};
