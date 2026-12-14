// Copyright 2026, Blockparty contributors. GPL-3.0-or-later.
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
  for (QObject* o : inner->children()) hookAnalyzer(o);
  inner->installEventFilter(this);  // and analyzers made later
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
  // The widget always covers the whole viewport (see relayout()) and paints
  // its own background, so the viewport needn't fill it first each frame.
  viewport()->setAutoFillBackground(false);
  viewport()->setAttribute(Qt::WA_OpaquePaintEvent);
  setBackgroundBrush(Qt::NoBrush);
  // Crisp blocks: no smoothing when magnified.
  setRenderHint(QPainter::SmoothPixmapTransform, false);
  setRenderHint(QPainter::Antialiasing, false);
  setOptimizationFlags(QGraphicsView::DontSavePainterState);
  setViewportUpdateMode(QGraphicsView::MinimalViewportUpdate);
  setMinimumSize(inner->minimumSize().width(), kMinAnalyzerHeight);
}

void ZoomView::setZoom(int zoom) {
  zoom = qBound(1, zoom, 8);
  if (zoom == zoom_) return;
  zoom_ = zoom;
  setMinimumHeight(kMinAnalyzerHeight * zoom_);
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
  // As Qt does for ordinary widgets: the event goes to the widget under the
  // pointer (an analyzer, which may handle drags), and up to its parents
  // (the container, with the menus) for as long as it is ignored. A widget
  // that takes a press gets the rest of that drag.
  const QPointF pos = mapToScene(e->position().toPoint());
  QWidget* target = grabber_;
  if (!target) target = inner_->childAt(pos.toPoint());
  if (!target) target = inner_;
  bool accepted = false;
  for (QWidget* w = target; w && !accepted; w = (w == inner_ ? nullptr : w->parentWidget())) {
    const QPointF local = w == inner_ ? pos : w->mapFrom(inner_, pos);
    QMouseEvent m(e->type(), local, e->globalPosition(), e->button(), e->buttons(),
                  e->modifiers(), e->pointingDevice());
    QCoreApplication::sendEvent(w, &m);
    accepted = m.isAccepted();
    if (accepted && e->type() == QEvent::MouseButtonPress) grabber_ = w;
  }
  if (e->type() == QEvent::MouseButtonRelease && e->buttons() == Qt::NoButton) grabber_ = nullptr;
  e->setAccepted(accepted);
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

// Every analyzer paints its whole rectangle, so nothing beneath it needs
// painting: telling Qt saves a pass over every pixel of it per frame, which
// adds up at Retina sizes. Its frame timer is watched too, so other widgets
// can repaint in the same pass rather than flushing the window again.
void ZoomView::hookAnalyzer(QObject* o) {
  if (!o->isWidgetType() || !o->inherits("Analyzer::Base")) return;
  static_cast<QWidget*>(o)->setAttribute(Qt::WA_OpaquePaintEvent);
  o->installEventFilter(this);
}

bool ZoomView::eventFilter(QObject* o, QEvent* e) {
  if (o == inner_ && e->type() == QEvent::ChildAdded)
    hookAnalyzer(static_cast<QChildEvent*>(e)->child());
  else if (o != inner_ && e->type() == QEvent::Paint)
    painted_ = true;
  else if (o != inner_ && e->type() == QEvent::Timer) {
    emit frameTick();
    // The analyzer is about to call update(). Once a widget in the scene has
    // changed its minimum size (the Bar analyzer does on every resize), Qt
    // stops passing that widget's updates on to the view, and its frames
    // never show. An analyzer that ticked without painting gets its
    // rectangle repainted through the proxy from then on; the others aren't
    // touched, as a second request would cost them a second repaint.
    // (Two missed frames in a row count as a stall; every 64th frame of a
    // stalled analyzer goes without the help, to see if it still needs it,
    // e.g. after frames missed while the window was covered.)
    if (o != last_ticked_) {
      last_ticked_ = o;
      stalled_ = nullptr;
      missed_ = 0;
    } else if (!painted_) {
      if (++missed_ >= 2) stalled_ = o;
    } else {
      missed_ = 0;
      if (probing_) stalled_ = nullptr;  // painted on its own: no help needed
    }
    probing_ = stalled_ && ++ticks_ % 64 == 0;
    if (stalled_ && !probing_) proxy_->update(static_cast<QWidget*>(o)->geometry());
    painted_ = false;
  }
  return QGraphicsView::eventFilter(o, e);
}
