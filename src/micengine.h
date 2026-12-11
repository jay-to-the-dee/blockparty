// MicEngine: feeds Clementine's analyzers from a live audio input.
//
// The analyzers ask Engine::Base::scope() for the newest 512 frames of
// interleaved stereo int16 audio. MicEngine captures from a QAudioSource in
// whatever sample format the device delivers (or takes float audio pushed in
// by a platform source such as the macOS system-audio tap), converts each
// frame to stereo int16 (applying gain), and keeps the newest frames in a
// ring buffer.
//
// Copyright 2026, Mic Analyzer contributors. GPL-3.0-or-later.
#pragma once

#include <QAudioDevice>
#include <QAudioFormat>
#include <QObject>
#include <atomic>
#include <mutex>
#include <vector>

#include "engines/enginebase.h"

class QAudioSource;
class QIODevice;
class QMediaDevices;

class MicEngine : public QObject, public Engine::Base {
  Q_OBJECT

 public:
  explicit MicEngine(QObject* parent = nullptr);
  ~MicEngine() override;

  // Engine::Base
  Engine::State state() const override;
  const Engine::Scope& scope(int chunk_length) override;

  QList<QAudioDevice> inputs() const;
  QAudioDevice device() const { return device_; }
  QAudioFormat format() const { return format_; }

  // Opens the input with this id; an empty id or an unknown one means the
  // system default. Returns false (and emits error) if it can't start.
  bool open(const QByteArray& id);
  // Stops the current input, whichever kind it is.
  void close();

  // External sources (e.g. macOS system audio): call beginExternal() on the
  // GUI thread, then pushStereo() from any thread, then close().
  void beginExternal(const QString& description, int sample_rate);
  bool isExternal() const { return external_; }
  void pushStereo(const float* interleaved_lr, qint64 frames);

  void setGainDb(double db);
  double gainDb() const { return gain_db_; }

  // Freeze the display: scope() keeps returning the last frames.
  void setFrozen(bool frozen) { frozen_ = frozen; }
  bool frozen() const { return frozen_; }

  // Force a capture sample format (for testing); Unknown = device preference.
  void setForcedSampleFormat(QAudioFormat::SampleFormat f) { forced_ = f; }

  // Peak levels (0..1, after gain) of each channel since the last call.
  // Returns false when no input is running.
  bool takePeaks(float* left, float* right);

 signals:
  void inputsChanged();
  void error(const QString& message);
  void started(const QString& description);

 private:
  void onReadyRead();
  void push(const char* data, qint64 bytes);
  void resetRing();
  // Callers hold mutex_.
  inline void writeFrame(float l, float r);

  QMediaDevices* devices_;
  QAudioSource* source_ = nullptr;
  QIODevice* io_ = nullptr;
  QAudioDevice device_;
  QAudioFormat format_;
  QAudioFormat::SampleFormat forced_ = QAudioFormat::Unknown;
  QByteArray pending_;  // a partial frame left over from the last read
  bool external_ = false;

  static constexpr int kRingFrames = 8192;
  std::mutex mutex_;           // guards ring_, written_ and peak_
  std::vector<int16_t> ring_;  // interleaved L/R, kRingFrames frames
  qint64 written_ = 0;         // total frames written
  float peak_[2] = {0.0f, 0.0f};

  double gain_db_ = 0.0;
  std::atomic<float> gain_{1.0f};
  bool frozen_ = false;
};
