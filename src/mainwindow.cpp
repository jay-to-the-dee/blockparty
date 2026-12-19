// Copyright 2026, Blockparty contributors. GPL-3.0-or-later.
#include "mainwindow.h"

#include <QAction>
#include <QActionGroup>
#include <QApplication>
#include <QCheckBox>
#include <QCloseEvent>
#include <QComboBox>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QLabel>
#include <QMenu>
#include <QMenuBar>
#include <QMessageBox>
#include <QMediaDevices>
#include <QPointer>
#include <QProcess>
#include <QStandardPaths>
#include <QSettings>
#include <QSignalBlocker>
#include <QSlider>
#include <QStyle>
#include <QStyleFactory>
#include <QTimer>
#include <QVBoxLayout>
#include <utility>

#if QT_CONFIG(permissions)
#include <QPermissions>
#endif

#include "analyzers/analyzercontainer.h"
#include "levelmeter.h"
#include "themes.h"
#include "zoomview.h"
#include "micengine.h"
#ifdef Q_OS_WIN
#include "winsystemaudio.h"
#endif
#ifdef Q_OS_MACOS
#include "macsystemaudio.h"
#include "mactouchbar.h"
#include "touchbaranalyzer.h"
#endif

namespace {
const char* kInput = "input/device";
const char* kGain = "input/gainDb";
const char* kTheme = "window/theme";
const char* kScale = "window/blockScale";
const char* kGeometry = "window/geometry";
const char* kBarHidden = "window/barHidden";
const char* kOnTop = "window/onTop";
const char* kTouchBar = "window/touchBar";

// Linux: Qt (like Chrome) leaves PipeWire's "Monitor of ..." sources out of
// its input list, so "System audio" runs a pw-loopback that turns the
// default output's monitor into an ordinary input with this name.
const QByteArray kSystemId = "__system_audio__";
const QString kSystemSourceName = "System audio (Blockparty)";
// macOS: the private aggregate device macsystemaudio.mm makes for the system
// audio tap. Private devices are still listed to the process that made them;
// it's internal, so it never belongs in the Input list.
const QString kMacTapDeviceName = "Blockparty System Audio";

bool systemAudioAvailable() {
#if defined(Q_OS_LINUX)
  return !QStandardPaths::findExecutable("pw-loopback").isEmpty();
#elif defined(Q_OS_MACOS)
  return MacSystemAudio::isSupported();  // macOS 14.2+
#elif defined(Q_OS_WIN)
  return true;  // WASAPI loopback
#else
  return false;
#endif
}
}  // namespace

void MainWindow::applyTheme(const QString& name) {
  // Classic is Clementine's look: Qt Fusion's palette, Window #efefef behind
  // the blocks and Highlight #308cc6 for the blocks themselves.
  qApp->setPalette(Themes::byId(name).palette());
}

