#include <gtest/gtest.h>

#include <cstdio>

#include "test_helpers.hpp"
#include "wavedebug/vcd_parser.hpp"

using namespace wavedebug;

TEST(Header, NestedScopes) {
    std::string path = writeTempFile("wd_nested.vcd",
        "$timescale 1ns $end\n"
        "$scope module tb $end\n"
        "$var wire 1 ! clk $end\n"
        "$scope module dut $end\n"
        "$var wire 8 # count $end\n"
        "$upscope $end\n"
        "$upscope $end\n"
        "$enddefinitions $end\n");
    Waveform wf;
    std::string error;
    bool ok = parseVcd(path, wf, error);
    std::remove(path.c_str());

    ASSERT_TRUE(ok) << error;
    EXPECT_EQ(wf.byPath.count("tb.clk"), 1u);
    EXPECT_EQ(wf.byPath.count("tb.dut.count"), 1u);
    EXPECT_EQ(wf.scopeCount, 2);
    ASSERT_EQ(wf.root->children.size(), 1u);
    Scope* tb = wf.root->children[0].get();
    EXPECT_EQ(tb->name, "tb");
    ASSERT_EQ(tb->children.size(), 1u);
    EXPECT_EQ(tb->children[0]->name, "dut");
}

TEST(Header, SharedIdCode) {
    std::string path = writeTempFile("wd_shared.vcd",
        "$scope module tb $end\n"
        "$var wire 1 ! a $end\n"
        "$var wire 1 ! b $end\n"
        "$upscope $end\n"
        "$enddefinitions $end\n");
    Waveform wf;
    std::string error;
    bool ok = parseVcd(path, wf, error);
    std::remove(path.c_str());

    ASSERT_TRUE(ok) << error;
    ASSERT_EQ(wf.byIdCode.count("!"), 1u);
    EXPECT_EQ(wf.byIdCode["!"].size(), 2u);
}

TEST(Header, VarWithRange) {
    std::string path = writeTempFile("wd_range.vcd",
        "$scope module tb $end\n"
        "$var wire 8 # count [7:0] $end\n"
        "$upscope $end\n"
        "$enddefinitions $end\n");
    Waveform wf;
    std::string error;
    bool ok = parseVcd(path, wf, error);
    std::remove(path.c_str());

    ASSERT_TRUE(ok) << error;
    ASSERT_EQ(wf.signals.size(), 1u);
    EXPECT_EQ(wf.signals[0]->name, "count");
    EXPECT_EQ(wf.signals[0]->width, 8);
}

TEST(Header, TimescaleSplitOrJoined) {
    std::string path1 = writeTempFile("wd_ts1.vcd",
        "$timescale 1 ns $end\n"
        "$enddefinitions $end\n");
    std::string path2 = writeTempFile("wd_ts2.vcd",
        "$timescale 1ns $end\n"
        "$enddefinitions $end\n");
    Waveform wf1;
    Waveform wf2;
    std::string error;
    bool ok1 = parseVcd(path1, wf1, error);
    bool ok2 = parseVcd(path2, wf2, error);
    std::remove(path1.c_str());
    std::remove(path2.c_str());

    ASSERT_TRUE(ok1);
    ASSERT_TRUE(ok2);
    EXPECT_EQ(wf1.timescale, "1ns");
    EXPECT_EQ(wf2.timescale, "1ns");
}

TEST(Header, WideSignalSkipped) {
    std::string path = writeTempFile("wd_wide.vcd",
        "$scope module tb $end\n"
        "$var wire 70 # big $end\n"
        "$upscope $end\n"
        "$enddefinitions $end\n");
    Waveform wf;
    std::string error;
    bool ok = parseVcd(path, wf, error);
    std::remove(path.c_str());

    ASSERT_TRUE(ok) << error;
    EXPECT_EQ(wf.byPath.count("tb.big"), 0u);
    EXPECT_EQ(wf.skippedWide, 1);
}

TEST(Header, MissingEnddefinitions) {
    std::string path = writeTempFile("wd_noend.vcd",
        "$scope module tb $end\n"
        "$var wire 1 ! clk $end\n"
        "$upscope $end\n");
    Waveform wf;
    std::string error;
    bool ok = parseVcd(path, wf, error);
    std::remove(path.c_str());

    EXPECT_FALSE(ok);
    EXPECT_FALSE(error.empty());
}

TEST(Header, VarTooFewTokens) {
    std::string path = writeTempFile("wd_shortvar.vcd",
        "$scope module tb $end\n"
        "$var wire 1 ! $end\n"
        "$upscope $end\n"
        "$enddefinitions $end\n");
    Waveform wf;
    std::string error;
    bool ok = parseVcd(path, wf, error);
    std::remove(path.c_str());

    EXPECT_FALSE(ok);
    EXPECT_FALSE(error.empty());
}

TEST(Header, UpscopeAtRoot) {
    std::string path = writeTempFile("wd_upscope.vcd",
        "$upscope $end\n"
        "$enddefinitions $end\n");
    Waveform wf;
    std::string error;
    bool ok = parseVcd(path, wf, error);
    std::remove(path.c_str());

    EXPECT_FALSE(ok);
    EXPECT_FALSE(error.empty());
}

TEST(Header, MissingFile) {
    Waveform wf;
    std::string error;
    bool ok = parseVcd("/no/such/dir/missing.vcd", wf, error);

    EXPECT_FALSE(ok);
    EXPECT_FALSE(error.empty());
}
