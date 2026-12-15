#include <QApplication>
#include <QPixmap>
#include <QTextStream>

#include "main_window.hpp"
#include "timeline_widget.hpp"
#include "wavedebug/viewport.hpp"

struct Options {
    QString file;
    QString shotPath;
    QString rangeA;
    QString rangeB;
    bool haveRange = false;
};

static int fail(const QString& message) {
    QTextStream(stderr) << message << "\n";
    return 1;
}

static bool parseArgs(const QStringList& args, Options& opt) {
    for (int i = 1; i < args.size(); i++) {
        if (args[i] == "--screenshot" && i + 1 < args.size()) {
            opt.shotPath = args[++i];
        } else if (args[i] == "--range" && i + 2 < args.size()) {
            opt.rangeA = args[++i];
            opt.rangeB = args[++i];
            opt.haveRange = true;
        } else if (args[i].startsWith("--")) {
            return false;
        } else {
            opt.file = args[i];
        }
    }
    return true;
}

static bool applyRange(const Options& opt, MainWindow& w) {
    bool okA = false;
    bool okB = false;
    qulonglong t1 = opt.rangeA.toULongLong(&okA);
    qulonglong t2 = opt.rangeB.toULongLong(&okB);
    if (!okA || !okB) {
        return false;
    }
    TimelineWidget* t = w.timeline();
    t->setView(wavedebug::zoomTo(t1, t2, t->maxTime()));
    return true;
}

int main(int argc, char* argv[]) {
    QApplication app(argc, argv);
    Options opt;
    if (!parseArgs(app.arguments(), opt)) {
        return fail("usage: wavedebug_gui [file.vcd] [--screenshot out.png] [--range t1 t2]");
    }
    bool shot = !opt.shotPath.isEmpty();
    if (shot && opt.file.isEmpty()) {
        return fail("--screenshot needs a vcd file");
    }

    MainWindow w;
    QString error;
    if (!opt.file.isEmpty() && !w.loadFile(opt.file, error)) {
        if (shot) {
            return fail(error);
        }
        QTextStream(stderr) << error << "\n";
    }
    if (opt.haveRange && !applyRange(opt, w)) {
        return fail("bad range: " + opt.rangeA + " " + opt.rangeB);
    }

    if (shot) {
        w.selectFirstSignals(3);
    }
    w.resize(1000, 500);
    w.show();
    if (shot) {
        // show() lays the window out, grab() paints it, no event loop needed
        if (!w.grab().save(opt.shotPath)) {
            return fail("cannot save screenshot: " + opt.shotPath);
        }
        return 0;
    }
    return app.exec();
}
