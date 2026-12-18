// Blockparty: Clementine's spectrum analyzers driven by a live input.
// Copyright 2026, Blockparty contributors. GPL-3.0-or-later.
#include <QApplication>
#include <memory>
#include <QIcon>
#include <QCommandLineParser>
#include <QMediaDevices>
#include <QSettings>
#include <QStyleFactory>
#include <QTimer>
#include <cstdio>
#ifdef Q_OS_WIN
#include <windows.h>
#endif

#include "mainwindow.h"
#include "amarok/glanalyzer2.h"
#ifdef Q_OS_MACOS
#include "mactouchbar.h"
#endif
#include "touchbaranalyzer.h"
#include "micengine.h"

int main(int argc, char* argv[]) {
#ifdef Q_OS_WIN
  // A GUI app has no console; when started from one with options (--help,
  // --list-devices, ...), print there. Output already redirected to a file
  // or a pipe stays where it was sent.
  auto unset = [](DWORD which) {
    const HANDLE h = GetStdHandle(which);
    return h == nullptr || h == INVALID_HANDLE_VALUE || GetFileType(h) == FILE_TYPE_UNKNOWN;
  };
  const bool no_out = unset(STD_OUTPUT_HANDLE), no_err = unset(STD_ERROR_HANDLE);
  if (argc > 1 && (no_out || no_err) && AttachConsole(ATTACH_PARENT_PROCESS)) {
    if (no_out) std::freopen("CONOUT$", "w", stdout);
    if (no_err) std::freopen("CONOUT$", "w", stderr);
  }
#endif
  QSettings::setDefaultFormat(QSettings::NativeFormat);

  QApplication app(argc, argv);
  QApplication::setOrganizationName("Blockparty");
  QApplication::setApplicationName("Blockparty");
  {
    // Blockparty was called Mic Analyzer: bring its settings over once.
    QSettings now;
    if (now.allKeys().isEmpty()) {
      QSettings old("MicAnalyzer", "Mic Analyzer");
      for (const QString& k : old.allKeys()) now.setValue(k, old.value(k));
    }
  }
  QApplication::setApplicationVersion(APP_VERSION);
  QApplication::setStyle(QStyleFactory::create("Fusion"));
#ifndef Q_OS_MACOS  // macOS uses the bundle's icon
  {
    QIcon icon;
    icon.addFile(":/blockparty-32.png");
    icon.addFile(":/blockparty-256.png");
    QApplication::setWindowIcon(icon);
    // Wayland shows the icon of the matching blockparty.desktop entry.
    QGuiApplication::setDesktopFileName("blockparty");
  }
#endif

  QCommandLineParser cli;
  cli.setApplicationDescription("Clementine's and Amarok's analyzers, live from any audio input or from what's playing.");
  cli.addHelpOption();
  cli.addVersionOption();
  QCommandLineOption list({"l", "list-devices"}, "List audio inputs and exit.");
  QCommandLineOption device({"d", "device"}, "Use the first input whose name contains <text>.", "text");
  QCommandLineOption format("format", "Force the capture sample format: s16, s32, f32 or u8 (testing).", "fmt");
  QCommandLineOption gain("gain", "Gain in dB (also saved).", "dB");
  QCommandLineOption grab("grab", "Save a screenshot of the window to <png> and quit (testing).", "png");
  QCommandLineOption after("after", "With --grab: wait <ms> first (default 3000).", "ms", "3000");
  QCommandLineOption size("size", "Window size WxH (testing).", "WxH");
  QCommandLineOption grab_tb("grab-touchbar", "With --grab: also save the Touch Bar image to <png> (testing).", "png");
  QCommandLineOption swirls_up("swirls-upscaled", "Swirls (Amarok): draw a 4x upscale of Amarok's textures instead of the redrawn ones.");
  QCommandLineOption record("record", "Save <n> frames of the window, one every 40 ms, to <dir>/00000.png… and quit (making demos).", "dir");
  QCommandLineOption frames("frames", "With --record: how many frames (default 75, 3 s).", "n", "75");
  record.setFlags(QCommandLineOption::HiddenFromHelp);
  frames.setFlags(QCommandLineOption::HiddenFromHelp);
  QCommandLineOption tb_info("touch-bar-info", "Show whether a Touch Bar was found, and why, then exit.");
  QCommandLineOption analyzer("analyzer", "Use analyzer class <name>, e.g. BlockAnalyzer (also saved; testing).", "name");
  QCommandLineOption fps("fps", "Frame rate: 20, 25, 30, 50 or 60 (also saved; testing).", "n");
  analyzer.setFlags(QCommandLineOption::HiddenFromHelp);
  fps.setFlags(QCommandLineOption::HiddenFromHelp);
  cli.addOptions({list, device, format, gain, grab, after, size, grab_tb, swirls_up, tb_info, analyzer, fps, record, frames});
  cli.process(app);

  if (cli.isSet(tb_info)) {
#ifdef Q_OS_MACOS
    std::printf("%s", qPrintable(MacTouchBar::detectionReport()));
#else
    std::printf("No Touch Bar support outside macOS.\n");
#endif
    return 0;
  }

  if (cli.isSet(list)) {
    const QAudioDevice def = QMediaDevices::defaultAudioInput();
    for (const QAudioDevice& d : QMediaDevices::audioInputs()) {
      const QAudioFormat f = d.preferredFormat();
      std::printf("%s %s  [%d Hz, %d ch, format %d]\n", d.id() == def.id() ? "*" : " ",
                  qPrintable(d.description()), f.sampleRate(), f.channelCount(),
                  int(f.sampleFormat()));
    }
    return 0;
  }

  QSettings settings;
  MainWindow::applyTheme(settings.value("window/theme", "classic").toString());

  MicEngine engine;
  if (cli.isSet(format)) {
    const QString f = cli.value(format);
    engine.setForcedSampleFormat(f == "s16"   ? QAudioFormat::Int16
                                 : f == "s32" ? QAudioFormat::Int32
                                 : f == "f32" ? QAudioFormat::Float
                                 : f == "u8"  ? QAudioFormat::UInt8
                                              : QAudioFormat::Unknown);
  }
  if (cli.isSet(gain)) settings.setValue("input/gainDb", cli.value(gain).toDouble());
  GLAnalyzer2::setUpscaled(cli.isSet(swirls_up));
  settings.remove("Analyzer/swirls");  // the old View > Swirls Textures choice
  if (cli.isSet(analyzer)) settings.setValue("Analyzer/type", cli.value(analyzer));
  if (cli.isSet(fps)) settings.setValue("Analyzer/framerate", cli.value(fps).toInt());

  MainWindow w(&engine);
  if (cli.isSet(size)) {
    const QStringList wh = cli.value(size).split('x');
    if (wh.size() == 2) w.resize(wh[0].toInt(), wh[1].toInt());
  }
  w.show();
  w.start(cli.value(device));

  // The Touch Bar copy, stepped as the Mac does, at the Touch Bar's size.
  std::unique_ptr<TouchBarAnalyzer> tb;
  QImage tb_frame;
  if (cli.isSet(grab_tb)) {
    tb = std::make_unique<TouchBarAnalyzer>(&engine);
    QTimer* t = new QTimer(&w);
    QObject::connect(t, &QTimer::timeout, [&] { tb_frame = tb->frame(QSize(1004, 30), 2); });
    t->start(1000 / tb->framerate());
  }

  if (cli.isSet(grab)) {
    const QString path = cli.value(grab);
    const QString tb_path = cli.value(grab_tb);
    QTimer::singleShot(cli.value(after).toInt(), &w, [&w, path, tb_path, &tb_frame] {
      if (!tb_path.isEmpty())
        std::printf("%s %s\n", tb_frame.save(tb_path) ? "saved" : "FAILED to save", qPrintable(tb_path));
      const bool ok = w.grab().save(path);
      std::printf("%s %s\n", ok ? "saved" : "FAILED to save", qPrintable(path));
      QApplication::exit(ok ? 0 : 1);
    });
  }
  if (cli.isSet(record)) {
    // Starts after --after ms, so the analyzer is already moving.
    const QString dir = cli.value(record);
    const int n = cli.value(frames).toInt();
    auto* t = new QTimer(&w);
    t->setTimerType(Qt::PreciseTimer);
    QObject::connect(t, &QTimer::timeout, &w, [&w, t, dir, n, i = 0]() mutable {
      w.grab().save(QString("%1/%2.png").arg(dir).arg(i, 5, 10, QChar('0')));
      if (++i >= n) {
        t->stop();
        std::printf("recorded %d frames to %s\n", n, qPrintable(dir));
        QApplication::exit(0);
      }
    });
    QTimer::singleShot(cli.value(after).toInt(), t, [t] { t->start(40); });
  }
  return app.exec();
}
