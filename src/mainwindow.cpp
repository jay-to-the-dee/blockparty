// Copyright 2026, Mic Analyzer contributors. GPL-3.0-or-later.
#include "mainwindow.h"

#include <QAction>
#include <QApplication>
#include <QCloseEvent>
#include <QComboBox>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QLabel>
#include <QMediaDevices>
#include <QPointer>
#include <QProcess>
#include <QStandardPaths>
#include <QSettings>
#include <QSlider>
#include <QStyle>
#include <QStyleFactory>
#include <QTimer>
#include <QVBoxLayout>

#if QT_CONFIG(permissions)
#include <QPermissions>
#endif

#include "analyzers/analyzercontainer.h"
#include "levelmeter.h"
#include "micengine.h"
#ifdef Q_OS_MACOS
#include "macsystemaudio.h"
#endif

namespace {
const char* kInput = "input/device";
const char* kGain = "input/gainDb";
const char* kTheme = "window/theme";
const char* kScale = "window/blockScale";
const char* kGeometry = "window/geometry";
const char* kBarHidden = "window/barHidden";

// Linux: Qt (like Chrome) leaves PipeWire's "Monitor of ..." sources out of
// its input list, so "System audio" runs a pw-loopback that turns the
// default output's monitor into an ordinary input with this name.
const QByteArray kSystemId = "__system_audio__";
const QString kSystemSourceName = "System audio (Mic Analyzer)";

bool systemAudioAvailable() {
#if defined(Q_OS_LINUX)
  return !QStandardPaths::findExecutable("pw-loopback").isEmpty();
#elif defined(Q_OS_MACOS)
  return MacSystemAudio::isSupported();  // macOS 14.2+
#else
  return false;
#endif
}
}  // namespace

void MainWindow::applyTheme(const QString& name) {
  // Clementine's look comes from Qt's Fusion style and palette: Window
  // #efefef behind the blocks, Highlight #308cc6 for the blocks themselves.
  QStyle* fusion = QStyleFactory::create("Fusion");
  QPalette p = fusion->standardPalette();
  delete fusion;
  if (name == "dark") {
    p.setColor(QPalette::Window, QColor(0x35, 0x35, 0x35));
    p.setColor(QPalette::WindowText, QColor(0xe6, 0xe6, 0xe6));
    p.setColor(QPalette::Base, QColor(0x2a, 0x2a, 0x2a));
    p.setColor(QPalette::AlternateBase, QColor(0x35, 0x35, 0x35));
    p.setColor(QPalette::Text, QColor(0xe6, 0xe6, 0xe6));
    p.setColor(QPalette::Button, QColor(0x40, 0x40, 0x40));
    p.setColor(QPalette::ButtonText, QColor(0xe6, 0xe6, 0xe6));
    p.setColor(QPalette::Highlight, QColor(0x2a, 0x82, 0xda));
    p.setColor(QPalette::HighlightedText, Qt::white);
    p.setColor(QPalette::PlaceholderText, QColor(0x90, 0x90, 0x90));
  }
  qApp->setPalette(p);
}

