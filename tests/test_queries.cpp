#include <gtest/gtest.h>

#include <cstdio>

#include "test_helpers.hpp"
#include "wavedebug/vcd_parser.hpp"

using namespace wavedebug;

static bool parseText(const std::string& text, Waveform& wf, std::string& error) {
    std::string path = writeTempFile("wd_queries.vcd", text);
    bool ok = parseVcd(path, wf, error);
    std::remove(path.c_str());
    return ok;
}

static const char* queryVcd =
    "$scope module tb $end\n"
    "$var wire 1 ! clk $end\n"
    "$var wire 4 # data $end\n"
    "$var wire 1 $ idle $end\n"
    "$upscope $end\n"
    "$enddefinitions $end\n"
    "#5\n0!\n"
    "#10\nb0001 #\n"
    "#15\n1!\n"
    "#20\nb0010 #\n"
    "#25\n0!\n"
    "#30\nb1x00 #\n"
    "#40\nb0100 #\n";

TEST(Queries, ValueAt) {
    Waveform wf;
    std::string error;
    ASSERT_TRUE(parseText(queryVcd, wf, error)) << error;
    Signal* s = wf.getSignal("tb.data");
    ASSERT_NE(s, nullptr);

    uint64_t value = 99;
    uint64_t mask = 99;
    EXPECT_FALSE(s->valueAt(5, value, mask));
    EXPECT_FALSE(s->valueAt(0, value, mask));

    ASSERT_TRUE(s->valueAt(20, value, mask));
    EXPECT_EQ(value, 2u);
    EXPECT_EQ(mask, 0u);

    ASSERT_TRUE(s->valueAt(25, value, mask));
    EXPECT_EQ(value, 2u);
    EXPECT_EQ(mask, 0u);

    ASSERT_TRUE(s->valueAt(30, value, mask));
    EXPECT_EQ(value, 8u);
    EXPECT_EQ(mask, 4u);

    ASSERT_TRUE(s->valueAt(1000, value, mask));
    EXPECT_EQ(value, 4u);
    EXPECT_EQ(mask, 0u);
}

TEST(Queries, ValueAtNoChanges) {
    Waveform wf;
    std::string error;
    ASSERT_TRUE(parseText(queryVcd, wf, error)) << error;
    Signal* s = wf.getSignal("tb.idle");
    ASSERT_NE(s, nullptr);

    uint64_t value = 0;
    uint64_t mask = 0;
    EXPECT_FALSE(s->valueAt(0, value, mask));
    EXPECT_FALSE(s->valueAt(100, value, mask));
}

TEST(Queries, RangeNormal) {
    Waveform wf;
    std::string error;
    ASSERT_TRUE(parseText(queryVcd, wf, error)) << error;
    std::vector<Change> r = wf.getSignal("tb.data")->rangeChanges(20, 30);
    ASSERT_EQ(r.size(), 2u);
    EXPECT_EQ(r[0].time, 20u);
    EXPECT_EQ(r[0].value, 2u);
    EXPECT_EQ(r[0].mask, 0u);
    EXPECT_EQ(r[1].time, 30u);
    EXPECT_EQ(r[1].value, 8u);
    EXPECT_EQ(r[1].mask, 4u);
}

TEST(Queries, RangeStartBetweenChanges) {
    Waveform wf;
    std::string error;
    ASSERT_TRUE(parseText(queryVcd, wf, error)) << error;
    std::vector<Change> r = wf.getSignal("tb.data")->rangeChanges(15, 35);
    ASSERT_EQ(r.size(), 2u);
    EXPECT_EQ(r[0].time, 20u);
    EXPECT_EQ(r[1].time, 30u);
}

TEST(Queries, RangeEmpty) {
    Waveform wf;
    std::string error;
    ASSERT_TRUE(parseText(queryVcd, wf, error)) << error;
    EXPECT_TRUE(wf.getSignal("tb.data")->rangeChanges(21, 29).empty());
    EXPECT_TRUE(wf.getSignal("tb.data")->rangeChanges(41, 1000).empty());
    EXPECT_TRUE(wf.getSignal("tb.idle")->rangeChanges(0, 1000).empty());
}

TEST(Queries, RangeReversed) {
    Waveform wf;
    std::string error;
    ASSERT_TRUE(parseText(queryVcd, wf, error)) << error;
    EXPECT_TRUE(wf.getSignal("tb.data")->rangeChanges(30, 20).empty());
}

