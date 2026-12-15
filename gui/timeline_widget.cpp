#include "timeline_widget.hpp"

#include <QMouseEvent>
#include <QPainter>
#include <algorithm>
#include <cstdlib>

using namespace wavedebug;

static const int leftMargin = 160;
static const int axisHeight = 24;
static const int rowHeight = 40;
static const QColor lineColor(0, 130, 0);
static const QColor boxColor(30, 80, 160);
static const QColor unknownColor(210, 0, 0);

TimelineWidget::TimelineWidget(QWidget* parent) : QWidget(parent) {
    setMinimumWidth(leftMargin + 100);
}

void TimelineWidget::setWaveform(const Waveform* w) {
    wf = w;
    rows.clear();
    currentView = View{0, maxTime()};
    update();
    Q_EMIT viewChanged();
}

void TimelineWidget::addSignal(const Signal* s) {
    rows.push_back(s);
    update();
}

void TimelineWidget::removeSignal(const Signal* s) {
    rows.erase(std::remove(rows.begin(), rows.end(), s), rows.end());
    update();
}

int TimelineWidget::signalCount() const {
    return int(rows.size());
}

void TimelineWidget::setView(const View& v) {
    currentView = v;
    update();
    Q_EMIT viewChanged();
}

View TimelineWidget::view() const {
    return currentView;
}

uint64_t TimelineWidget::maxTime() const {
    // a trace where everything happens at time 0 still needs a span of 1
    if (wf == nullptr || wf->lastTime == 0) {
        return 1;
    }
    return wf->lastTime;
}

void TimelineWidget::paintEvent(QPaintEvent*) {
    QPainter p(this);
    p.fillRect(rect(), Qt::white);
    int plotWidth = width() - leftMargin;

    drawAxis(p, plotWidth);
    for (size_t i = 0; i < rows.size(); i++) {
        int top = axisHeight + int(i) * rowHeight;
        p.setPen(Qt::black);
        QString path = QString::fromStdString(rows[i]->path);
        QString shown = p.fontMetrics().elidedText(path, Qt::ElideMiddle, leftMargin - 12);
        p.drawText(QRect(6, top, leftMargin - 12, rowHeight), Qt::AlignVCenter | Qt::AlignLeft, shown);
        p.setPen(QColor(230, 230, 230));
        p.drawLine(0, top + rowHeight, width(), top + rowHeight);

        p.save();
        p.setClipRect(leftMargin, top, plotWidth + 1, rowHeight);
        p.translate(leftMargin, 0);
        drawRow(p, rows[i], top, plotWidth);
        p.restore();
    }
    p.setPen(QColor(180, 180, 180));
    p.drawLine(leftMargin, 0, leftMargin, height());

    if (dragging) {
        int x1 = std::min(dragStart, dragEnd);
        int x2 = std::max(dragStart, dragEnd);
        p.fillRect(QRect(x1, 0, x2 - x1, height()), QColor(0, 120, 215, 60));
    }
}

void TimelineWidget::drawAxis(QPainter& p, int plotWidth) {
    p.setPen(QColor(180, 180, 180));
    p.drawLine(0, axisHeight, width(), axisHeight);
    for (int k = 0; k <= 4; k++) {
        int x = k * plotWidth / 4;
        uint64_t t = xToTime(x, currentView, plotWidth);
        int px = leftMargin + x;
        p.setPen(QColor(235, 235, 235));
        p.drawLine(px, axisHeight, px, height());
        p.setPen(Qt::black);
        p.drawLine(px, axisHeight - 5, px, axisHeight);

        // first and last labels are aligned inwards so they are not cut off
        int align = Qt::AlignHCenter;
        QRect box(px - 60, 0, 120, axisHeight - 5);
        if (k == 0) {
            align = Qt::AlignLeft;
            box = QRect(px + 3, 0, 120, axisHeight - 5);
        } else if (k == 4) {
            align = Qt::AlignRight;
            box = QRect(px - 123, 0, 120, axisHeight - 5);
        }
        p.drawText(box, align | Qt::AlignVCenter, QString::number(t));
    }
}

