#include <gtest/gtest.h>

#include <cstdio>

#include "test_helpers.hpp"
#include "wavedebug/vcd_parser.hpp"

using namespace wavedebug;

static bool parseText(const std::string& text, Waveform& wf, std::string& error) {
    std::string path = writeTempFile("wd_values.vcd", text);
    bool ok = parseVcd(path, wf, error);
    std::remove(path.c_str());
    return ok;
}

TEST(Values, ScalarChanges) {
    Waveform wf;
    std::string error;
    ASSERT_TRUE(parseText(
        "$scope module tb $end\n"
        "$var wire 1 ! clk $end\n"
        "$upscope $end\n"
        "$enddefinitions $end\n"
        "#0\n0!\n#5\n1!\n#10\n0!\n#15\n1!\n", wf, error)) << error;

    Signal* s = wf.byPath["tb.clk"];
    ASSERT_EQ(s->times.size(), 4u);
    EXPECT_EQ(s->times[0], 0u);
    EXPECT_EQ(s->times[1], 5u);
    EXPECT_EQ(s->times[2], 10u);
    EXPECT_EQ(s->times[3], 15u);
    EXPECT_EQ(s->values[0], 0u);
    EXPECT_EQ(s->values[1], 1u);
    EXPECT_EQ(s->values[2], 0u);
    EXPECT_EQ(s->values[3], 1u);
    EXPECT_EQ(s->unknownMask[1], 0u);
}

TEST(Values, VectorChange) {
    Waveform wf;
    std::string error;
    ASSERT_TRUE(parseText(
        "$scope module tb $end\n"
        "$var wire 8 # count $end\n"
        "$upscope $end\n"
        "$enddefinitions $end\n"
        "#0\nb0101 #\n", wf, error)) << error;

    Signal* s = wf.byPath["tb.count"];
    ASSERT_EQ(s->times.size(), 1u);
    EXPECT_EQ(s->values[0], 5u);
    EXPECT_EQ(s->unknownMask[0], 0u);
}

TEST(Values, UnknownBits) {
    Waveform wf;
    std::string error;
    ASSERT_TRUE(parseText(
        "$scope module tb $end\n"
        "$var wire 1 ! a $end\n"
        "$var wire 4 # v $end\n"
        "$upscope $end\n"
        "$enddefinitions $end\n"
        "#0\nx!\nb01xz #\n", wf, error)) << error;

    Signal* a = wf.byPath["tb.a"];
    ASSERT_EQ(a->times.size(), 1u);
    EXPECT_EQ(a->values[0], 0u);
    EXPECT_EQ(a->unknownMask[0], 1u);

    // bit3=0 bit2=1 bit1=x bit0=z
    Signal* v = wf.byPath["tb.v"];
    ASSERT_EQ(v->times.size(), 1u);
    EXPECT_EQ(v->values[0], 0x4u);
    EXPECT_EQ(v->unknownMask[0], 0x3u);
}

TEST(Values, ShortVectorPadding) {
    Waveform wf;
    std::string error;
    ASSERT_TRUE(parseText(
        "$scope module tb $end\n"
        "$var wire 8 # a $end\n"
        "$var wire 4 $ b $end\n"
        "$upscope $end\n"
        "$enddefinitions $end\n"
        "#0\nb11 #\nbx1 $\n", wf, error)) << error;

    Signal* a = wf.byPath["tb.a"];
    ASSERT_EQ(a->times.size(), 1u);
    EXPECT_EQ(a->values[0], 3u);
    EXPECT_EQ(a->unknownMask[0], 0u);

    // bit0=1, bit1=x, bits 2 and 3 padded with x
    Signal* b = wf.byPath["tb.b"];
    ASSERT_EQ(b->times.size(), 1u);
    EXPECT_EQ(b->values[0], 0x1u);
    EXPECT_EQ(b->unknownMask[0], 0xEu);
}

TEST(Values, LongVectorTruncated) {
    Waveform wf;
    std::string error;
    ASSERT_TRUE(parseText(
        "$scope module tb $end\n"
        "$var wire 4 # a $end\n"
        "$upscope $end\n"
        "$enddefinitions $end\n"
        "#0\nb11x0110 #\n", wf, error)) << error;

    // low 4 chars are 0110
    Signal* a = wf.byPath["tb.a"];
    ASSERT_EQ(a->times.size(), 1u);
    EXPECT_EQ(a->values[0], 6u);
    EXPECT_EQ(a->unknownMask[0], 0u);
}

