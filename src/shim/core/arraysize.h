// Stand-in for Clementine's core/arraysize.h.
#pragma once
#include <cstddef>
#define arraysize(a) (sizeof(a) / sizeof((a)[0]))