MainWindow::MainWindow(MicEngine* engine, QWidget* parent)
    : QMainWindow(parent),
      engine_(engine),
      analyzer_(nullptr),
      level_timer_(new QTimer(this)) {
  setWindowTitle(tr("Mic Analyzer"));
  QSettings s;

  QWidget* central = new QWidget(this);
  QVBoxLayout* v = new QVBoxLayout(central);
  v->setContentsMargins(0, 0, 0, 0);
  v->setSpacing(0);

  // Clementine's own widget: the right-click (or single-click) menu picks the
  // analyzer, framerate and psychedelic colours, and remembers them.
  analyzer_ = new AnalyzerContainer(central);
  analyzer_->SetEngine(engine_);
  QAction* fullscreen = new QAction(tr("Full screen"), this);
  fullscreen->setShortcut(QKeySequence(Qt::Key_F));
  connect(fullscreen, &QAction::triggered, this, &MainWindow::toggleFullScreen);
  analyzer_->SetActions(fullscreen);  // double-click toggles it, as in Clementine
  v->addWidget(analyzer_, 1);

  bar_ = new QWidget(central);
  QHBoxLayout* h = new QHBoxLayout(bar_);
  h->setContentsMargins(8, 4, 8, 4);
  h->setSpacing(8);

  input_ = new QComboBox(bar_);
  input_->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
  input_->setMinimumContentsLength(12);
  h->addWidget(new QLabel(tr("Input"), bar_));
  h->addWidget(input_);

  gain_ = new QSlider(Qt::Horizontal, bar_);
  gain_->setRange(-12, 36);
  gain_->setMinimumWidth(60);
  gain_->setMaximumWidth(130);
  gain_label_ = new QLabel(bar_);
  gain_label_->setMinimumWidth(QFontMetrics(font()).horizontalAdvance("+36 dB "));
  h->addSpacing(8);
  h->addWidget(new QLabel(tr("Gain"), bar_));
  h->addWidget(gain_);
  h->addWidget(gain_label_);

  level_ = new LevelMeter(bar_);
  h->addWidget(level_);

  theme_ = new QComboBox(bar_);
  theme_->addItem(tr("Classic"), "classic");
  theme_->addItem(tr("Dark"), "dark");
  h->addSpacing(8);
  h->addWidget(new QLabel(tr("Colours"), bar_));
  h->addWidget(theme_);

  scale_ = new QComboBox(bar_);
  scale_->addItem(tr("1× (Clementine)"), 1);
  scale_->addItem(tr("2×"), 2);
  scale_->addItem(tr("3×"), 3);
  scale_->setToolTip(tr("Scales the whole window; applies after a restart"));
  h->addWidget(new QLabel(tr("Size"), bar_));
  h->addWidget(scale_);

  h->addStretch(1);
  status_ = new QLabel(bar_);
  status_->setTextInteractionFlags(Qt::TextSelectableByMouse);
  // The status text may be cut off rather than force a wide window.
  status_->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
  status_->setMinimumWidth(0);
  h->addWidget(status_);
  v->addWidget(bar_);
  setCentralWidget(central);

  // Restore settings.
  gain_->setValue(qRound(s.value(kGain, 0.0).toDouble()));
  engine_->setGainDb(gain_->value());
  gain_label_->setText(QString("%1%2 dB").arg(gain_->value() > 0 ? "+" : "").arg(gain_->value()));
  theme_->setCurrentIndex(qMax(0, theme_->findData(s.value(kTheme, "classic"))));
  scale_->setCurrentIndex(qMax(0, scale_->findData(s.value(kScale, 1).toInt())));
  bar_->setVisible(!s.value(kBarHidden, false).toBool());
  if (!restoreGeometry(s.value(kGeometry).toByteArray())) resize(900, 320);

  connect(gain_, &QSlider::valueChanged, this, [this](int db) {
    engine_->setGainDb(db);
    gain_label_->setText(QString("%1%2 dB").arg(db > 0 ? "+" : "").arg(db));
    QSettings().setValue(kGain, db);
  });
  connect(theme_, &QComboBox::currentIndexChanged, this, [this] {
    const QString t = theme_->currentData().toString();
    QSettings().setValue(kTheme, t);
    applyTheme(t);
  });
  connect(scale_, &QComboBox::currentIndexChanged, this, [this] {
    QSettings().setValue(kScale, scale_->currentData().toInt());
    setStatus(tr("Size applies after a restart"));
  });
  connect(input_, &QComboBox::activated, this, &MainWindow::openSelected);
  connect(engine_, &MicEngine::inputsChanged, this, &MainWindow::populateInputs);
  connect(engine_, &MicEngine::error, this, [this](const QString& m) {
    setStatus(m);
    populateInputs();
  });
  connect(engine_, &MicEngine::started, this, [this](const QString&) {
    const QAudioFormat f = engine_->format();
    setStatus(tr("%1 Hz · %2 ch").arg(f.sampleRate()).arg(f.channelCount()));
    populateInputs();
  });

  connect(level_timer_, &QTimer::timeout, this, [this] {
    float l, r;
    if (engine_->takePeaks(&l, &r))
      level_->setPeaks(l, r);
    else
      level_->reset();
  });
  level_timer_->start(33);  // ~30 fps, smooth enough for a meter

  // Hand focus back to the window after using a control, so the keyboard
  // shortcuts keep working.
  for (QComboBox* c : {input_, theme_, scale_}) {
    c->setFocusPolicy(Qt::ClickFocus);
    connect(c, &QComboBox::activated, this, [this] { setFocus(); });
  }
  gain_->setFocusPolicy(Qt::ClickFocus);
  connect(gain_, &QSlider::sliderReleased, this, [this] { setFocus(); });
  setFocusPolicy(Qt::StrongFocus);

  addAction(fullscreen);
  setStatus(tr("Space pause · F full screen · H hide bar · right-click for analyzers"));
  populateInputs();
}

