#include "wavedebug/waveform.hpp"

namespace wavedebug {

Waveform::Waveform() : root(std::make_unique<Scope>()) {}

}  // namespace wavedebug
