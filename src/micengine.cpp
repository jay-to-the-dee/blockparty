// Copyright 2026, Mic Analyzer contributors. GPL-3.0-or-later.
#include "micengine.h"

#include <QAudioSource>
#include <QMediaDevices>
#include <QtDebug>
#include <algorithm>
#include <cmath>

MicEngine::MicEngine(QObject* parent)
    : QObject(parent),
      devices_(new QMediaDevices(this)),
      ring_(kRingFrames * 2, 0) {
  connect(devices_, &QMediaDevices::audioInputsChanged, this,
          &MicEngine::inputsChanged);
}

MicEngine::~MicEngine() { close(); }

Engine::State MicEngine::state() const {
  // Anything but Playing makes the analyzers run their demo animation.
  return source_ ? Engine::Playing : Engine::Empty;
}

const Engine::Scope& MicEngine::scope(int /*chunk_length*/) {
  if (frozen_) return scope_;

  // Copy the newest kScopeSize/2 frames, oldest first. Until enough audio
  // has arrived the start of the window is silence.
  const int frames = kScopeSize / 2;
  for (int i = 0; i < frames; ++i) {
    const qint64 f = written_ - frames + i;
    if (f < 0) {
      scope_[2 * i] = scope_[2 * i + 1] = 0;
    } else {
      const qint64 r = f % kRingFrames;
      scope_[2 * i] = ring_[2 * r];
      scope_[2 * i + 1] = ring_[2 * r + 1];
    }
  }
  return scope_;
}

QList<QAudioDevice> MicEngine::inputs() const {
  return QMediaDevices::audioInputs();
}

bool MicEngine::open(const QByteArray& id) {
  close();

  QAudioDevice dev = QMediaDevices::defaultAudioInput();
  for (const QAudioDevice& d : QMediaDevices::audioInputs()) {
    if (!id.isEmpty() && d.id() == id) {
      dev = d;
      break;
    }
  }
  if (dev.isNull()) {
    emit error(tr("No audio input found"));
    return false;
  }

  // Take the device's own format, so no conversion happens in the backend,
  // then interpret the samples according to whatever it actually is. Reading
  // float samples as int16 (or the other way round) is what turns audio into
  // what looks like random noise.
  QAudioFormat fmt = dev.preferredFormat();
  if (forced_ != QAudioFormat::Unknown) {
    QAudioFormat want = fmt;
    want.setSampleFormat(forced_);
    if (dev.isFormatSupported(want))
      fmt = want;
    else
      qWarning() << "Forced sample format not supported by" << dev.description();
  }

  device_ = dev;
  format_ = fmt;
  pending_.clear();
  std::fill(ring_.begin(), ring_.end(), 0);
  written_ = 0;

  source_ = new QAudioSource(dev, fmt, this);
  // About 20 ms of buffering keeps the display tight to the sound.
  source_->setBufferSize(fmt.bytesForDuration(20000));
  connect(source_, &QAudioSource::stateChanged, this, [this](QAudio::State s) {
    if (s == QAudio::StoppedState && source_ &&
        source_->error() != QAudio::NoError) {
      const QString what = device_.description();
      const QAudio::Error e = source_->error();
      close();
      emit error(e == QAudio::OpenError
                     ? tr("Couldn't open %1").arg(what)
                     : tr("Input stopped: %1").arg(what));
    }
  });

  io_ = source_->start();
  if (!io_ || source_->error() != QAudio::NoError) {
    const QString what = dev.description();
    close();
    emit error(tr("Couldn't open %1").arg(what));
    return false;
  }
  connect(io_, &QIODevice::readyRead, this, &MicEngine::onReadyRead);

  qInfo().noquote() << "Capturing from" << dev.description() << "|"
                    << fmt.sampleRate() << "Hz," << fmt.channelCount()
                    << "ch, format" << fmt.sampleFormat();
  emit started(dev.description());
  return true;
}

void MicEngine::close() {
  if (source_) {
    source_->disconnect(this);
    source_->stop();
    source_->deleteLater();
  }
  source_ = nullptr;
  io_ = nullptr;
}

void MicEngine::setGainDb(double db) {
  gain_db_ = db;
  gain_ = static_cast<float>(std::pow(10.0, db / 20.0));
}

double MicEngine::takePeakDb() {
  const float p = peak_;
  peak_ = 0.0f;
  return p > 0.0f ? 20.0 * std::log10(p) : -120.0;
}

void MicEngine::onReadyRead() {
  if (!io_) return;
  const QByteArray data = io_->readAll();
  if (data.isEmpty()) return;
  if (pending_.isEmpty()) {
    push(data.constData(), data.size());
  } else {
    pending_.append(data);
    push(pending_.constData(), pending_.size());
  }
}

void MicEngine::push(const char* data, qint64 bytes) {
  const int bpf = format_.bytesPerFrame();
  const int bps = format_.bytesPerSample();
  const int channels = format_.channelCount();
  if (bpf <= 0 || channels <= 0) return;

  const qint64 frames = bytes / bpf;
  float peak = peak_;
  for (qint64 i = 0; i < frames; ++i) {
    const char* frame = data + i * bpf;
    // normalizedSampleValue() maps every sample format to [-1, 1].
    const float l = format_.normalizedSampleValue(frame);
    const float r = channels > 1 ? format_.normalizedSampleValue(frame + bps) : l;
    peak = std::max(peak, std::max(std::fabs(l), std::fabs(r)));

    const qint64 slot = (written_ % kRingFrames) * 2;
    ring_[slot] = static_cast<int16_t>(
        std::clamp(std::lround(l * gain_ * 32767.0f), -32768L, 32767L));
    ring_[slot + 1] = static_cast<int16_t>(
        std::clamp(std::lround(r * gain_ * 32767.0f), -32768L, 32767L));
    ++written_;
  }
  peak_ = peak;

  // Keep any partial frame for next time.
  const qint64 used = frames * bpf;
  pending_ = used < bytes ? QByteArray(data + used, bytes - used) : QByteArray();
}
