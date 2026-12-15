#include <chrono>
#include <cstdio>
#include <random>
#include <string>
#include <vector>

#include "wavedebug/vcd_parser.hpp"

using namespace wavedebug;

struct Query {
    const Signal* sig;
    uint64_t time;
};

struct Answer {
    bool found = false;
    uint64_t time = 0;
    uint64_t value = 0;
    uint64_t mask = 0;
};

static const uint64_t rangeWindow = 1000;

static bool seqValueAt(const Signal& s, uint64_t t, uint64_t& value, uint64_t& mask) {
    bool found = false;
    for (size_t i = 0; i < s.times.size() && s.times[i] <= t; i++) {
        value = s.values[i];
        mask = s.unknownMask[i];
        found = true;
    }
    return found;
}

static std::vector<Change> seqRange(const Signal& s, uint64_t t1, uint64_t t2) {
    std::vector<Change> result;
    for (size_t i = 0; i < s.times.size(); i++) {
        if (s.times[i] >= t1 && s.times[i] <= t2) {
            Change c;
            c.time = s.times[i];
            c.value = s.values[i];
            c.mask = s.unknownMask[i];
            result.push_back(c);
        }
    }
    return result;
}

static bool seqNext(const Signal& s, uint64_t t, Change& out) {
    for (size_t i = 0; i < s.times.size(); i++) {
        if (s.times[i] > t) {
            out.time = s.times[i];
            out.value = s.values[i];
            out.mask = s.unknownMask[i];
            return true;
        }
    }
    return false;
}

static std::vector<Query> buildQueries(const Waveform& wf, int count) {
    std::vector<const Signal*> usable;
    for (size_t i = 0; i < wf.signals.size(); i++) {
        if (!wf.signals[i]->times.empty()) {
            usable.push_back(wf.signals[i].get());
        }
    }
    std::vector<Query> queries;
    if (usable.empty()) {
        return queries;
    }
    std::mt19937_64 rng(12345);
    std::uniform_int_distribution<size_t> pickSignal(0, usable.size() - 1);
    for (int i = 0; i < count; i++) {
        Query q;
        q.sig = usable[pickSignal(rng)];
        std::uniform_int_distribution<uint64_t> pickTime(q.sig->times.front(), q.sig->times.back());
        q.time = pickTime(rng);
        queries.push_back(q);
    }
    return queries;
}

static double msSince(std::chrono::steady_clock::time_point start) {
    auto end = std::chrono::steady_clock::now();
    return std::chrono::duration<double, std::milli>(end - start).count();
}

static void addToChecksum(const Answer& a, uint64_t& checksum) {
    checksum += a.found + a.time + a.value + a.mask;
}

static bool sameAnswers(const std::vector<Answer>& a, const std::vector<Answer>& b, const char* name) {
    for (size_t i = 0; i < a.size(); i++) {
        if (a[i].found != b[i].found || a[i].time != b[i].time || a[i].value != b[i].value ||
            a[i].mask != b[i].mask) {
            std::printf("%s query %zu gave different results\n", name, i);
            return false;
        }
    }
    return true;
}

static bool benchValue(const std::vector<Query>& qs, double& fastMs, double& slowMs, uint64_t& checksum) {
    std::vector<Answer> fast(qs.size());
    std::vector<Answer> slow(qs.size());

    auto start = std::chrono::steady_clock::now();
    for (size_t i = 0; i < qs.size(); i++) {
        fast[i].found = qs[i].sig->valueAt(qs[i].time, fast[i].value, fast[i].mask);
    }
    fastMs = msSince(start);

    start = std::chrono::steady_clock::now();
    for (size_t i = 0; i < qs.size(); i++) {
        slow[i].found = seqValueAt(*qs[i].sig, qs[i].time, slow[i].value, slow[i].mask);
    }
    slowMs = msSince(start);

    for (size_t i = 0; i < qs.size(); i++) {
        addToChecksum(fast[i], checksum);
        addToChecksum(slow[i], checksum);
    }
    return sameAnswers(fast, slow, "value at");
}

