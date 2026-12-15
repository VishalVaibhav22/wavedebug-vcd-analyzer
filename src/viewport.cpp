#include "wavedebug/viewport.hpp"

namespace wavedebug {

int timeToX(uint64_t t, const View& v, int width) {
    if (t <= v.start || v.end <= v.start) {
        return 0;
    }
    if (t >= v.end) {
        return width;
    }
    // double avoids overflow of (t - start) * width for large times
    double part = double(t - v.start) / double(v.end - v.start);
    return int(part * width);
}

uint64_t xToTime(int x, const View& v, int width) {
    if (x <= 0 || width <= 0) {
        return v.start;
    }
    if (x >= width) {
        return v.end;
    }
    double part = double(x) / double(width);
    return v.start + uint64_t(part * double(v.end - v.start));
}

View zoomIn(const View& v) {
    uint64_t span = v.end - v.start;
    if (span <= 1) {
        return v;
    }
    uint64_t centre = v.start + span / 2;
    uint64_t newSpan = span / 2;
    View result;
    result.start = centre - newSpan / 2;
    result.end = result.start + newSpan;
    return result;
}

View zoomOut(const View& v, uint64_t maxTime) {
    uint64_t span = v.end - v.start;
    // checked this way so span * 2 cannot overflow
    if (span > maxTime / 2) {
        return View{0, maxTime};
    }
    uint64_t newSpan = span * 2;
    uint64_t centre = v.start + span / 2;
    View result;
    result.start = centre < newSpan / 2 ? 0 : centre - newSpan / 2;
    result.end = result.start + newSpan;
    if (result.end > maxTime) {
        result.end = maxTime;
        result.start = maxTime - newSpan;
    }
    return result;
}

View zoomTo(uint64_t t1, uint64_t t2, uint64_t maxTime) {
    if (t1 > t2) {
        uint64_t tmp = t1;
        t1 = t2;
        t2 = tmp;
    }
    if (t1 > maxTime) {
        t1 = maxTime;
    }
    if (t2 > maxTime) {
        t2 = maxTime;
    }
    if (t1 == t2) {
        if (t1 + 1 > maxTime) {
            return View{maxTime - 1, maxTime};
        }
        return View{t1, t1 + 1};
    }
    return View{t1, t2};
}

}  // namespace wavedebug
