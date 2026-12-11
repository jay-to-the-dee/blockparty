// Mic Analyzer: Clementine's spectrum analyzers driven by a live input.
// Copyright 2026, Mic Analyzer contributors. GPL-3.0-or-later.
#include <QApplication>
#include <QIcon>
#include <QCommandLineParser>
#include <QMediaDevices>
#include <QSettings>
#include <QStyleFactory>
#include <QTimer>
#include <cstdio>

#include "mainwindow.h"
#include "micengine.h"

int main(int argc, char* argv[]) {
  // The "Size" setting scales the whole UI, and with it the analyzer's blocks
  // (which Clementine lays out in device pixels). It must be set before the
  // application object exists.
  {
    QSettings::setDefaultFormat(QSettings::NativeFormat);
    QSettings early(QSettings::NativeFormat, QSettings::UserScope,
                    "MicAnalyzer", "Mic Analyzer");
    const int scale = early.value("window/blockScale", 1).toInt();
    if (scale > 1 && qEnvironmentVariableIsEmpty("QT_SCALE_FACTOR"))
      qputenv("QT_SCALE_FACTOR", QByteArray::number(scale));
  }

  QApplication app(argc, argv);
  QApplication::setOrganizationName("MicAnalyzer");
  QApplication::setApplicationName("Mic Analyzer");
  QApplication::setApplicationVersion(APP_VERSION);
  QApplication::setStyle(QStyleFactory::create("Fusion"));
#ifndef Q_OS_MACOS  // macOS uses the bundle's icon
  {
    QIcon icon;
    icon.addFile(":/mic-analyzer-32.png");
    icon.addFile(":/mic-analyzer-256.png");
    QApplication::setWindowIcon(icon);
    // Wayland shows the icon of the matching mic-analyzer.desktop entry.
    QGuiApplication::setDesktopFileName("mic-analyzer");
  }
#endif

  QCommandLineParser cli;
  cli.setApplicationDescription("Clementine's spectrum analyzers, live from your microphone.");
  cli.addHelpOption();
  cli.addVersionOption();
  QCommandLineOption list({"l", "list-devices"}, "List audio inputs and exit.");
  QCommandLineOption device({"d", "device"}, "Use the first input whose name contains <text>.", "text");
  QCommandLineOption format("format", "Force the capture sample format: s16, s32, f32 or u8 (testing).", "fmt");
  QCommandLineOption gain("gain", "Gain in dB (also saved).", "dB");
  QCommandLineOption grab("grab", "Save a screenshot of the window to <png> and quit (testing).", "png");
  QCommandLineOption after("after", "With --grab: wait <ms> first (default 3000).", "ms", "3000");
  QCommandLineOption size("size", "Window size WxH (testing).", "WxH");
  cli.addOptions({list, device, format, gain, grab, after, size});
  cli.process(app);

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

  MainWindow w(&engine);
  if (cli.isSet(size)) {
    const QStringList wh = cli.value(size).split('x');
    if (wh.size() == 2) w.resize(wh[0].toInt(), wh[1].toInt());
  }
  w.show();
  w.start(cli.value(device));

  if (cli.isSet(grab)) {
    const QString path = cli.value(grab);
    QTimer::singleShot(cli.value(after).toInt(), &w, [&w, path] {
      const bool ok = w.grab().save(path);
      std::printf("%s %s\n", ok ? "saved" : "FAILED to save", qPrintable(path));
      QApplication::exit(ok ? 0 : 1);
    });
  }
  return app.exec();
}
