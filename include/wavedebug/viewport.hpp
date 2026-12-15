#pragma once

#include <cstdint>

namespace wavedebug {

struct View {
    uint64_t start;
    uint64_t end;
};

int timeToX(uint64_t t, const View& v, int width);
uint64_t xToTime(int x, const View& v, int width);
View zoomIn(const View& v);
View zoomOut(const View& v, uint64_t maxTime);
View zoomTo(uint64_t t1, uint64_t t2, uint64_t maxTime);

}  // namespace wavedebug
