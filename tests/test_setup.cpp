#include <gtest/gtest.h>

#include "wavedebug/waveform.hpp"

using namespace wavedebug;

TEST(Setup, NewWaveformIsEmpty) {
    Waveform wf;
    ASSERT_NE(wf.root, nullptr);
    EXPECT_TRUE(wf.signals.empty());
    EXPECT_TRUE(wf.byPath.empty());
}
