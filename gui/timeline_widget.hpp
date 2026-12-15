#pragma once

#include <QWidget>
#include <vector>

#include "wavedebug/viewport.hpp"
#include "wavedebug/waveform.hpp"

class QPainter;

class TimelineWidget : public QWidget {
    Q_OBJECT

public:
    explicit TimelineWidget(QWidget* parent = nullptr);

    void setWaveform(const wavedebug::Waveform* w);
    void addSignal(const wavedebug::Signal* s);
    void removeSignal(const wavedebug::Signal* s);
    int signalCount() const;

    void setView(const wavedebug::View& v);
    wavedebug::View view() const;
    uint64_t maxTime() const;

Q_SIGNALS:
    void viewChanged();

protected:
    void paintEvent(QPaintEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void mouseReleaseEvent(QMouseEvent* event) override;

private:
    void drawAxis(QPainter& p, int plotWidth);
    void drawRow(QPainter& p, const wavedebug::Signal* s, int top, int plotWidth);
    void drawSegment(QPainter& p, const wavedebug::Signal* s, int top, int x1, int x2,
                     uint64_t value, uint64_t mask);
    void drawEdge(QPainter& p, int top, int x, uint64_t oldValue, uint64_t oldMask,
                  uint64_t newValue, uint64_t newMask);

    const wavedebug::Waveform* wf = nullptr;
    std::vector<const wavedebug::Signal*> rows;
    wavedebug::View currentView{0, 1};
    bool dragging = false;
    int dragStart = 0;
    int dragEnd = 0;
};
