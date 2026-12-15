#pragma once

#include <QMainWindow>
#include <memory>
#include <unordered_map>

#include "wavedebug/waveform.hpp"

class QLabel;
class QTreeWidget;
class QTreeWidgetItem;
class TimelineWidget;

class MainWindow : public QMainWindow {
    Q_OBJECT

public:
    MainWindow();

    bool loadFile(const QString& path, QString& error);
    void selectFirstSignals(int count);
    TimelineWidget* timeline() const;

private Q_SLOTS:
    void openFile();
    void zoomInView();
    void zoomOutView();
    void resetView();
    void itemChanged(QTreeWidgetItem* item, int column);
    void updateStatus();

private:
    void buildTree();
    void addScope(const wavedebug::Scope* scope, QTreeWidgetItem* parent);

    std::unique_ptr<wavedebug::Waveform> wf;
    QTreeWidget* tree;
    TimelineWidget* timelineView;
    QLabel* statusLabel;
    std::unordered_map<QTreeWidgetItem*, const wavedebug::Signal*> itemSignal;
    std::unordered_map<const wavedebug::Signal*, QTreeWidgetItem*> signalItem;
};
