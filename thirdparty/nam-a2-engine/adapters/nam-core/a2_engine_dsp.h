// An A2 engine from this repository as a NeuralAmpModelerCore DSP.
//
// Build a2_engine_dsp.cpp with NeuralAmpModelerCore on the include path, and
// with one engine's a2lite/ and a2full/ directories (say engines/simd) on the
// include path and their .c files in the build. The engine is chosen by those
// paths; this file is the same for all of them.
#pragma once

#include <memory>
#include <vector>

#include "NAM/dsp.h"

namespace nam_a2_engine
{

/// An A2 model running on the engine this was built with.
///
/// \param channels 3 for A2-Lite, 8 for A2-Full
/// \param weights The model's weights in NeuralAmpModelerCore order, as a .nam file holds them
/// \param sampleRate The sample rate the model expects
/// \throws std::runtime_error for another channel count, or a wrong number of weights
///
/// The DSP takes blocks of any size, is real-time safe in process(), and
/// allocates only here.
std::unique_ptr<nam::DSP> create_dsp(int channels, const std::vector<float>& weights, double sampleRate);

} // namespace nam_a2_engine
