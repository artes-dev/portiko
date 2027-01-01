// Built into a private copy of the Qt library, so the real Blood launcher,
// worker processes, application settings, event loop and views stay in use.
#include "native/desktop.cpp"
#include <ctime>

namespace Workflow {
static double now() {
    timespec t{};
    ::clock_gettime(CLOCK_MONOTONIC, &t);
    return t.tv_sec * 1000.0 + t.tv_nsec / 1e6;
}
static void until(const char *what, const std::function<bool()> &ready) {
    auto start = now();
    while (!ready()) {
        if (now() - start > 60000)
            qFatal("Timed out during %s", what);
        QCoreApplication::processEvents(QEventLoop::AllEvents, 2);
        QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
        if (!ready())
            QThread::usleep(200);
    }
}
static void settle(int ms = 80) {
    auto end = now() + ms;
    until("settle", [=] { return now() >= end; });
}
struct Paints : QObject {
    unsigned count = 0;
    Window *startup = nullptr;
    bool eventFilter(QObject *, QEvent *event) override {
        count += event->type() == QEvent::Paint &&
                 (!startup || (!startup->scanner && startup->sorted.rowCount()));
        return false;
    }
};
static void checkCount(Window &w, int expected) {
    if (w.sorted.rowCount() != expected)
        qFatal("Wrong row count, expected %d but got %d", expected, w.sorted.rowCount());
}
static bool busy(Window &w) {
#ifdef PORTIKO_INDEXED
    if (w.searching)
        return true;
#endif
    return w.scanner || w.connecting;
}
static void scroll(Window &w, QJsonObject &result) {
    auto bar = w.grid->verticalScrollBar();
    Paints paints;
    w.grid->viewport()->installEventFilter(&paints);
    const int frames = 180, distance = 24;
    if (bar->maximum() < frames * distance)
        qFatal("Insufficient grid height");
    QList<double> latency;
    int late = 0;
    const auto start = now();
    const auto cpu = std::clock();
    for (int i = 0; i < frames; ++i) {
        const double due = start + i * (1000.0 / 60);
        until("next input", [&] { return now() >= due; });
        const auto previous = paints.count;
        const auto sent = now();
        bar->setValue((i + 1) * distance);
        until("viewport paint", [&] { return paints.count > previous; });
        const auto done = now();
        latency << done - sent;
        late += done - due > 1000.0 / 60;
    }
    std::sort(latency.begin(), latency.end());
    result["scroll_cpu_ms"] = (std::clock() - cpu) * 1000.0 / CLOCKS_PER_SEC;
    result["scroll_p95_ms"] = latency[170];
    result["late"] = late;
    result["inputs"] = latency.size();
    until("last grid images", [&] { return w.thumbnails->requested.isEmpty(); });
    for (auto key : w.thumbnails->cache.keys())
        if (w.thumbnails->cache.object(key)->image.isNull())
            qFatal("Thumbnail decode failure");
}
static void run(Window &w) {
    QJsonObject result;
    Paints paints;
    paints.startup = &w;
    w.list->viewport()->installEventFilter(&paints);
    w.list->viewport()->update();
    until("startup",
          [&] { return w.windowHandle()->isExposed() && !busy(w) && w.sorted.rowCount() && paints.count; });
    result["startup_ms"] = now() - qgetenv("PORTIKO_LAUNCH_NS").toLongLong() / 1e6;
    checkCount(w, 25000);
    w.list->viewport()->removeEventFilter(&paints);
    w.resize(1280, 800);
    const auto root = qEnvironmentVariable("PORTIKO_FIXTURES");
    auto visit = [&](const QString &path, int count, const QString &metric = {}) {
        const auto start = now();
        w.navigate(path);
        if (!metric.isEmpty()) {
            until("first rows", [&] { return w.sorted.rowCount() > 0; });
            result[metric + "_first_ms"] = now() - start;
        }
        until("complete listing", [&] { return !busy(w); });
        if (!metric.isEmpty())
            result[metric + "_full_ms"] = now() - start;
        checkCount(w, count);
    };
    settle();
    visit(root + "/away", 1);
    settle();
    visit(root + "/large", 25000, "revisit");
    settle();
    visit(root + "/tree", 80);
    settle();
    for (const auto &term : {"red", "blue", "green", "orange"}) {
        w.filter->setText(term);
        until("filter", [&] { return !busy(w); });
        settle();
        auto start = now();
        w.filter->returnPressed();
        until("recursive results", [&] { return !busy(w); });
        result[QString("search_") + term + "_ms"] = now() - start;
        checkCount(w, 80);
        w.filter->clear();
        until("exit search", [&] { return !busy(w); });
    }
    const auto mount = qEnvironmentVariable("PORTIKO_NETWORK");
    if (!mount.isEmpty()) {
        const auto count = qEnvironmentVariableIntValue("PORTIKO_NETWORK_COUNT");
        visit(mount, count, "network");
        visit(root + "/away", 1);
        settle();
        visit(mount, count, "network_return");
    }
    visit(root + "/album", 1000);
    settle();
    w.configureGridSize(192);
    auto start = now();
    w.view(true);
    until("first page of images",
          [&] { return !w.thumbnails->cache.isEmpty() && w.thumbnails->requested.isEmpty(); });
    result["photo_page_ms"] = now() - start;
    result["tiles"] = w.thumbnails->cache.size();
    settle();
    scroll(w, result);
    puts(QJsonDocument(result).toJson(QJsonDocument::Compact).constData());
    std::fflush(stdout);
    w.close();
    qApp->quit();
}
static void schedule() {
    QTimer::singleShot(0, qApp, [] {
        for (auto widget : QApplication::topLevelWidgets()) {
            if (auto w = dynamic_cast<Window *>(widget); w && !w->owner && w->isVisible()) {
                run(*w);
                return;
            }
        }
        schedule();
    });
}
Q_COREAPP_STARTUP_FUNCTION(schedule)
} // namespace Workflow
