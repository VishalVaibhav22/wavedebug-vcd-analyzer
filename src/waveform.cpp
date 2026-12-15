#include "wavedebug/waveform.hpp"

#include <algorithm>

namespace wavedebug {

Waveform::Waveform() : root(std::make_unique<Scope>()) {}

bool Signal::valueAt(uint64_t t, uint64_t& value, uint64_t& mask) const {
    auto it = std::upper_bound(times.begin(), times.end(), t);
    if (it == times.begin()) {
        return false;
    }
    size_t i = (it - times.begin()) - 1;
    value = values[i];
    mask = unknownMask[i];
    return true;
}

std::vector<Change> Signal::rangeChanges(uint64_t t1, uint64_t t2) const {
    std::vector<Change> result;
    if (t1 > t2) {
        return result;
    }
    auto it = std::lower_bound(times.begin(), times.end(), t1);
    for (size_t i = it - times.begin(); i < times.size() && times[i] <= t2; i++) {
        Change c;
        c.time = times[i];
        c.value = values[i];
        c.mask = unknownMask[i];
        result.push_back(c);
    }
    return result;
}

bool Signal::nextChange(uint64_t t, Change& out) const {
    auto it = std::upper_bound(times.begin(), times.end(), t);
    if (it == times.end()) {
        return false;
    }
    size_t i = it - times.begin();
    out.time = times[i];
    out.value = values[i];
    out.mask = unknownMask[i];
    return true;
}

Signal* Waveform::getSignal(const std::string& path) const {
    auto it = byPath.find(path);
    if (it == byPath.end()) {
        return nullptr;
    }
    return it->second;
}

std::vector<std::string> Waveform::findSignals(const std::string& text) const {
    std::vector<std::string> result;
    for (size_t i = 0; i < signals.size(); i++) {
        if (signals[i]->path.find(text) != std::string::npos) {
            result.push_back(signals[i]->path);
        }
    }
    std::sort(result.begin(), result.end());
    return result;
}

uint64_t Waveform::countChanges() const {
    uint64_t total = 0;
    for (size_t i = 0; i < signals.size(); i++) {
        total += signals[i]->times.size();
    }
    return total;
}

std::string valueToString(uint64_t value, uint64_t mask, int width) {
    std::string s(width, '0');
    // i is at most 63 here, so the shift is always defined
    for (int i = 0; i < width; i++) {
        uint64_t bit = uint64_t(1) << i;
        char& c = s[width - 1 - i];
        if (mask & bit) {
            c = 'x';
        } else if (value & bit) {
            c = '1';
        }
    }
    return s;
}

}  // namespace wavedebug
