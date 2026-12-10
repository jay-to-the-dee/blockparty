// The subset of Clementine's engines/engine_fwd.h that the analyzers use.
#pragma once

namespace Engine {
class Base;
enum State { Empty, Idle, Playing, Paused, Error };
}  // namespace Engine

typedef Engine::Base EngineBase;
