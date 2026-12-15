#include "main_window.hpp"

#include <QFileDialog>
#include <QLabel>
#include <QMessageBox>
#include <QSplitter>
#include <QStatusBar>
#include <QToolBar>
#include <QTreeWidget>

#include "timeline_widget.hpp"
#include "wavedebug/vcd_parser.hpp"
#include "wavedebug/viewport.hpp"

using namespace wavedebug;

MainWindow::MainWindow() {
    setWindowTitle("WaveDebug");

    tree = new QTreeWidget;
    tree->setHeaderLabel("Signals");
    timelineView = new TimelineWidget;

    QSplitter* splitter = new QSplitter;
    splitter->addWidget(tree);
    splitter->addWidget(timelineView);
    splitter->setStretchFactor(1, 1);
    splitter->setSizes({240, 760});
    setCentralWidget(splitter);

    QToolBar* bar = addToolBar("Main");
    bar->addAction("Open", this, &MainWindow::openFile);
    bar->addAction("Zoom in", this, &MainWindow::zoomInView);
    bar->addAction("Zoom out", this, &MainWindow::zoomOutView);
    bar->addAction("Reset view", this, &MainWindow::resetView);

    statusLabel = new QLabel;
    statusBar()->addWidget(statusLabel);

    connect(tree, &QTreeWidget::itemChanged, this, &MainWindow::itemChanged);
    connect(timelineView, &TimelineWidget::viewChanged, this, &MainWindow::updateStatus);
    updateStatus();
}

bool MainWindow::loadFile(const QString& path, QString& error) {
    std::unique_ptr<Waveform> next = std::make_unique<Waveform>();
    std::string err;
    if (!parseVcd(path.toStdString(), *next, err)) {
        error = QString::fromStdString(err);
        return false;
    }
    // the timeline and tree must stop using the old waveform before it is freed
    timelineView->setWaveform(next.get());
    wf = std::move(next);
    buildTree();
    updateStatus();
    return true;
}

void MainWindow::selectFirstSignals(int count) {
    if (!wf) {
        return;
    }
    for (int i = 0; i < count && i < int(wf->signals.size()); i++) {
        auto it = signalItem.find(wf->signals[i].get());
        if (it != signalItem.end()) {
            it->second->setCheckState(0, Qt::Checked);
        }
    }
}

TimelineWidget* MainWindow::timeline() const {
    return timelineView;
}

void MainWindow::buildTree() {
    tree->blockSignals(true);
    tree->clear();
    itemSignal.clear();
    signalItem.clear();
    addScope(wf->root.get(), nullptr);
    tree->expandAll();
    tree->blockSignals(false);
}

void MainWindow::addScope(const Scope* scope, QTreeWidgetItem* parent) {
    for (size_t i = 0; i < scope->signals.size(); i++) {
        const Signal* s = scope->signals[i];
        QString text = QString::fromStdString(s->name) + " [" + QString::number(s->width) + "]";
        QTreeWidgetItem* item = parent ? new QTreeWidgetItem(parent) : new QTreeWidgetItem(tree);
        item->setText(0, text);
        item->setFlags(item->flags() | Qt::ItemIsUserCheckable);
        item->setCheckState(0, Qt::Unchecked);
        itemSignal[item] = s;
        signalItem[s] = item;
    }
    for (size_t i = 0; i < scope->children.size(); i++) {
        QTreeWidgetItem* item = parent ? new QTreeWidgetItem(parent) : new QTreeWidgetItem(tree);
        item->setText(0, QString::fromStdString(scope->children[i]->name));
        addScope(scope->children[i].get(), item);
    }
}

void MainWindow::openFile() {
    QString path = QFileDialog::getOpenFileName(this, "Open VCD file", QString(),
                                                "VCD files (*.vcd);;All files (*)");
    if (path.isEmpty()) {
        return;
    }
    QString error;
    if (!loadFile(path, error)) {
        QMessageBox::warning(this, "Cannot load file", error);
    }
}

void MainWindow::zoomInView() {
    timelineView->setView(zoomIn(timelineView->view()));
}

void MainWindow::zoomOutView() {
    timelineView->setView(zoomOut(timelineView->view(), timelineView->maxTime()));
}

void MainWindow::resetView() {
    timelineView->setView(View{0, timelineView->maxTime()});
}

void MainWindow::itemChanged(QTreeWidgetItem* item, int) {
    auto it = itemSignal.find(item);
    if (it == itemSignal.end()) {
        return;
    }
    if (item->checkState(0) == Qt::Checked) {
        timelineView->addSignal(it->second);
    } else {
        timelineView->removeSignal(it->second);
    }
    updateStatus();
}

void MainWindow::updateStatus() {
    if (!wf) {
        statusLabel->setText("no file loaded");
        return;
    }
    View v = timelineView->view();
    QString text = QString("visible %1 to %2 (%3), %4 signals selected")
                       .arg(v.start)
                       .arg(v.end)
                       .arg(QString::fromStdString(wf->timescale))
                       .arg(timelineView->signalCount());
    statusLabel->setText(text);
}
