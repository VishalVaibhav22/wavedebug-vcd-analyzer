#include "wavedebug/vcd_parser.hpp"

#include <cstdint>
#include <fstream>
#include <sstream>
#include <string_view>

namespace wavedebug {

static bool isSpace(char c) {
    return c == ' ' || c == '\t' || c == '\n' || c == '\r';
}

static bool nextToken(const std::string& text, size_t& pos, std::string_view& tok) {
    while (pos < text.size() && isSpace(text[pos])) {
        pos++;
    }
    if (pos >= text.size()) {
        return false;
    }
    size_t start = pos;
    while (pos < text.size() && !isSpace(text[pos])) {
        pos++;
    }
    tok = std::string_view(text).substr(start, pos - start);
    return true;
}

static bool readUntilEnd(const std::string& text, size_t& pos,
                         std::vector<std::string_view>& toks) {
    std::string_view tok;
    while (nextToken(text, pos, tok)) {
        if (tok == "$end") {
            return true;
        }
        toks.push_back(tok);
    }
    return false;
}

static bool parseWidth(std::string_view s, int& width) {
    if (s.empty()) {
        return false;
    }
    width = 0;
    for (size_t i = 0; i < s.size(); i++) {
        if (s[i] < '0' || s[i] > '9') {
            return false;
        }
        // stop growing so a huge number cannot overflow, it is skipped as wide anyway
        if (width <= 1000) {
            width = width * 10 + (s[i] - '0');
        }
    }
    return true;
}

static bool addVar(const std::vector<std::string_view>& toks, std::vector<Scope*>& stack,
                   Waveform& wf, std::string& error) {
    if (toks.size() < 4) {
        error = "bad $var line, too few tokens";
        return false;
    }
    int width = 0;
    if (!parseWidth(toks[1], width)) {
        error = "bad width in $var: " + std::string(toks[1]);
        return false;
    }
    if (width > 64) {
        wf.skippedWide++;
        return true;
    }

    auto sig = std::make_unique<Signal>();
    sig->name = std::string(toks[3]);
    sig->width = width;
    // stack[0] is the root, it has no name
    for (size_t i = 1; i < stack.size(); i++) {
        sig->path += stack[i]->name + ".";
    }
    sig->path += sig->name;

    Signal* p = sig.get();
    stack.back()->signals.push_back(p);
    wf.byPath[p->path] = p;
    wf.byIdCode[std::string(toks[2])].push_back(p);
    wf.signals.push_back(std::move(sig));
    return true;
}

static bool addScope(const std::vector<std::string_view>& toks, std::vector<Scope*>& stack,
                     Waveform& wf, std::string& error) {
    if (toks.size() < 2) {
        error = "bad $scope line";
        return false;
    }
    auto child = std::make_unique<Scope>();
    child->name = std::string(toks[1]);
    Scope* p = child.get();
    stack.back()->children.push_back(std::move(child));
    stack.push_back(p);
    wf.scopeCount++;
    return true;
}

static bool parseHeader(const std::string& text, size_t& pos, Waveform& wf, std::string& error) {
    std::vector<Scope*> stack;
    stack.push_back(wf.root.get());
    std::string_view tok;

    while (nextToken(text, pos, tok)) {
        if (tok[0] != '$') {
            error = "unexpected token in header: " + std::string(tok);
            return false;
        }
        std::vector<std::string_view> toks;
        if (!readUntilEnd(text, pos, toks)) {
            break;
        }

        if (tok == "$enddefinitions") {
            return true;
        } else if (tok == "$timescale") {
            wf.timescale.clear();
            for (size_t i = 0; i < toks.size(); i++) {
                wf.timescale += std::string(toks[i]);
            }
        } else if (tok == "$scope") {
            if (!addScope(toks, stack, wf, error)) {
                return false;
            }
        } else if (tok == "$upscope") {
            if (stack.size() == 1) {
                error = "$upscope with no open scope";
                return false;
            }
            stack.pop_back();
        } else if (tok == "$var") {
            if (!addVar(toks, stack, wf, error)) {
                return false;
            }
        }
    }
    error = "file ended before $enddefinitions";
    return false;
}

static bool parseNumber(std::string_view s, uint64_t& out) {
    if (s.empty()) {
        return false;
    }
    out = 0;
    for (size_t i = 0; i < s.size(); i++) {
        if (s[i] < '0' || s[i] > '9') {
            return false;
        }
        uint64_t d = s[i] - '0';
        if (out > (UINT64_MAX - d) / 10) {
            return false;
        }
        out = out * 10 + d;
    }
    return true;
}

static bool isUnknown(char c) {
    return c == 'x' || c == 'X' || c == 'z' || c == 'Z';
}

static bool parseBits(std::string_view bits, int width, uint64_t& value, uint64_t& mask,
                      std::string& error) {
    value = 0;
    mask = 0;
    for (size_t i = 0; i < bits.size(); i++) {
        char c = bits[i];
        if (c != '0' && c != '1' && !isUnknown(c)) {
            error = "bad character in vector value: " + std::string(bits);
            return false;
        }
    }
    // missing left bits copy x or z from the leftmost char, otherwise they are 0
    bool padUnknown = !bits.empty() && isUnknown(bits[0]);
    for (int i = 0; i < width; i++) {
        uint64_t bit = 1ULL << i;
        if ((size_t)i >= bits.size()) {
            if (padUnknown) {
                mask |= bit;
            }
            continue;
        }
        char c = bits[bits.size() - 1 - i];
        if (c == '1') {
            value |= bit;
        } else if (isUnknown(c)) {
            mask |= bit;
        }
    }
    return true;
}

static void storeChange(Signal& sig, uint64_t time, uint64_t value, uint64_t mask) {
    if (!sig.times.empty() && sig.times.back() == time) {
        sig.values.back() = value;
        sig.unknownMask.back() = mask;
        return;
    }
    if (!sig.times.empty() && sig.values.back() == value && sig.unknownMask.back() == mask) {
        return;
    }
    sig.times.push_back(time);
    sig.values.push_back(value);
    sig.unknownMask.push_back(mask);
}

static bool applyVector(Waveform& wf, std::string_view bits, std::string_view id, uint64_t time,
                        std::string& error) {
    auto it = wf.byIdCode.find(std::string(id));
    if (it == wf.byIdCode.end()) {
        wf.unknownIdChanges++;
        return true;
    }
    // same id code can belong to signals of different widths
    for (size_t i = 0; i < it->second.size(); i++) {
        Signal* sig = it->second[i];
        uint64_t value = 0;
        uint64_t mask = 0;
        if (!parseBits(bits, sig->width, value, mask, error)) {
            return false;
        }
        storeChange(*sig, time, value, mask);
    }
    return true;
}

static void applyScalar(Waveform& wf, char c, std::string_view id, uint64_t time) {
    auto it = wf.byIdCode.find(std::string(id));
    if (it == wf.byIdCode.end()) {
        wf.unknownIdChanges++;
        return;
    }
    uint64_t value = (c == '1') ? 1 : 0;
    uint64_t mask = isUnknown(c) ? 1 : 0;
    for (size_t i = 0; i < it->second.size(); i++) {
        storeChange(*it->second[i], time, value, mask);
    }
}

static bool setTime(std::string_view tok, uint64_t& time, Waveform& wf, std::string& error) {
    uint64_t t = 0;
    if (!parseNumber(tok.substr(1), t)) {
        error = "bad timestamp: " + std::string(tok);
        return false;
    }
    if (t < time) {
        error = "timestamp goes backwards at time " + std::to_string(t);
        return false;
    }
    time = t;
    if (t > wf.lastTime) {
        wf.lastTime = t;
    }
    return true;
}

static bool parseBody(const std::string& text, size_t& pos, Waveform& wf, std::string& error) {
    uint64_t time = 0;
    std::string_view tok;
    std::string_view id;

    while (nextToken(text, pos, tok)) {
        char c = tok[0];
        if (c == '#') {
            if (!setTime(tok, time, wf, error)) {
                return false;
            }
        } else if (tok == "$dumpvars" || tok == "$dumpall" || tok == "$dumpon" ||
                   tok == "$dumpoff" || tok == "$end") {
            continue;
        } else if (tok == "$comment") {
            std::vector<std::string_view> skipped;
            readUntilEnd(text, pos, skipped);
        } else if (c == 'b' || c == 'B') {
            if (!nextToken(text, pos, id)) {
                error = "vector change without id code: " + std::string(tok);
                return false;
            }
            if (!applyVector(wf, tok.substr(1), id, time, error)) {
                return false;
            }
        } else if (c == 'r' || c == 'R') {
            nextToken(text, pos, id);
            wf.ignoredReal++;
        } else if (c == '0' || c == '1' || isUnknown(c)) {
            if (tok.size() < 2) {
                error = "scalar change without id code: " + std::string(tok);
                return false;
            }
            applyScalar(wf, c, tok.substr(1), time);
        } else {
            error = "unexpected token: " + std::string(tok);
            return false;
        }
    }
    return true;
}

bool parseVcd(const std::string& filename, Waveform& wf, std::string& error) {
    std::ifstream in(filename, std::ios::binary);
    if (!in) {
        error = "cannot open file: " + filename;
        return false;
    }
    std::stringstream ss;
    ss << in.rdbuf();
    std::string text = ss.str();

    size_t pos = 0;
    if (!parseHeader(text, pos, wf, error)) {
        return false;
    }
    return parseBody(text, pos, wf, error);
}

}  // namespace wavedebug
