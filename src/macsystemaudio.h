// MacSystemAudio: "what's playing" on macOS 14.2+, via a Core Audio process
// tap of every process's output, read through a private aggregate device.
// Copyright 2026, Mic Analyzer contributors. GPL-3.0-or-later.
#pragma once

#include <QString>
#include <functional>
#include <memory>

class MicEngine;

class MacSystemAudio {
 public:
  MacSystemAudio();
  ~MacSystemAudio();

  // True on macOS 14.2 or later, where process taps exist.
  static bool isSupported();

  // Sets up the tap and feeds `engine` (which it puts in external mode).
  // On failure returns false with a message in *error. The final start runs
  // in the background, because the first time it waits for the user to
  // answer macOS's permission prompt; if it then fails, `on_async_error` is
  // called on the GUI thread.
  bool start(MicEngine* engine, QString* error,
             std::function<void(const QString&)> on_async_error);
  // Stops capture. With wait_for_pending false (when quitting) it returns at
  // once if the set-up is still waiting on the permission prompt.
  void stop(bool wait_for_pending = true);
  bool running() const;

 private:
  struct Impl;
  std::unique_ptr<Impl> d;
};
