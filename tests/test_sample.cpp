#include <gtest/gtest.h>

#include <string>

#include "wavedebug/vcd_parser.hpp"

using namespace wavedebug;

static const std::string samplePath = std::string(SOURCE_DIR) + "/examples/sample.vcd";

TEST(Sample, LoadsAndHasHierarchy) {
    Waveform wf;
    std::string error;
    ASSERT_TRUE(parseVcd(samplePath, wf, error)) << error;

    EXPECT_EQ(wf.signals.size(), 6u);
    EXPECT_EQ(wf.scopeCount, 2);
    EXPECT_EQ(wf.timescale, "1ns");

    EXPECT_NE(wf.getSignal("tb.clk"), nullptr);
    EXPECT_NE(wf.getSignal("tb.rst"), nullptr);
    EXPECT_NE(wf.getSignal("tb.count"), nullptr);
    EXPECT_NE(wf.getSignal("tb.dut.clk"), nullptr);
    EXPECT_NE(wf.getSignal("tb.dut.rst"), nullptr);
    EXPECT_NE(wf.getSignal("tb.dut.count"), nullptr);

    EXPECT_EQ(wf.lastTime, 200u);
}

TEST(Sample, CountCopiesMatch) {
    Waveform wf;
    std::string error;
    ASSERT_TRUE(parseVcd(samplePath, wf, error)) << error;
    Signal* a = wf.getSignal("tb.count");
    Signal* b = wf.getSignal("tb.dut.count");
    ASSERT_NE(a, nullptr);
    ASSERT_NE(b, nullptr);

    // #0 bx, #5 b0, then one increment every 10 from #15 to #195
    EXPECT_EQ(a->times.size(), 21u);
    EXPECT_EQ(a->times, b->times);
    EXPECT_EQ(a->values, b->values);
    EXPECT_EQ(a->unknownMask, b->unknownMask);
}

TEST(Sample, ValuesByHand) {
    Waveform wf;
    std::string error;
    ASSERT_TRUE(parseVcd(samplePath, wf, error)) << error;
    Signal* clk = wf.getSignal("tb.clk");
    Signal* rst = wf.getSignal("tb.rst");
    Signal* count = wf.getSignal("tb.dut.count");
    ASSERT_NE(clk, nullptr);
    ASSERT_NE(rst, nullptr);
    ASSERT_NE(count, nullptr);

    uint64_t value = 0;
    uint64_t mask = 0;

    ASSERT_TRUE(clk->valueAt(12, value, mask));
    EXPECT_EQ(value, 0u);
    EXPECT_EQ(mask, 0u);
    ASSERT_TRUE(clk->valueAt(17, value, mask));
    EXPECT_EQ(value, 1u);

    ASSERT_TRUE(rst->valueAt(11, value, mask));
    EXPECT_EQ(value, 1u);
    ASSERT_TRUE(rst->valueAt(12, value, mask));
    EXPECT_EQ(value, 0u);

    // bx at #0 pads every bit with x
    ASSERT_TRUE(count->valueAt(3, value, mask));
    EXPECT_EQ(value, 0u);
    EXPECT_EQ(mask, 0xFFu);

    ASSERT_TRUE(count->valueAt(55, value, mask));
    EXPECT_EQ(value, 5u);
    EXPECT_EQ(mask, 0u);

    ASSERT_TRUE(count->valueAt(200, value, mask));
    EXPECT_EQ(value, 19u);
    EXPECT_EQ(mask, 0u);
}
