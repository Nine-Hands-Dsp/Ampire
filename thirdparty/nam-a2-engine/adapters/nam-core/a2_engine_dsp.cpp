#include "a2_engine_dsp.h"

#include <algorithm>
#include <stdexcept>
#include <string>

extern "C" {
#include "nam_a2full.h"
#include "nam_a2lite.h"
}

// With prewarm_constant, a prewarm takes about the time of one frame. Without
// it, the base class runs the prewarm samples through process().
#if defined(NAM_A2LITE_HAS_PREWARM_CONSTANT) && defined(NAM_A2FULL_HAS_PREWARM_CONSTANT)
  #define A2_ENGINE_PREWARM_CONSTANT
#endif

namespace nam_a2_engine
{
namespace
{

// The two models have the same API under different names.
struct Lite
{
  using Instance = nam_a2lite_t;
  using Weights = nam_a2lite_weights_t;
  using State = nam_a2lite_state_t;
  static constexpr int kMaxFrames = NAM_A2LITE_MAX_BUFFER_SIZE;
  static constexpr int kPrewarmSamples = NAM_A2LITE_PREWARM_SAMPLES;
  static constexpr auto init = nam_a2lite_init;
  static constexpr auto process = nam_a2lite_process;
  static constexpr auto load_weights = nam_a2lite_load_weights;
#ifdef A2_ENGINE_PREWARM_CONSTANT
  static constexpr auto prewarm_constant = nam_a2lite_prewarm_constant;
#endif
};

struct Full
{
  using Instance = nam_a2full_t;
  using Weights = nam_a2full_weights_t;
  using State = nam_a2full_state_t;
  static constexpr int kMaxFrames = NAM_A2FULL_MAX_BUFFER_SIZE;
  static constexpr int kPrewarmSamples = NAM_A2FULL_PREWARM_SAMPLES;
  static constexpr auto init = nam_a2full_init;
  static constexpr auto process = nam_a2full_process;
  static constexpr auto load_weights = nam_a2full_load_weights;
#ifdef A2_ENGINE_PREWARM_CONSTANT
  static constexpr auto prewarm_constant = nam_a2full_prewarm_constant;
#endif
};

template <class Engine>
class EngineDSP : public nam::DSP
{
public:
  EngineDSP(const std::vector<float>& weights, const double sampleRate)
  : nam::DSP(1, 1, sampleRate)
  , _weights(std::make_unique<typename Engine::Weights>())
  , _state(std::make_unique<typename Engine::State>())
  , _instance(std::make_unique<typename Engine::Instance>())
  {
    if (Engine::load_weights(_weights.get(), weights.data(), static_cast<int>(weights.size())) != 0)
      throw std::runtime_error("nam_a2_engine: " + std::to_string(weights.size())
                               + " weights is not what this model takes");
    Engine::init(_instance.get(), _weights.get(), _state.get());
  }

  // The host's block, in pieces the engine takes.
  void process(NAM_SAMPLE** input, NAM_SAMPLE** output, const int num_frames) override
  {
    for (int done = 0; done < num_frames;)
    {
      const int n = std::min(num_frames - done, Engine::kMaxFrames);
      _process(input[0] + done, output[0] + done, n);
      done += n;
    }
  }

  int GetPrewarmSamples() override { return Engine::kPrewarmSamples; }

#ifdef A2_ENGINE_PREWARM_CONSTANT
  void prewarm() override { Engine::prewarm_constant(_instance.get(), 0.0f); }

  // Virtuals of DSP from NeuralAmpModelerCore 0.6.1; with an earlier core
  // these two are plain members.
  virtual void prewarm(const NAM_SAMPLE* constantInput, NAM_SAMPLE* constantOutput = nullptr)
  {
    const float input = constantInput == nullptr ? 0.0f : static_cast<float>(constantInput[0]);
    const float output = Engine::prewarm_constant(_instance.get(), input);
    if (constantOutput != nullptr)
      constantOutput[0] = output;
  }

  virtual bool ConstantInputGivesConstantOutput() const { return true; }
#endif

private:
  // The engine works in float: in place when NAM_SAMPLE is float, through a
  // copy when it is double.
  void _process(const float* input, float* output, const int n)
  {
    const float* in[1] = {input};
    float* out[1] = {output};
    Engine::process(_instance.get(), in, out, n);
  }

  void _process(const double* input, double* output, const int n)
  {
    float block[Engine::kMaxFrames];
    std::copy_n(input, n, block);
    _process(block, block, n);
    std::copy_n(block, n, output);
  }

  std::unique_ptr<typename Engine::Weights> _weights;
  std::unique_ptr<typename Engine::State> _state;
  std::unique_ptr<typename Engine::Instance> _instance;
};

} // namespace

std::unique_ptr<nam::DSP> create_dsp(const int channels, const std::vector<float>& weights, const double sampleRate)
{
  if (channels == 3)
    return std::make_unique<EngineDSP<Lite>>(weights, sampleRate);
  if (channels == 8)
    return std::make_unique<EngineDSP<Full>>(weights, sampleRate);
  throw std::runtime_error("nam_a2_engine: A2 has 3 or 8 channels, not " + std::to_string(channels));
}

} // namespace nam_a2_engine
