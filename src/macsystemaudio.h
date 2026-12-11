// MacSystemAudio: "what's playing" on macOS 14.2+, via a Core Audio process
// tap of every process's output, read through a private aggregate device.
// Copyright 2026, Mic Analyzer contributors. GPL-3.0-or-later.
#pragma once

#include <QString>
#include <memory>

class MicEngine;

class MacSystemAudio {
 public:
  MacSystemAudio();
  ~MacSystemAudio();

  // True on macOS 14.2 or later, where process taps exist.
  static bool isSupported();

  // Starts the tap and feeds `engine` (which it puts in external mode).
  // On failure returns false with a message in *error.
  bool start(MicEngine* engine, QString* error);
  void stop();
  bool running() const;

 private:
  struct Impl;
  std::unique_ptr<Impl> d;
};
