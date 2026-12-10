// The subset of Clementine's Engine::Base that the analyzers use: a playback
// state and scope(), which returns the newest kScopeSize samples of
// interleaved stereo int16 audio. In Clementine the GStreamer engine fills
// this; here MicEngine does, from a live input.
#pragma once

#include <cstdint>
#include <vector>

#include "engines/engine_fwd.h"

namespace Engine {

typedef std::vector<int16_t> Scope;

class Base {
 public:
  static const int kScopeSize = 1024;  // 512 stereo frames, as upstream

  Base() : scope_(kScopeSize, 0) {}
  virtual ~Base() = default;

  virtual State state() const = 0;
  virtual const Scope& scope(int chunk_length) = 0;

 protected:
  Scope scope_;
};

}  // namespace Engine