MainWindow::~MainWindow() {
  stopSystemAudio(true);
#ifdef Q_OS_MACOS
  delete mac_audio_;
#endif
}

void MainWindow::start(const QString& device_hint) {
  QByteArray id = QSettings().value(kInput).toByteArray();
  if (device_hint == "system") {
    id = kSystemId;
  } else if (!device_hint.isEmpty()) {
    for (const QAudioDevice& d : engine_->inputs()) {
      if (d.description().contains(device_hint, Qt::CaseInsensitive)) {
        id = d.id();
        break;
      }
    }
  }

  if (id == kSystemId && systemAudioAvailable()) {
    startSystemAudio();
    return;
  }

#if QT_CONFIG(permissions)
  QMicrophonePermission mic;
  switch (qApp->checkPermission(mic)) {
    case Qt::PermissionStatus::Undetermined:
      setStatus(tr("Waiting for microphone permission…"));
      qApp->requestPermission(mic, this, [this, id](const QPermission& p) {
        if (p.status() == Qt::PermissionStatus::Granted)
          engine_->open(id);
        else
          setStatus(tr("Microphone access denied: allow it in System Settings → Privacy & Security → Microphone"));
      });
      return;
    case Qt::PermissionStatus::Denied:
      setStatus(tr("Microphone access denied: allow it in System Settings → Privacy & Security → Microphone"));
      return;
    case Qt::PermissionStatus::Granted:
      break;
  }
#endif
  engine_->open(id);
}

void MainWindow::populateInputs() {
  populating_ = true;
  input_->clear();
  const QAudioDevice current = engine_->device();
  const QAudioDevice def = QMediaDevices::defaultAudioInput();
  if (systemAudioAvailable())
    input_->addItem(tr("System audio (what's playing)"), kSystemId);
  for (const QAudioDevice& d : engine_->inputs()) {
    if (d.description() == kSystemSourceName) continue;
    QString name = d.description();
    if (d.id() == def.id()) name += tr(" (default)");
    input_->addItem(name, d.id());
  }
  const int i = input_->findData(
      (engine_->isExternal() || current.description() == kSystemSourceName) ? kSystemId
                                                                            : current.id());
  if (i >= 0) input_->setCurrentIndex(i);
  if (input_->count() == 0) input_->addItem(tr("No inputs found"));
  if (i < 0) input_->setCurrentIndex(-1);
  populating_ = false;
}

void MainWindow::openSelected() {
  if (populating_) return;
  const QByteArray id = input_->currentData().toByteArray();
  if (id.isEmpty()) return;
  QSettings().setValue(kInput, id);
  engine_->setFrozen(false);
  openId(id);
}

