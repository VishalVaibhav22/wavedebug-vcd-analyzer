#include <gtest/gtest.h>

#include <cstdio>

#include "test_helpers.hpp"
#include "wavedebug/vcd_parser.hpp"

using namespace wavedebug;

static bool parseText(const std::string& text, Waveform& wf, std::string& error) {
    std::string path = writeTempFile("wd_edge.vcd", text);
    bool ok = parseVcd(path, wf, error);
    std::remove(path.c_str());
    return ok;
}

static const char* oneSignalHeader =
    "$scope module tb $end\n"
    "$var wire 1 ! a $end\n"
    "$upscope $end\n"
    "$enddefinitions $end\n";

TEST(EdgeCases, EmptyFile) {
    Waveform wf;
    std::string error;
    EXPECT_FALSE(parseText("", wf, error));
    EXPECT_FALSE(error.empty());
}

TEST(EdgeCases, HeaderOnly) {
    Waveform wf;
    std::string error;
    ASSERT_TRUE(parseText(oneSignalHeader, wf, error)) << error;
    EXPECT_EQ(wf.signals.size(), 1u);
    EXPECT_NE(wf.getSignal("tb.a"), nullptr);
    EXPECT_EQ(wf.countChanges(), 0u);
}

TEST(EdgeCases, UnknownIdCode) {
    Waveform wf;
    std::string error;
    ASSERT_TRUE(parseText(std::string(oneSignalHeader) + "#0\n1?\n", wf, error)) << error;
    EXPECT_EQ(wf.unknownIdChanges, 1);
    EXPECT_EQ(wf.countChanges(), 0u);
}

TEST(EdgeCases, TimeOver32Bits) {
    Waveform wf;
    std::string error;
    ASSERT_TRUE(parseText(std::string(oneSignalHeader) + "#5000000000\n1!\n", wf, error)) << error;
    EXPECT_EQ(wf.lastTime, 5000000000u);
    Signal* a = wf.getSignal("tb.a");
    ASSERT_NE(a, nullptr);
    ASSERT_EQ(a->times.size(), 1u);
    EXPECT_EQ(a->times[0], 5000000000u);
}

TEST(EdgeCases, ChangeBeforeFirstTime) {
    Waveform wf;
    std::string error;
    ASSERT_TRUE(parseText(std::string(oneSignalHeader) + "1!\n#10\n0!\n", wf, error)) << error;
    Signal* a = wf.getSignal("tb.a");
    ASSERT_NE(a, nullptr);
    std::vector<uint64_t> times = {0, 10};
    std::vector<uint64_t> values = {1, 0};
    EXPECT_EQ(a->times, times);
    EXPECT_EQ(a->values, values);
}

TEST(EdgeCases, ScalarWithoutIdCode) {
    Waveform wf;
    std::string error;
    EXPECT_FALSE(parseText(std::string(oneSignalHeader) + "#0\n1\n", wf, error));
    EXPECT_FALSE(error.empty());
}

TEST(EdgeCases, SameTimeInTwoDumpvarsBlocks) {
    Waveform wf;
    std::string error;
    std::string body = "#0\n$dumpvars\n0!\n$end\n$dumpvars\n1!\n$end\n";
    ASSERT_TRUE(parseText(std::string(oneSignalHeader) + body, wf, error)) << error;
    Signal* a = wf.getSignal("tb.a");
    ASSERT_NE(a, nullptr);
    ASSERT_EQ(a->times.size(), 1u);
    EXPECT_EQ(a->times[0], 0u);
    EXPECT_EQ(a->values[0], 1u);
    EXPECT_EQ(a->unknownMask[0], 0u);
}
