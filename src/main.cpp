#include <chrono>
#include <iomanip>
#include <iostream>
#include <memory>
#include <sstream>
#include <string>
#include <vector>

#include "wavedebug/vcd_parser.hpp"

using namespace wavedebug;

static bool parseTime(const std::string& text, uint64_t& t) {
    // stoull would accept "-5" and "12abc", so check the whole word
    if (text[0] < '0' || text[0] > '9') {
        return false;
    }
    try {
        size_t pos = 0;
        t = std::stoull(text, &pos);
        return pos == text.size();
    } catch (const std::exception&) {
        return false;
    }
}

static Signal* findOrComplain(const Waveform& wf, const std::string& path) {
    Signal* s = wf.getSignal(path);
    if (s == nullptr) {
        std::cout << "unknown signal: " << path << "\n";
    }
    return s;
}

static void cmdLoad(const std::vector<std::string>& words, std::unique_ptr<Waveform>& wf, double& loadMs) {
    if (words.size() != 2) {
        std::cout << "usage: load <file>\n";
        return;
    }
    std::unique_ptr<Waveform> fresh = std::make_unique<Waveform>();
    std::string error;
    auto start = std::chrono::steady_clock::now();
    bool ok = parseVcd(words[1], *fresh, error);
    auto end = std::chrono::steady_clock::now();
    if (!ok) {
        std::cout << error << "\n";
        wf.reset();
        return;
    }
    loadMs = std::chrono::duration<double, std::milli>(end - start).count();
    wf = std::move(fresh);
    std::cout << "loaded " << wf->signals.size() << " signals, " << wf->countChanges() << " changes in "
              << std::fixed << std::setprecision(1) << loadMs << " ms\n";
}

static void printScope(const Scope& scope, int indent) {
    std::string pad(indent, ' ');
    for (size_t i = 0; i < scope.signals.size(); i++) {
        std::cout << pad << scope.signals[i]->name << " [" << scope.signals[i]->width << "]\n";
    }
    for (size_t i = 0; i < scope.children.size(); i++) {
        std::cout << pad << scope.children[i]->name << "\n";
        printScope(*scope.children[i], indent + 2);
    }
}

static void cmdList(const std::vector<std::string>& words, const Waveform& wf) {
    if (words.size() != 1) {
        std::cout << "usage: list\n";
        return;
    }
    printScope(*wf.root, 0);
}

static void cmdFind(const std::vector<std::string>& words, const Waveform& wf) {
    if (words.size() != 2) {
        std::cout << "usage: find <text>\n";
        return;
    }
    std::vector<std::string> paths = wf.findSignals(words[1]);
    if (paths.empty()) {
        std::cout << "no matching signals\n";
    }
    for (size_t i = 0; i < paths.size(); i++) {
        std::cout << paths[i] << "\n";
    }
}

static void cmdValue(const std::vector<std::string>& words, const Waveform& wf) {
    if (words.size() != 3) {
        std::cout << "usage: value <path> <time>\n";
        return;
    }
    Signal* s = findOrComplain(wf, words[1]);
    if (s == nullptr) {
        return;
    }
    uint64_t t = 0;
    if (!parseTime(words[2], t)) {
        std::cout << "bad time: " << words[2] << "\n";
        return;
    }
    uint64_t value = 0;
    uint64_t mask = 0;
    if (!s->valueAt(t, value, mask)) {
        std::cout << "no value yet at time " << t << "\n";
        return;
    }
    std::cout << valueToString(value, mask, s->width) << "\n";
}

static void cmdRange(const std::vector<std::string>& words, const Waveform& wf) {
    if (words.size() != 4) {
        std::cout << "usage: range <path> <t1> <t2>\n";
        return;
    }
    Signal* s = findOrComplain(wf, words[1]);
    if (s == nullptr) {
        return;
    }
    uint64_t t1 = 0;
    uint64_t t2 = 0;
    if (!parseTime(words[2], t1)) {
        std::cout << "bad time: " << words[2] << "\n";
        return;
    }
    if (!parseTime(words[3], t2)) {
        std::cout << "bad time: " << words[3] << "\n";
        return;
    }
    std::vector<Change> changes = s->rangeChanges(t1, t2);
    if (changes.empty()) {
        std::cout << "no changes in that range\n";
    }
    for (size_t i = 0; i < changes.size(); i++) {
        std::cout << changes[i].time << "  " << valueToString(changes[i].value, changes[i].mask, s->width) << "\n";
    }
}

static void cmdNext(const std::vector<std::string>& words, const Waveform& wf) {
    if (words.size() != 3) {
        std::cout << "usage: next <path> <time>\n";
        return;
    }
    Signal* s = findOrComplain(wf, words[1]);
    if (s == nullptr) {
        return;
    }
    uint64_t t = 0;
    if (!parseTime(words[2], t)) {
        std::cout << "bad time: " << words[2] << "\n";
        return;
    }
    Change c;
    if (!s->nextChange(t, c)) {
        std::cout << "no more changes\n";
        return;
    }
    std::cout << c.time << "  " << valueToString(c.value, c.mask, s->width) << "\n";
}

static void cmdStats(const std::vector<std::string>& words, const Waveform& wf, double loadMs) {
    if (words.size() != 1) {
        std::cout << "usage: stats\n";
        return;
    }
    uint64_t changes = wf.countChanges();
    std::cout << "scopes: " << wf.scopeCount << "\n";
    std::cout << "signals: " << wf.signals.size() << "\n";
    std::cout << "changes: " << changes << "\n";
    std::cout << "last time: " << wf.lastTime << "\n";
    std::cout << "load time: " << std::fixed << std::setprecision(1) << loadMs << " ms\n";
    std::cout << "memory (estimate): " << changes * 24 << " bytes\n";
    if (wf.skippedWide != 0) {
        std::cout << "skipped wide signals: " << wf.skippedWide << "\n";
    }
    if (wf.ignoredReal != 0) {
        std::cout << "ignored real changes: " << wf.ignoredReal << "\n";
    }
    if (wf.unknownIdChanges != 0) {
        std::cout << "changes with unknown id code: " << wf.unknownIdChanges << "\n";
    }
}

int main() {
    std::unique_ptr<Waveform> wf;
    double loadMs = 0;
    std::string line;
    while (std::getline(std::cin, line)) {
        std::istringstream in(line);
        std::vector<std::string> words;
        std::string word;
        while (in >> word) {
            words.push_back(word);
        }
        if (words.empty()) {
            continue;
        }
        const std::string& cmd = words[0];
        if (cmd == "quit") {
            return 0;
        }
        if (cmd == "load") {
            cmdLoad(words, wf, loadMs);
            continue;
        }
        if (cmd != "list" && cmd != "find" && cmd != "value" && cmd != "range" && cmd != "next" && cmd != "stats") {
            std::cout << "unknown command: " << cmd << "\n";
            continue;
        }
        if (!wf) {
            std::cout << "load a file first\n";
            continue;
        }
        if (cmd == "list") {
            cmdList(words, *wf);
        } else if (cmd == "find") {
            cmdFind(words, *wf);
        } else if (cmd == "value") {
            cmdValue(words, *wf);
        } else if (cmd == "range") {
            cmdRange(words, *wf);
        } else if (cmd == "next") {
            cmdNext(words, *wf);
        } else {
            cmdStats(words, *wf, loadMs);
        }
    }
    return 0;
}