TEST(Values, RepeatedValueNotStored) {
    Waveform wf;
    std::string error;
    ASSERT_TRUE(parseText(
        "$scope module tb $end\n"
        "$var wire 1 ! a $end\n"
        "$upscope $end\n"
        "$enddefinitions $end\n"
        "#0\n1!\n#5\n1!\n#10\n0!\n", wf, error)) << error;

    Signal* a = wf.byPath["tb.a"];
    ASSERT_EQ(a->times.size(), 2u);
    EXPECT_EQ(a->times[0], 0u);
    EXPECT_EQ(a->values[0], 1u);
    EXPECT_EQ(a->times[1], 10u);
    EXPECT_EQ(a->values[1], 0u);
}

TEST(Values, SameTimeKeepsLast) {
    Waveform wf;
    std::string error;
    ASSERT_TRUE(parseText(
        "$scope module tb $end\n"
        "$var wire 1 ! a $end\n"
        "$upscope $end\n"
        "$enddefinitions $end\n"
        "#0\n0!\n#5\n1!\nx!\n", wf, error)) << error;

    Signal* a = wf.byPath["tb.a"];
    ASSERT_EQ(a->times.size(), 2u);
    EXPECT_EQ(a->times[1], 5u);
    EXPECT_EQ(a->values[1], 0u);
    EXPECT_EQ(a->unknownMask[1], 1u);
}

TEST(Values, SharedIdCodeBothGetChange) {
    Waveform wf;
    std::string error;
    ASSERT_TRUE(parseText(
        "$scope module tb $end\n"
        "$var wire 1 ! a $end\n"
        "$var wire 1 ! b $end\n"
        "$upscope $end\n"
        "$enddefinitions $end\n"
        "#0\n0!\n#7\n1!\n", wf, error)) << error;

    Signal* a = wf.byPath["tb.a"];
    Signal* b = wf.byPath["tb.b"];
    ASSERT_EQ(a->times.size(), 2u);
    ASSERT_EQ(b->times.size(), 2u);
    EXPECT_EQ(a->times[1], 7u);
    EXPECT_EQ(b->times[1], 7u);
    EXPECT_EQ(a->values[1], 1u);
    EXPECT_EQ(b->values[1], 1u);
}

TEST(Values, DumpvarsBlock) {
    Waveform wf;
    std::string error;
    ASSERT_TRUE(parseText(
        "$scope module tb $end\n"
        "$var wire 1 ! clk $end\n"
        "$var wire 8 # count $end\n"
        "$upscope $end\n"
        "$enddefinitions $end\n"
        "#0\n$dumpvars\n1!\nb00000010 #\n$end\n#5\n0!\n", wf, error)) << error;

    Signal* clk = wf.byPath["tb.clk"];
    Signal* count = wf.byPath["tb.count"];
    ASSERT_EQ(clk->times.size(), 2u);
    EXPECT_EQ(clk->times[0], 0u);
    EXPECT_EQ(clk->values[0], 1u);
    ASSERT_EQ(count->times.size(), 1u);
    EXPECT_EQ(count->times[0], 0u);
    EXPECT_EQ(count->values[0], 2u);
}

TEST(Values, TimeGoesBackwards) {
    Waveform wf;
    std::string error;
    bool ok = parseText(
        "$scope module tb $end\n"
        "$var wire 1 ! a $end\n"
        "$upscope $end\n"
        "$enddefinitions $end\n"
        "#10\n1!\n#5\n0!\n", wf, error);
    EXPECT_FALSE(ok);
    EXPECT_FALSE(error.empty());
}

TEST(Values, RealChangeIgnored) {
    Waveform wf;
    std::string error;
    ASSERT_TRUE(parseText(
        "$scope module tb $end\n"
        "$var real 64 ! r $end\n"
        "$upscope $end\n"
        "$enddefinitions $end\n"
        "#0\nr3.5 !\n", wf, error)) << error;

    EXPECT_EQ(wf.ignoredReal, 1);
    EXPECT_EQ(wf.byPath["tb.r"]->times.size(), 0u);
}

TEST(Values, BadVectorCharacter) {
    Waveform wf;
    std::string error;
    bool ok = parseText(
        "$scope module tb $end\n"
        "$var wire 4 # a $end\n"
        "$upscope $end\n"
        "$enddefinitions $end\n"
        "#0\nb01q1 #\n", wf, error);
    EXPECT_FALSE(ok);
    EXPECT_FALSE(error.empty());
}

TEST(Values, LastTime) {
    Waveform wf;
    std::string error;
    ASSERT_TRUE(parseText(
        "$scope module tb $end\n"
        "$var wire 1 ! a $end\n"
        "$upscope $end\n"
        "$enddefinitions $end\n"
        "#0\n0!\n#20\n1!\n#35\n0!\n", wf, error)) << error;

    EXPECT_EQ(wf.lastTime, 35u);
}
