#include <gtest/gtest.h>

#include "wavedebug/viewport.hpp"

using namespace wavedebug;

TEST(Viewport, TimeToX) {
    View v{0, 100};
    EXPECT_EQ(timeToX(0, v, 200), 0);
    EXPECT_EQ(timeToX(50, v, 200), 100);
    EXPECT_EQ(timeToX(100, v, 200), 200);
    EXPECT_EQ(timeToX(150, v, 200), 200);
}

TEST(Viewport, XToTime) {
    View v{0, 100};
    EXPECT_EQ(xToTime(100, v, 200), 50u);
    EXPECT_EQ(xToTime(-5, v, 200), 0u);
    EXPECT_EQ(xToTime(250, v, 200), 100u);
}

TEST(Viewport, ZoomIn) {
    View a = zoomIn(View{0, 100});
    EXPECT_EQ(a.start, 25u);
    EXPECT_EQ(a.end, 75u);

    View b = zoomIn(View{10, 11});
    EXPECT_EQ(b.start, 10u);
    EXPECT_EQ(b.end, 11u);
}

TEST(Viewport, ZoomOut) {
    View a = zoomOut(View{25, 75}, 100);
    EXPECT_EQ(a.start, 0u);
    EXPECT_EQ(a.end, 100u);

    View b = zoomOut(View{40, 60}, 100);
    EXPECT_EQ(b.start, 30u);
    EXPECT_EQ(b.end, 70u);

    View c = zoomOut(View{0, 100}, 100);
    EXPECT_EQ(c.start, 0u);
    EXPECT_EQ(c.end, 100u);
}

TEST(Viewport, ZoomTo) {
    View a = zoomTo(80, 20, 100);
    EXPECT_EQ(a.start, 20u);
    EXPECT_EQ(a.end, 80u);

    View b = zoomTo(5, 5, 100);
    EXPECT_EQ(b.start, 5u);
    EXPECT_EQ(b.end, 6u);

    View c = zoomTo(90, 500, 100);
    EXPECT_EQ(c.start, 90u);
    EXPECT_EQ(c.end, 100u);

    View d = zoomTo(100, 100, 100);
    EXPECT_EQ(d.start, 99u);
    EXPECT_EQ(d.end, 100u);
}
