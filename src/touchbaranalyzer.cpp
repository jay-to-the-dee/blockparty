// Copyright 2026, Blockparty contributors. GPL-3.0-or-later.
#include "touchbaranalyzer.h"

#include <QCoreApplication>
#include <QPainter>
#include <QSettings>
#include <QWidget>

#include "analyzers/analyzercontainer.h"
#include "analyzers/baranalyzer.h"
#include "analyzers/blockanalyzer.h"
#include "analyzers/boomanalyzer.h"
#include "analyzers/rainbowanalyzer.h"
#include "analyzers/sonogram.h"
#include "analyzers/turbine.h"
#include "amarok/glanalyzer.h"
#include "amarok/glanalyzer2.h"
#include "amarok/glanalyzer3.h"
#include "strawberry/waverubberanalyzer.h"
#include "themes.h"

namespace {

// Clementine's analyzers only start a new frame on their own timer, which
// runs while they are on screen. This copy is never shown, so it is stepped
// by hand instead, one frame per image.
template <class T>
class Driven : public T {
 public:
  explicit Driven(QWidget* parent) : T(parent) {}
  void nextFrame() { this->new_frame_ = true; }
};

template <class T>
Analyzer::Base* make(const QString& type, QWidget* host, std::function<void()>* next) {
  if (type != QLatin1String(T::staticMetaObject.className())) return nullptr;
  auto* a = new Driven<T>(host);
  *next = [a] { a->nextFrame(); };
  return a;
}

template <class T>
QPair<QString, QString> entry() {
  return {QString::fromLatin1(T::staticMetaObject.className()),
          QCoreApplication::translate("AnalyzerContainer", T::kName)};
}

}  // namespace

const char* TouchBarAnalyzer::kSettingsType = "window/touchBarAnalyzer";

QList<QPair<QString, QString>> TouchBarAnalyzer::types() {
  // The order of the window's right-click menu.
  return {entry<BarAnalyzer>(),     entry<BlockAnalyzer>(),
          entry<BoomAnalyzer>(),    entry<Sonogram>(),
          entry<TurbineAnalyzer>(), entry<GLAnalyzer>(),
          entry<GLAnalyzer2>(),     entry<GLAnalyzer3>(),
          entry<WaveRubberAnalyzer>(), entry<Rainbow::NyanCatAnalyzer>(),
          entry<Rainbow::RainbowDashAnalyzer>()};
}

TouchBarAnalyzer::TouchBarAnalyzer(EngineBase* engine, QObject* parent)
    : QObject(parent), engine_(engine), host_(new QWidget) {
  // The Touch Bar is black, so the blocks go on black rather than on
  // Clementine's light grey.
  host_->setAttribute(Qt::WA_DontShowOnScreen);
  sync();
}

TouchBarAnalyzer::~TouchBarAnalyzer() = default;

void TouchBarAnalyzer::sync() {
  QSettings s;
  // The Touch Bar is black, so the analyzer goes on black rather than on the
  // theme's background, in the theme's colour.
  const Theme& theme = Themes::byId(s.value("window/theme", "classic").toString());
  if (theme.id != theme_) {
    theme_ = theme.id;
    QPalette p = theme.palette();
    p.setColor(QPalette::Window, Qt::black);
    p.setColor(QPalette::Base, Qt::black);
    p.setColor(QPalette::WindowText, QColor(0xe6, 0xe6, 0xe6));
    p.setColor(QPalette::Midlight, QColor::fromRgbF(theme.highlight.redF() * 0.3,
                                                     theme.highlight.greenF() * 0.3,
                                                     theme.highlight.blueF() * 0.3));
    host_->setPalette(p);
  }
  QString own = s.value(kSettingsType).toString();
  bool known = false;
  for (const auto& t : types()) known |= t.first == own;
  if (!known) own.clear();  // e.g. an analyzer since removed
  s.beginGroup(AnalyzerContainer::kSettingsGroup);
  const QString type = own.isEmpty() ? s.value("type", "BlockAnalyzer").toString() : own;
  const bool psychedelic = s.value("psychedelic", false).toBool();
  const int fps = qMax(1, s.value(AnalyzerContainer::kSettingsFramerate, 25).toInt());

  if (type != type_) {
    type_ = type;
    delete analyzer_;
    analyzer_ = nullptr;
    next_frame_ = nullptr;
    QWidget* h = host_.get();
    std::function<void()>* n = &next_frame_;
    for (auto* a : {make<BlockAnalyzer>(type, h, n), make<BarAnalyzer>(type, h, n),
                    make<BoomAnalyzer>(type, h, n), make<Sonogram>(type, h, n),
                    make<TurbineAnalyzer>(type, h, n), make<GLAnalyzer>(type, h, n),
                    make<GLAnalyzer2>(type, h, n), make<GLAnalyzer3>(type, h, n),
                    make<WaveRubberAnalyzer>(type, h, n),
                    make<Rainbow::NyanCatAnalyzer>(type, h, n),
                    make<Rainbow::RainbowDashAnalyzer>(type, h, n)}) {
      if (a) analyzer_ = a;
    }
    if (analyzer_) {
      analyzer_->set_engine(engine_);
      psychedelic_ = !psychedelic;  // apply below
      framerate_ = 0;
    }
  }
  if (!analyzer_) return;
  if (psychedelic != psychedelic_) {
    psychedelic_ = psychedelic;
    analyzer_->psychedelicModeChanged(psychedelic);
  }
  if (fps != framerate_) {
    framerate_ = fps;
    analyzer_->changeTimeout(qRound(1000.0 / fps));
    analyzer_->framerateChanged();
  }
}

QImage TouchBarAnalyzer::frame(const QSize& size, qreal scale) {
  QImage img(size * scale, QImage::Format_RGB32);  // opaque: nothing to unpremultiply
  img.setDevicePixelRatio(scale);
  img.fill(Qt::black);
  if (!analyzer_ || size.isEmpty()) return img;

  // Size the analyzer to the bar every time, not only when the bar changes:
  // one just switched to in the menu starts out at a default size. Centre it
  // if its maximum width is narrower than the bar.
  if (host_->size() != size) host_->resize(size);
  const QSize a(qMin(size.width(), analyzer_->maximumWidth()), size.height());
  const QPoint at((size.width() - a.width()) / 2, 0);
  if (analyzer_->geometry() != QRect(at, a)) analyzer_->setGeometry(QRect(at, a));
  next_frame_();
  analyzer_->render(&img, at);
  return img;
}
