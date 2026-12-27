// Sound on SDL2 (macOS, Linux): re::sdl::AudioOutput (anvil), which stays silent in background mode.
#include <utility>

#include "platform/sound.h"
#include "re/sdl/audio_output.h"

namespace rr {

struct SoundOutput::Impl {
    Impl(int rate, Render render) : output(static_cast<uint32_t>(rate), std::move(render), "ROBORUMBLE_BACKGROUND") {}
    re::sdl::AudioOutput output;
};

SoundOutput::SoundOutput(int rate, Render render) : impl_(std::make_unique<Impl>(rate, std::move(render))) {}

SoundOutput::~SoundOutput() = default;

}  // namespace rr