static bool benchNext(const std::vector<Query>& qs, double& fastMs, double& slowMs, uint64_t& checksum) {
    std::vector<Answer> fast(qs.size());
    std::vector<Answer> slow(qs.size());
    Change c;

    auto start = std::chrono::steady_clock::now();
    for (size_t i = 0; i < qs.size(); i++) {
        fast[i].found = qs[i].sig->nextChange(qs[i].time, c);
        if (fast[i].found) {
            fast[i].time = c.time;
            fast[i].value = c.value;
            fast[i].mask = c.mask;
        }
    }
    fastMs = msSince(start);

    start = std::chrono::steady_clock::now();
    for (size_t i = 0; i < qs.size(); i++) {
        slow[i].found = seqNext(*qs[i].sig, qs[i].time, c);
        if (slow[i].found) {
            slow[i].time = c.time;
            slow[i].value = c.value;
            slow[i].mask = c.mask;
        }
    }
    slowMs = msSince(start);

    for (size_t i = 0; i < qs.size(); i++) {
        addToChecksum(fast[i], checksum);
        addToChecksum(slow[i], checksum);
    }
    return sameAnswers(fast, slow, "next");
}

static bool sameChanges(const std::vector<Change>& a, const std::vector<Change>& b) {
    if (a.size() != b.size()) {
        return false;
    }
    for (size_t i = 0; i < a.size(); i++) {
        if (a[i].time != b[i].time || a[i].value != b[i].value || a[i].mask != b[i].mask) {
            return false;
        }
    }
    return true;
}

static void addRangeToChecksum(const std::vector<Change>& changes, uint64_t& checksum) {
    for (size_t i = 0; i < changes.size(); i++) {
        checksum += changes[i].time + changes[i].value + changes[i].mask;
    }
}

static bool benchRange(const std::vector<Query>& qs, double& fastMs, double& slowMs, uint64_t& checksum) {
    std::vector<std::vector<Change>> fast(qs.size());
    std::vector<std::vector<Change>> slow(qs.size());

    auto start = std::chrono::steady_clock::now();
    for (size_t i = 0; i < qs.size(); i++) {
        fast[i] = qs[i].sig->rangeChanges(qs[i].time, qs[i].time + rangeWindow);
    }
    fastMs = msSince(start);

    start = std::chrono::steady_clock::now();
    for (size_t i = 0; i < qs.size(); i++) {
        slow[i] = seqRange(*qs[i].sig, qs[i].time, qs[i].time + rangeWindow);
    }
    slowMs = msSince(start);

    for (size_t i = 0; i < qs.size(); i++) {
        addRangeToChecksum(fast[i], checksum);
        addRangeToChecksum(slow[i], checksum);
        if (!sameChanges(fast[i], slow[i])) {
            std::printf("range query %zu gave different results\n", i);
            return false;
        }
    }
    return true;
}

static void printRow(const char* name, double fastMs, double slowMs, size_t count) {
    double speedup = fastMs > 0 ? slowMs / fastMs : 0;
    std::printf("%-13s %18.3f   %16.3f   %21.3f   %19.3f   %7.1fx\n", name, fastMs, fastMs * 1000.0 / count,
                slowMs, slowMs * 1000.0 / count, speedup);
}

int main(int argc, char** argv) {
    if (argc < 2) {
        std::printf("usage: wavedebug_bench <file.vcd>\n");
        return 1;
    }
    Waveform wf;
    std::string error;
    auto start = std::chrono::steady_clock::now();
    if (!parseVcd(argv[1], wf, error)) {
        std::printf("%s\n", error.c_str());
        return 1;
    }
    double loadMs = msSince(start);
    std::printf("load time: %.1f ms\n", loadMs);
    std::printf("signals: %zu\n", wf.signals.size());
    std::printf("changes: %llu\n", (unsigned long long)wf.countChanges());

    std::vector<Query> queries = buildQueries(wf, 1000);
    if (queries.empty()) {
        std::printf("no signal has any changes\n");
        return 1;
    }
    std::printf("queries: %zu per type\n\n", queries.size());

    uint64_t checksum = 0;
    double valueFast = 0, valueSlow = 0, rangeFast = 0, rangeSlow = 0, nextFast = 0, nextSlow = 0;
    if (!benchValue(queries, valueFast, valueSlow, checksum)) {
        return 1;
    }
    if (!benchRange(queries, rangeFast, rangeSlow, checksum)) {
        return 1;
    }
    if (!benchNext(queries, nextFast, nextSlow, checksum)) {
        return 1;
    }

    std::printf("query         indexed total (ms)   indexed avg (us)   sequential total (ms)   sequential avg (us)   speedup\n");
    printRow("value at", valueFast, valueSlow, queries.size());
    printRow("range", rangeFast, rangeSlow, queries.size());
    printRow("next", nextFast, nextSlow, queries.size());
    std::printf("\nall indexed and sequential results match\n");
    std::printf("checksum: %llu\n", (unsigned long long)checksum);
    return 0;
}
