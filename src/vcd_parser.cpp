#include "wavedebug/vcd_parser.hpp"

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
    return parseHeader(text, pos, wf, error);
}

}  // namespace wavedebug
