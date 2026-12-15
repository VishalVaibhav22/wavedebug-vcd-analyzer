#pragma once

#include <cstdint>
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

namespace wavedebug {

struct Change {
    uint64_t time;
    uint64_t value;
    uint64_t mask;
};

struct Signal {
    std::string name;
    std::string path;
    int width = 1;
    std::vector<uint64_t> times;
    std::vector<uint64_t> values;
    std::vector<uint64_t> unknownMask;

    bool valueAt(uint64_t t, uint64_t& value, uint64_t& mask) const;
    std::vector<Change> rangeChanges(uint64_t t1, uint64_t t2) const;
    bool nextChange(uint64_t t, Change& out) const;
};

struct Scope {
    std::string name;
    std::vector<std::unique_ptr<Scope>> children;
    std::vector<Signal*> signals;
};

class Waveform {
public:
    Waveform();

    std::string timescale;
    std::unique_ptr<Scope> root;
    std::vector<std::unique_ptr<Signal>> signals;
    std::unordered_map<std::string, Signal*> byPath;
    std::unordered_map<std::string, std::vector<Signal*>> byIdCode;

    uint64_t lastTime = 0;
    int scopeCount = 0;
    int skippedWide = 0;
    int ignoredReal = 0;
    int unknownIdChanges = 0;

    Signal* getSignal(const std::string& path) const;
    std::vector<std::string> findSignals(const std::string& text) const;
    uint64_t countChanges() const;
};

std::string valueToString(uint64_t value, uint64_t mask, int width);

}  // namespace wavedebug