void MainWindow::openId(const QByteArray& id) {
  if (id == kSystemId) {
    startSystemAudio();
  } else {
    stopSystemAudio();
    engine_->open(id);
  }
}

void MainWindow::startSystemAudio() {
#ifdef Q_OS_MACOS
  if (!mac_audio_) mac_audio_ = new MacSystemAudio;
  QString err;
  QPointer<MainWindow> self(this);
  if (mac_audio_->start(engine_, &err, [self](const QString& message) {
        if (!self) return;
        self->stopSystemAudio();
        self->setStatus(message);
        self->populateInputs();
      }))
    setStatus(tr("System audio · if nothing moves, allow Mic Analyzer in Privacy & Security → "
                 "Screen & System Audio Recording"));
  else
    setStatus(err);
  populateInputs();
  return;
#endif
  auto openWhenListed = [this](int tries_left, auto&& self) -> void {
    for (const QAudioDevice& d : engine_->inputs()) {
      if (d.description() == kSystemSourceName) {
        engine_->open(d.id());
        return;
      }
    }
    if (tries_left <= 0 || !loopback_) {
      setStatus(tr("System audio didn't start (needs PipeWire's pw-loopback)"));
      return;
    }
    QTimer::singleShot(100, this, [this, tries_left, self] { self(tries_left - 1, self); });
  };

  if (!loopback_) {
    loopback_ = new QProcess(this);
    loopback_->setProgram("pw-loopback");
    loopback_->setArguments({
        "--capture-props=stream.capture.sink=true node.name=mic-analyzer-capture "
        "node.description=\"Mic Analyzer capture\"",
        "--playback-props=media.class=Audio/Source node.name=mic-analyzer-system "
        "priority.session=0 node.description=\"" + kSystemSourceName + "\"",
    });
    loopback_->setProcessChannelMode(QProcess::ForwardedChannels);
    connect(loopback_, &QProcess::finished, this, [this] {
      if (loopback_) loopback_->deleteLater();
      loopback_ = nullptr;
    });
    loopback_->start();
    setStatus(tr("Starting system audio…"));
  }
  engine_->close();
  openWhenListed(30, openWhenListed);
}

void MainWindow::stopSystemAudio(bool quitting) {
  Q_UNUSED(quitting);  // only matters on macOS
#ifdef Q_OS_MACOS
  if (mac_audio_ && mac_audio_->running()) {
    mac_audio_->stop(!quitting);
    engine_->close();
  }
#endif
  if (!loopback_) return;
  QProcess* p = loopback_;
  loopback_ = nullptr;
  p->disconnect(this);
  p->terminate();
  if (!p->waitForFinished(1000)) p->kill();
  p->deleteLater();
}

void MainWindow::setStatus(const QString& text) { status_->setText(text); }

void MainWindow::toggleFullScreen() {
  setWindowState(windowState() ^ Qt::WindowFullScreen);
}

void MainWindow::toggleBar() {
  bar_->setVisible(!bar_->isVisible());
  QSettings().setValue(kBarHidden, !bar_->isVisible());
}

void MainWindow::togglePause() {
  engine_->setFrozen(!engine_->frozen());
  setStatus(engine_->frozen() ? tr("Paused") : tr("Running"));
}

void MainWindow::keyPressEvent(QKeyEvent* e) {
  switch (e->key()) {
    case Qt::Key_Space: togglePause(); return;
    case Qt::Key_H: toggleBar(); return;
    case Qt::Key_Escape:
      if (isFullScreen()) toggleFullScreen();
      return;
    default: QMainWindow::keyPressEvent(e);
  }
}

void MainWindow::closeEvent(QCloseEvent* e) {
  QSettings().setValue(kGeometry, saveGeometry());
  engine_->close();
  stopSystemAudio(true);
  QMainWindow::closeEvent(e);
}
