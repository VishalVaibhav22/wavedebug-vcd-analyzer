#pragma once

#include <string>
#include "wavedebug/waveform.hpp"

namespace wavedebug {

bool parseVcd(const std::string& filename, Waveform& wf, std::string& error);

}  // namespace wavedebug
