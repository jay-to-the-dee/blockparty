// Copyright 2026, Mic Analyzer contributors. GPL-3.0-or-later.
#include "zoomview.h"

#include <QGraphicsProxyWidget>
#include <QGraphicsScene>
#include <QResizeEvent>

ZoomView::ZoomView(QWidget* inner, QWidget* parent) : QGraphicsView(parent) {
  setScene(new QGraphicsScene(this));
  proxy_ = scene()->addWidget(inner);
  setFrameShape(QFrame::NoFrame);
  setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
  setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
  setAlignment(Qt::AlignLeft | Qt::AlignTop);
  setFocusPolicy(Qt::NoFocus);  // keys belong to the main window
  // Behind the analyzer (it has a maximum width) show the window colour.
  setBackgroundRole(QPalette::Window);
  viewport()->setBackgroundRole(QPalette::Window);
  setBackgroundBrush(Qt::NoBrush);
  // Crisp blocks: no smoothing when magnified.
  setRenderHint(QPainter::SmoothPixmapTransform, false);
  setRenderHint(QPainter::Antialiasing, false);
  setOptimizationFlags(QGraphicsView::DontSavePainterState);
  setViewportUpdateMode(QGraphicsView::MinimalViewportUpdate);
  setMinimumSize(inner->minimumSize());
}

void ZoomView::setZoom(int zoom) {
  zoom = qBound(1, zoom, 8);
  if (zoom == zoom_) return;
  zoom_ = zoom;
  relayout();
}

void ZoomView::resizeEvent(QResizeEvent* e) {
  QGraphicsView::resizeEvent(e);
  relayout();
}

void ZoomView::relayout() {
  const QSize vs = viewport()->size();
  // Round up so the magnified widget always covers the whole view.
  const QSizeF inner((vs.width() + zoom_ - 1) / zoom_, (vs.height() + zoom_ - 1) / zoom_);
  proxy_->setGeometry(QRectF(QPointF(0, 0), inner));
  scene()->setSceneRect(QRectF(QPointF(0, 0), inner));
  setTransform(QTransform::fromScale(zoom_, zoom_));
  // The transform can leave a scroll offset behind; pin the top-left.
  centerOn(inner.width() / 2.0, inner.height() / 2.0);
}
