// Copyright 2026, Mic Analyzer contributors. GPL-3.0-or-later.
#pragma once

#include <QMainWindow>

class AnalyzerContainer;
class LevelMeter;
class QAction;
class QCheckBox;
class MacSystemAudio;
class MacTouchBar;
class MicEngine;
class QComboBox;
class QLabel;
class QProcess;
class QSlider;
class QTimer;
class ZoomView;

class MainWindow : public QMainWindow {
  Q_OBJECT

 public:
  explicit MainWindow(MicEngine* engine, QWidget* parent = nullptr);
  ~MainWindow() override;

  // Start capturing from the saved (or given) input, asking for microphone
  // permission first where the platform needs it.
  void start(const QString& device_hint = QString());

  static void applyTheme(const QString& name);

 protected:
  void keyPressEvent(QKeyEvent* e) override;
  void closeEvent(QCloseEvent* e) override;

 private:
  void openSelected();
  void openId(const QByteArray& id);
  void startSystemAudio();
  void stopSystemAudio(bool quitting = false);
  void populateInputs();
  void setStatus(const QString& text);
  void toggleFullScreen();
  void toggleBar();
  void togglePause();
  void setOnTop(bool on);
  void showAbout();

  MicEngine* engine_;
  AnalyzerContainer* analyzer_;
  ZoomView* zoom_;
  QWidget* bar_;
  QComboBox* input_;
  QSlider* gain_;
  QLabel* gain_label_;
  LevelMeter* level_;
  QComboBox* theme_;
  QComboBox* scale_;
  QLabel* status_;
  QAction* on_top_;
  QAction* hide_bar_;
  QAction* pause_;
  QCheckBox* on_top_box_;
  QTimer* level_timer_;
  bool populating_ = false;
  QProcess* loopback_ = nullptr;       // Linux: PipeWire loopback for system audio
  MacSystemAudio* mac_audio_ = nullptr;  // macOS: Core Audio process tap
  MacTouchBar* touch_bar_ = nullptr;     // macOS: the analyzer on the Touch Bar
};
