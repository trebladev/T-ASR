#pragma once
#include <vector>

namespace tasr {
// Mono PCM, normalized to [-1, 1].
using Samples = std::vector<float>;
inline constexpr unsigned sampleRate = 16000;
}