MainWindow::MainWindow(MicEngine* engine, QWidget* parent)
    : QMainWindow(parent),
      engine_(engine),
      analyzer_(nullptr),
      level_timer_(new QTimer(this)) {
  setWindowTitle(tr("Blockparty"));
  QSettings s;

  QWidget* central = new QWidget(this);
  QVBoxLayout* v = new QVBoxLayout(central);
  v->setContentsMargins(0, 0, 0, 0);
  v->setSpacing(0);

  // Clementine's own widget: the right-click (or single-click) menu picks the
  // analyzer, framerate and psychedelic colours, and remembers them.
  analyzer_ = new AnalyzerContainer(nullptr);
  analyzer_->SetEngine(engine_);
  // "Size" magnifies the analyzer's blocks (1x, 2x, 3x) on the spot.
  zoom_ = new ZoomView(analyzer_, central);
  // Keeps the window above others, e.g. beside Spotify while you use it.
  on_top_ = new QAction(tr("Always on Top"), this);
  on_top_->setCheckable(true);
  on_top_->setShortcut(QKeySequence(Qt::Key_T));
  connect(on_top_, &QAction::toggled, this, &MainWindow::setOnTop);
  analyzer_->SetActions(on_top_);
  QAction* about = new QAction(tr("About Blockparty"), this);
  about->setMenuRole(QAction::AboutRole);  // macOS: the application menu
  connect(about, &QAction::triggered, this, &MainWindow::showAbout);
  analyzer_->SetActions(about);
  QAction* fullscreen = new QAction(tr("Full Screen"), this);
  fullscreen->setShortcut(QKeySequence(Qt::Key_F));
  connect(fullscreen, &QAction::triggered, this, &MainWindow::toggleFullScreen);
  // The last action set is the double-click one: full screen, as in Clementine.
  analyzer_->SetActions(fullscreen);
  hide_bar_ = new QAction(tr("Hide Controls"), this);
  hide_bar_->setCheckable(true);
  hide_bar_->setShortcut(QKeySequence(Qt::Key_H));
  connect(hide_bar_, &QAction::triggered, this, &MainWindow::toggleBar);
  pause_ = new QAction(tr("Pause"), this);
  pause_->setCheckable(true);
  pause_->setShortcut(QKeySequence(Qt::Key_Space));
  connect(pause_, &QAction::triggered, this, &MainWindow::togglePause);
  for (QAction* a : {on_top_, fullscreen, hide_bar_, pause_}) addAction(a);
#ifdef Q_OS_MACOS
  // The Mac menu bar; other platforms keep the window free of a menu bar.
  QMenu* view = menuBar()->addMenu(tr("View"));
  view->addAction(on_top_);
  view->addAction(fullscreen);
  view->addAction(hide_bar_);
  view->addSeparator();
  view->addAction(pause_);
  if (MacTouchBar::isAvailable()) {
    // The analyzer on a MacBook Pro's Touch Bar, and a Control Strip button
    // that shows it over other apps.
    touch_bar_ = new MacTouchBar(new TouchBarAnalyzer(engine_, this), this, this);
    // View > Touch Bar: off, the window's analyzer, or one of its own.
    // Each copy draws only the Touch Bar's few pixels, so a different
    // analyzer there costs no more than the same one.
    view->addSeparator();
    QMenu* tbm = view->addMenu(tr("Touch Bar"));
    auto* group = new QActionGroup(tbm);
    const bool on = s.value(kTouchBar, true).toBool();
    const QString own = s.value(TouchBarAnalyzer::kSettingsType).toString();
    auto add = [&](const QString& label, bool checked, auto fn) {
      QAction* a = tbm->addAction(label);
      a->setCheckable(true);
      a->setChecked(checked);
      group->addAction(a);
      connect(a, &QAction::triggered, this, fn);
    };
    add(tr("Off"), !on, [this] {
      QSettings().setValue(kTouchBar, false);
      touch_bar_->setEnabled(false);
    });
    auto choose = [this](const QString& type) {
      QSettings s;
      s.setValue(TouchBarAnalyzer::kSettingsType, type);
      s.setValue(kTouchBar, true);
      s.sync();
      touch_bar_->setEnabled(true);
      touch_bar_->refresh();
    };
    add(tr("Same as Window"), on && own.isEmpty(), [choose] { choose(QString()); });
    tbm->addSeparator();
    for (const auto& t : TouchBarAnalyzer::types()) {
      const QString type = t.first;
      add(t.second, on && own == type, [choose, type] { choose(type); });
    }
    touch_bar_->setEnabled(on);
  }
  view->addAction(about);  // AboutRole: Qt moves it into the application menu
#endif
  v->addWidget(zoom_, 1);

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
  for (const Theme& t : Themes::all()) {
    theme_->addItem(t.name(), t.id);
    // Classic, Dark and Psychedelic first, then the others.
    if (t.id == "psychedelic") theme_->insertSeparator(theme_->count());
  }
  theme_->setMaxVisibleItems(theme_->count() + 1);
  h->addSpacing(8);
  h->addWidget(new QLabel(tr("Colours"), bar_));
  h->addWidget(theme_);

  scale_ = new QComboBox(bar_);
  scale_->addItem(tr("1× (Clementine)"), 1);
  scale_->addItem(tr("2×"), 2);
  scale_->addItem(tr("3×"), 3);
  scale_->setToolTip(tr("Block size: magnifies the analyzer's blocks"));
  h->addWidget(new QLabel(tr("Size"), bar_));
  h->addWidget(scale_);

  on_top_box_ = new QCheckBox(tr("On top"), bar_);
  on_top_box_->setToolTip(tr("Keep this window above other windows (T)"));
  on_top_box_->setFocusPolicy(Qt::ClickFocus);
  h->addSpacing(8);
  h->addWidget(on_top_box_);
  connect(on_top_box_, &QCheckBox::toggled, on_top_, &QAction::setChecked);
  connect(on_top_box_, &QCheckBox::clicked, this, [this] { setFocus(); });
  connect(on_top_, &QAction::toggled, on_top_box_, [this](bool on) {
    QSignalBlocker b(on_top_box_);
    on_top_box_->setChecked(on);
  });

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
  setUpColoursMenu();
  setTheme(Themes::byId(s.value(kTheme, "classic").toString()).id);
  scale_->setCurrentIndex(qMax(0, scale_->findData(s.value(kScale, 1).toInt())));
  zoom_->setZoom(scale_->currentData().toInt());
  bar_->setVisible(!s.value(kBarHidden, false).toBool());
  hide_bar_->setChecked(!bar_->isVisible());
  on_top_->setChecked(s.value(kOnTop, false).toBool());  // before the first show
  // The first time, open as short as the analyzer may be (Amarok's height).
  if (!restoreGeometry(s.value(kGeometry).toByteArray()))
    resize(900, minimumSizeHint().height());

  connect(gain_, &QSlider::valueChanged, this, [this](int db) {
    engine_->setGainDb(db);
    gain_label_->setText(QString("%1%2 dB").arg(db > 0 ? "+" : "").arg(db));
    QSettings().setValue(kGain, db);
  });
  connect(theme_, &QComboBox::currentIndexChanged, this,
          [this] { setTheme(theme_->currentData().toString()); });
  connect(scale_, &QComboBox::currentIndexChanged, this, [this] {
    QSettings().setValue(kScale, scale_->currentData().toInt());
    zoom_->setZoom(scale_->currentData().toInt());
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

  // The meter repaints with the analyzer's frames, not on a timer of its own:
  // on macOS every separate repaint flushes the whole window again. The timer
  // only takes over if the analyzer stops ticking.
  auto meter = [this] {
    float l, r;
    if (engine_->takePeaks(&l, &r))
      level_->setPeaks(l, r);
    else
      level_->reset();
  };
  connect(zoom_, &ZoomView::frameTick, this, [this, meter] {
    meter();
    level_timer_->start(250);
  });
  connect(level_timer_, &QTimer::timeout, this, [this, meter] {
    meter();
    level_timer_->start(33);
  });
  level_timer_->start(33);

  // Hand focus back to the window after using a control, so the keyboard
  // shortcuts keep working.
  for (QComboBox* c : {input_, theme_, scale_}) {
    c->setFocusPolicy(Qt::ClickFocus);
    connect(c, &QComboBox::activated, this, [this] { setFocus(); });
  }
  gain_->setFocusPolicy(Qt::ClickFocus);
  connect(gain_, &QSlider::sliderReleased, this, [this] { setFocus(); });
  setFocusPolicy(Qt::StrongFocus);

  setStatus(tr("Space pause · T on top · F full screen · H hide bar · right-click for analyzers"));
  populateInputs();
}

MainWindow::~MainWindow() {
  stopSystemAudio(true);
#ifdef Q_OS_WIN
  delete win_audio_;
#endif
#ifdef Q_OS_MACOS
  delete mac_audio_;
  delete touch_bar_;  // takes the Control Strip button away while the window still exists
#endif
}

void MainWindow::start(const QString& device_hint) {
  QByteArray id = QSettings().value(kInput).toByteArray();
  if (device_hint == "system") {
    id = kSystemId;
  } else if (!device_hint.isEmpty()) {
    for (const QAudioDevice& d : engine_->inputs()) {
      if (d.description() == kMacTapDeviceName) continue;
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
    if (d.description() == kSystemSourceName || d.description() == kMacTapDeviceName) continue;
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
#ifdef Q_OS_WIN
  if (!win_audio_) win_audio_ = new WinSystemAudio;
  QString err;
  if (win_audio_->start(engine_, &err))
    setStatus(tr("System audio · what's playing on the default output"));
  else
    setStatus(err);
  populateInputs();
  return;
#endif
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
    setStatus(tr("System audio · if nothing moves, allow Blockparty in Privacy & Security → "
                 "Screen & System Audio Recording"));
  else
    setStatus(err);
  populateInputs();
  return;
#endif
#if QT_CONFIG(process)  // not in the browser build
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
        "--capture-props=stream.capture.sink=true node.name=blockparty-capture "
        "node.description=\"Blockparty capture\"",
        "--playback-props=media.class=Audio/Source node.name=blockparty-system "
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
#endif
}

void MainWindow::stopSystemAudio(bool quitting) {
  Q_UNUSED(quitting);  // only matters on macOS
#ifdef Q_OS_WIN
  if (win_audio_ && win_audio_->running()) {
    win_audio_->stop();
    engine_->close();
  }
#endif
#ifdef Q_OS_MACOS
  if (mac_audio_ && mac_audio_->running()) {
    mac_audio_->stop(!quitting);
    engine_->close();
  }
#endif
#if QT_CONFIG(process)
  if (!loopback_) return;
  QProcess* p = loopback_;
  loopback_ = nullptr;
  p->disconnect(this);
  p->terminate();
  if (!p->waitForFinished(1000)) p->kill();
  p->deleteLater();
#endif
}

void MainWindow::setStatus(const QString& text) { status_->setText(text); }

void MainWindow::toggleFullScreen() {
  setWindowState(windowState() ^ Qt::WindowFullScreen);
}

void MainWindow::toggleBar() {
  bar_->setVisible(!bar_->isVisible());
  hide_bar_->setChecked(!bar_->isVisible());
  QSettings().setValue(kBarHidden, !bar_->isVisible());
}

void MainWindow::togglePause() {
  engine_->setFrozen(!engine_->frozen());
  pause_->setChecked(engine_->frozen());
  setStatus(engine_->frozen() ? tr("Paused") : tr("Running"));
}

void MainWindow::setOnTop(bool on) {
  QSettings().setValue(kOnTop, on);
  if (bool(windowFlags() & Qt::WindowStaysOnTopHint) == on) return;
  // Changing window flags hides a shown window; show it again in place.
  const bool shown = isVisible();
  setWindowFlag(Qt::WindowStaysOnTopHint, on);
  if (shown) {
    show();
    raise();
    activateWindow();
  }
  setStatus(on ? tr("Always on top") : tr("Normal window"));
}

void MainWindow::keyPressEvent(QKeyEvent* e) {
  switch (e->key()) {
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

void MainWindow::showAbout() {
  QMessageBox::about(
      this, tr("About Blockparty"),
      tr("<h3>Blockparty %1</h3>"
         "<p>Clementine's spectrum analyzers, fed by a live microphone or "
         "system audio.</p>"
         "<p>The analyzers began in <b>Amarok 1.4</b>, the KDE music player, "
         "by Max Howell, Mark Kretschmann and Stanislav Karchebny, with "
         "Melchior Franz's fast Hartley transform. <b>Clementine</b> "
         "(<a href=\"https://www.clementine-player.org/\">clementine-player.org</a>) "
         "grew out of Amarok 1.4 and carried them forward; its developers "
         "include David Sansome, John Maguire and many others. Their code is "
         "used here unchanged.</p>"
         "<p>3D Bars, Swirls and Bouncing Balls are Amarok 1.4's OpenGL "
         "analyzers by Adam Pigg and Enrico Ros, ported to QPainter.</p>"
         "<p>WaveRubber is from <b>Strawberry</b>, Clementine's Qt 6 fork, "
         "by Gustavo L Conte.</p>"
         "<p>Licensed under the GNU GPL, version 3 or later.</p>")
          .arg(QApplication::applicationVersion()));
}

void MainWindow::setUpColoursMenu() {
  // ZoomView has taken the container's menus as its own children.
  const QString label =
      QCoreApplication::translate("AnalyzerContainer", "Use Psychedelic Colors");
  for (QMenu* m : zoom_->findChildren<QMenu*>()) {
    for (QAction* a : m->actions()) {
      if (a->text() != label) continue;
      psychedelic_ = a;
      QMenu* colours = new QMenu(tr("Colours"), m);
      QActionGroup* group = new QActionGroup(colours);
      for (const Theme& t : Themes::all()) {
        QAction* ta = colours->addAction(t.name());
        ta->setCheckable(true);
        ta->setData(t.id);
        group->addAction(ta);
        theme_actions_ << ta;
        const QString id = t.id;
        connect(ta, &QAction::triggered, this, [this, id] { setTheme(id); });
        if (t.id == "psychedelic") colours->addSeparator();
      }
      m->insertMenu(a, colours);
      a->setVisible(false);
      return;
    }
  }
}

void MainWindow::setTheme(const QString& id) {
  const Theme& theme = Themes::byId(id);
  QSettings().setValue(kTheme, theme.id);
  applyTheme(theme.id);
  if (psychedelic_ && psychedelic_->isChecked() != theme.psychedelic)
    psychedelic_->trigger();  // the container saves it; the Touch Bar follows
  {
    QSignalBlocker b(theme_);
    theme_->setCurrentIndex(qMax(0, theme_->findData(theme.id)));
  }
  for (QAction* a : theme_actions_) a->setChecked(a->data().toString() == theme.id);
}
