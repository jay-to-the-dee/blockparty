// WinSystemAudio: "what's playing" on Windows, via WASAPI loopback capture
// of the default output device. Follows the default device when it changes.
// Copyright 2026, Blockparty contributors. GPL-3.0-or-later.
#pragma once

#include <QString>
#include <memory>

class MicEngine;

class WinSystemAudio {
 public:
  WinSystemAudio();
  ~WinSystemAudio();

  // Opens loopback capture of the default output and feeds `engine` (which
  // it puts in external mode). On failure returns false with a message in
  // *error.
  bool start(MicEngine* engine, QString* error);
  void stop();
  bool running() const;

 private:
  struct Impl;
  std::unique_ptr<Impl> d;
};