TEST(Queries, RangeCoversEverything) {
    Waveform wf;
    std::string error;
    ASSERT_TRUE(parseText(queryVcd, wf, error)) << error;
    std::vector<Change> r = wf.getSignal("tb.data")->rangeChanges(0, 1000);
    ASSERT_EQ(r.size(), 4u);
    EXPECT_EQ(r[0].time, 10u);
    EXPECT_EQ(r[0].value, 1u);
    EXPECT_EQ(r[1].time, 20u);
    EXPECT_EQ(r[2].time, 30u);
    EXPECT_EQ(r[3].time, 40u);
    EXPECT_EQ(r[3].value, 4u);
}

TEST(Queries, RangeEndsOnChange) {
    Waveform wf;
    std::string error;
    ASSERT_TRUE(parseText(queryVcd, wf, error)) << error;
    std::vector<Change> r = wf.getSignal("tb.data")->rangeChanges(11, 40);
    ASSERT_EQ(r.size(), 3u);
    EXPECT_EQ(r[0].time, 20u);
    EXPECT_EQ(r[1].time, 30u);
    EXPECT_EQ(r[2].time, 40u);
    EXPECT_EQ(r[2].value, 4u);
}

TEST(Queries, NextChange) {
    Waveform wf;
    std::string error;
    ASSERT_TRUE(parseText(queryVcd, wf, error)) << error;
    Signal* s = wf.getSignal("tb.data");

    Change c;
    ASSERT_TRUE(s->nextChange(15, c));
    EXPECT_EQ(c.time, 20u);
    EXPECT_EQ(c.value, 2u);
    EXPECT_EQ(c.mask, 0u);

    // exactly on a change gives the one after it
    ASSERT_TRUE(s->nextChange(20, c));
    EXPECT_EQ(c.time, 30u);
    EXPECT_EQ(c.value, 8u);
    EXPECT_EQ(c.mask, 4u);

    EXPECT_FALSE(s->nextChange(40, c));
    EXPECT_FALSE(s->nextChange(1000, c));
}

TEST(Queries, GetSignal) {
    Waveform wf;
    std::string error;
    ASSERT_TRUE(parseText(queryVcd, wf, error)) << error;
    Signal* s = wf.getSignal("tb.clk");
    ASSERT_NE(s, nullptr);
    EXPECT_EQ(s->path, "tb.clk");
    EXPECT_EQ(wf.getSignal("tb.nothing"), nullptr);
    EXPECT_EQ(wf.getSignal("clk"), nullptr);
}

TEST(Queries, FindSignals) {
    Waveform wf;
    std::string error;
    ASSERT_TRUE(parseText(
        "$scope module tb $end\n"
        "$var wire 1 ! rst $end\n"
        "$scope module dut $end\n"
        "$var wire 1 \" rst_n $end\n"
        "$var wire 8 # count $end\n"
        "$upscope $end\n"
        "$var wire 1 % clk $end\n"
        "$upscope $end\n"
        "$enddefinitions $end\n", wf, error)) << error;

    std::vector<std::string> r = wf.findSignals("rst");
    ASSERT_EQ(r.size(), 2u);
    EXPECT_EQ(r[0], "tb.dut.rst_n");
    EXPECT_EQ(r[1], "tb.rst");

    r = wf.findSignals("tb.");
    ASSERT_EQ(r.size(), 4u);
    EXPECT_EQ(r[0], "tb.clk");
    EXPECT_EQ(r[1], "tb.dut.count");
    EXPECT_EQ(r[2], "tb.dut.rst_n");
    EXPECT_EQ(r[3], "tb.rst");

    r = wf.findSignals("count");
    ASSERT_EQ(r.size(), 1u);
    EXPECT_EQ(r[0], "tb.dut.count");

    EXPECT_TRUE(wf.findSignals("xyz").empty());
    EXPECT_TRUE(wf.findSignals("CLK").empty());
}

TEST(Queries, CountChanges) {
    Waveform wf;
    std::string error;
    ASSERT_TRUE(parseText(queryVcd, wf, error)) << error;
    // clk 3, data 4, idle 0
    EXPECT_EQ(wf.countChanges(), 7u);
}

TEST(Queries, ValueToString) {
    EXPECT_EQ(valueToString(5, 0, 8), "00000101");
    EXPECT_EQ(valueToString(0x4, 0x3, 4), "01xx");
    EXPECT_EQ(valueToString(1, 0, 1), "1");

    std::string expected = "1" + std::string(62, '0') + "1";
    EXPECT_EQ(valueToString(0x8000000000000001ULL, 0, 64), expected);

    expected = "x" + std::string(63, '1');
    EXPECT_EQ(valueToString(0x7FFFFFFFFFFFFFFFULL, 0x8000000000000000ULL, 64), expected);
}