void TimelineWidget::drawRow(QPainter& p, const Signal* s, int top, int plotWidth) {
    uint64_t value = 0;
    uint64_t mask = 0;
    bool haveValue = s->valueAt(currentView.start, value, mask);
    int segStart = 0;

    std::vector<Change> changes = s->rangeChanges(currentView.start, currentView.end);
    size_t i = 0;
    while (i < changes.size()) {
        int x = timeToX(changes[i].time, currentView, plotWidth);
        size_t j = i;
        while (j + 1 < changes.size() && timeToX(changes[j + 1].time, currentView, plotWidth) == x) {
            j++;
        }
        if (haveValue) {
            drawSegment(p, s, top, segStart, x, value, mask);
        }
        if (j > i) {
            // several changes in this pixel column, one bar instead of each edge
            p.fillRect(QRect(x, top + 8, 1, rowHeight - 16), s->width == 1 ? lineColor : boxColor);
        } else if (haveValue && s->width == 1) {
            drawEdge(p, top, x, value, mask, changes[j].value, changes[j].mask);
        }
        value = changes[j].value;
        mask = changes[j].mask;
        haveValue = true;
        segStart = x;
        i = j + 1;
    }
    if (haveValue) {
        drawSegment(p, s, top, segStart, plotWidth, value, mask);
    }
}

static int levelY(int top, uint64_t value, uint64_t mask) {
    if (mask != 0) {
        return top + rowHeight / 2;
    }
    return value != 0 ? top + 8 : top + rowHeight - 8;
}

void TimelineWidget::drawSegment(QPainter& p, const Signal* s, int top, int x1, int x2,
                                 uint64_t value, uint64_t mask) {
    if (x2 <= x1) {
        return;
    }
    if (s->width == 1) {
        p.setPen(QPen(mask != 0 ? unknownColor : lineColor, 2));
        int y = levelY(top, value, mask);
        p.drawLine(x1, y, x2, y);
        return;
    }

    QColor border = mask != 0 ? unknownColor : boxColor;
    QColor fill = mask != 0 ? QColor(255, 225, 225) : QColor(225, 235, 250);
    QRect box(x1, top + 8, x2 - x1, rowHeight - 16);
    p.fillRect(box, fill);
    p.setPen(border);
    p.drawRect(box.adjusted(0, 0, -1, -1));

    QString text = QString::fromStdString(valueToString(value, mask, s->width));
    if (p.fontMetrics().horizontalAdvance(text) + 6 <= box.width()) {
        p.setPen(Qt::black);
        p.drawText(box, Qt::AlignCenter, text);
    }
}

void TimelineWidget::drawEdge(QPainter& p, int top, int x, uint64_t oldValue, uint64_t oldMask,
                              uint64_t newValue, uint64_t newMask) {
    bool unknown = oldMask != 0 || newMask != 0;
    p.setPen(QPen(unknown ? unknownColor : lineColor, 2));
    p.drawLine(x, levelY(top, oldValue, oldMask), x, levelY(top, newValue, newMask));
}

void TimelineWidget::mousePressEvent(QMouseEvent* event) {
    int x = int(event->position().x());
    if (event->button() != Qt::LeftButton || x < leftMargin || wf == nullptr) {
        return;
    }
    dragging = true;
    dragStart = x;
    dragEnd = x;
}

void TimelineWidget::mouseMoveEvent(QMouseEvent* event) {
    // mouse tracking is off, so this only runs while a button is held
    if (!dragging) {
        return;
    }
    dragEnd = std::max(leftMargin, std::min(int(event->position().x()), width()));
    update();
}

void TimelineWidget::mouseReleaseEvent(QMouseEvent* event) {
    if (!dragging || event->button() != Qt::LeftButton) {
        return;
    }
    dragging = false;
    int plotWidth = width() - leftMargin;
    if (std::abs(dragEnd - dragStart) >= 5) {
        uint64_t t1 = xToTime(dragStart - leftMargin, currentView, plotWidth);
        uint64_t t2 = xToTime(dragEnd - leftMargin, currentView, plotWidth);
        setView(zoomTo(t1, t2, maxTime()));
    } else {
        update();
    }
}
