// Copyright 2026, Mic Analyzer contributors. GPL-3.0-or-later.
#include "zoomview.h"

#include <QCoreApplication>
#include <QGraphicsProxyWidget>
#include <QGraphicsScene>
#include <QMenu>
#include <QMouseEvent>
#include <QResizeEvent>
#include <QWheelEvent>

ZoomView::ZoomView(QWidget* inner, QWidget* parent) : QGraphicsView(parent), inner_(inner) {
  setScene(new QGraphicsScene(this));
  // Qt pulls the popups of a widget in a scene into the scene as well, where
  // they would be magnified and fight over the mouse. Owned by this view,
  // the widget's menus stay real popup windows.
  for (QMenu* m : inner->findChildren<QMenu*>(Qt::FindDirectChildrenOnly))
    m->setParent(this, m->windowFlags());
  proxy_ = scene()->addWidget(inner);
  // The scene gets no mouse input; forward() hands it to the widget instead.
  setInteractive(false);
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

void ZoomView::forward(QMouseEvent* e) {
  QMouseEvent m(e->type(), mapToScene(e->position().toPoint()), e->globalPosition(),
                e->button(), e->buttons(), e->modifiers(), e->pointingDevice());
  QCoreApplication::sendEvent(inner_, &m);
  e->setAccepted(m.isAccepted());
}

void ZoomView::mousePressEvent(QMouseEvent* e) { forward(e); }
void ZoomView::mouseReleaseEvent(QMouseEvent* e) { forward(e); }
void ZoomView::mouseDoubleClickEvent(QMouseEvent* e) { forward(e); }
void ZoomView::mouseMoveEvent(QMouseEvent* e) { forward(e); }

void ZoomView::wheelEvent(QWheelEvent* e) {
  QWheelEvent w(mapToScene(e->position().toPoint()), e->globalPosition(), e->pixelDelta(),
                e->angleDelta(), e->buttons(), e->modifiers(), e->phase(), e->inverted(),
                e->source(), e->pointingDevice());
  QCoreApplication::sendEvent(inner_, &w);
  e->setAccepted(w.isAccepted());
}
