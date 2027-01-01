// Benchmarks the real widgets with generated media and private settings.
// Workers must still run the normal Blood CLI, just like tests/preferences.cpp.
#define PORTIKO_TEST_NULL_AUDIO
#ifdef PORTIKO_PAINT_DIAGNOSTIC
// The control compiles this same probe against both checkouts.
#include "native/desktop.cpp"
#include "video_paint.hpp"
#else
#include "../native/desktop.cpp"
using ProbeApplication = QApplication;
#endif
#include <ctime>
#include <unistd.h>

static QElapsedTimer timer;
static double elapsed() {
    return timer.nsecsElapsed() / 1e6;
}
static double cpuTime() {
    return std::clock() * 1000.0 / CLOCKS_PER_SEC;
}
static qint64 memory() {
    QFile file("/proc/self/smaps_rollup");
    if (file.open(QIODevice::ReadOnly)) {
        for (auto line : file.readAll().split('\n'))
            if (line.startsWith("Pss:"))
                return line.simplified().split(' ').at(1).toLongLong();
    }
    return 0;
}
static void waitFor(const std::function<bool()> &ready, const char *task) {
    const auto start = elapsed();
    while (!ready()) {
        if (elapsed() - start > 15000)
            qFatal("Timed out waiting for %s", task);
        QCoreApplication::processEvents(QEventLoop::AllEvents, 3);
        QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
        if (!ready())
            QThread::usleep(500);
    }
}
static void settle(int ms) {
    auto end = elapsed() + ms;
    waitFor([&] { return elapsed() >= end; }, "settling");
}

struct PaintCounter : QObject {
    int count = 0;
    bool eventFilter(QObject *, QEvent *event) override {
        count += event->type() == QEvent::Paint;
        return false;
    }
};

int main(int argc, char **argv) {
    if (argc != 4 || QByteArray(argv[1]) != "--bench") {
        execv("build/bloodfile", argv);
        return 1;
    }
    const QString task = argv[2];
    QDir folder(argv[3]);
    QTemporaryDir home;
    if (!home.isValid() || !folder.isAbsolute() || !folder.exists())
        return 2;
    for (const auto key : {"HOME", "XDG_CONFIG_HOME", "XDG_DATA_HOME", "XDG_CACHE_HOME"})
        qputenv(key, home.path().toUtf8());
    timer.start();
    ProbeApplication app(argc, argv);
    std::setlocale(LC_NUMERIC, "C");
    app.setApplicationName("Bloodfile");
    app.setOrganizationName("Bloodfile");
    syncColors(app.palette());
    QSettings().setValue("pane", task == "video" || task == "image");
    if (task == "jpeg") {
        const auto path = folder.filePath("test.jpg");
        auto start = elapsed(), cpu = cpuTime();
        for (int i = 0; i < 96; ++i) {
            if (readThumbnail(path, "jpg", 192).size() != QSize(192, 108))
                return 8;
        }
        QJsonObject sample{{"wall_ms", elapsed() - start}, {"cpu_ms", cpuTime() - cpu}};
        puts(QJsonDocument(sample).toJson(QJsonDocument::Compact).constData());
        return 0;
    }
    Window w(folder.absolutePath());
    w.resize(1280, 800);
    w.show();
    waitFor([&] { return w.windowHandle()->isExposed() && !w.scanner && w.sorted.rowCount() > 0; },
            "listing");
    QJsonObject result{{"details_ms", elapsed()}};
    settle(150);
    result["details_kib"] = memory();
    const auto start = elapsed();
    if (task == "video") {
        if (!w.selectNames({"clip.mp4"}))
            return 4;
        waitFor([&] { return w.playback && w.playback->play->isEnabled(); }, "video preview");
        auto player = w.playback;
        auto surface = player->canvas->gpu;
        QWidget *view = surface ? static_cast<QWidget *>(surface) : player->canvas;
        PaintCounter paints;
        view->installEventFilter(&paints);
        view->update();
        waitFor([&] { return paints.count && (surface || !player->canvas->frame.isNull()); },
                "first paint");
        result["ready_ms"] = elapsed() - start;
        settle(100);
#ifdef PORTIKO_PAINT_DIAGNOSTIC
        if (qEnvironmentVariableIsSet("PORTIKO_PROBE_FULLSCREEN")) {
            player->expand->click();
            waitFor([&] { return player->fullscreen && player->fullscreen->isFullScreen(); }, "full screen");
            settle(250);
        }
        app.record(player->canvas, result);
        if (surface)
            app.startEvents();
#endif
        const auto cpu = cpuTime(), wall = elapsed();
        paints.count = 0;
        player->play->click();
        waitFor([&] { return player->ended; }, "playback");
        result["wall_ms"] = elapsed() - wall;
        result["cpu_ms"] = cpuTime() - cpu;
        result["paints"] = paints.count;
#ifdef PORTIKO_PAINT_DIAGNOSTIC
        app.finish(result);
        if (player->fullscreen) {
            player->expand->click();
            settle(120);
        }
#endif
        result["renderer"] = surface ? "OpenGL" : "raster";
        auto property = reinterpret_cast<decltype(&mpv_get_property)>(
            QLibrary::resolve(Mpv::api().lib.fileName(), "mpv_get_property"));
        for (auto key : {"frame-drop-count", "decoder-frame-drop-count"}) {
            int64_t count = 0;
            if (property && property(player->player.get(), key, MPV_FORMAT_INT64, &count) >= 0)
                result[key] = qint64(count);
        }
        result["decoder"] = player->metadata.value("hwdec-current", "no");
        result["active_kib"] = memory();
        w.togglePane();
    } else if (task == "grid" || task == "image") {
        const bool grid = task == "grid";
        if (grid) {
            w.configureGridSize(192);
            w.view(true);
            waitFor([&] { return !w.thumbnails->cache.isEmpty() && w.thumbnails->requested.isEmpty(); },
                    "first thumbnails");
        } else {
            if (!w.selectNames({"test.jpg"}))
                return 5;
            waitFor([&] { return w.paper && !w.paper->image.isNull(); }, "image");
        }
        result["ready_ms"] = elapsed() - start;
        settle(150);
        auto splitter = qobject_cast<QSplitter *>(w.views->parentWidget());
        auto bar = w.grid->verticalScrollBar();
        PaintCounter paints;
        QWidget *surface = grid ? w.grid->viewport() : static_cast<QWidget *>(w.paper);
        if (!grid && w.paper->surface)
            surface = w.paper->surface;
        surface->installEventFilter(&paints);
        auto gl = qobject_cast<QOpenGLWidget *>(surface);
        result["renderer"] = gl && gl->isValid() ? "OpenGL" : "raster";
        if (grid && bar->maximum() < 480)
            return 6;
        const auto cpu = cpuTime(), wall = elapsed();
        QList<double> latency;
        for (int i = 0; i < 120; ++i) {
            // Same 50 Hz input stream on both backends. Do not count a
            // software paint as a new display refresh.
            waitFor([&] { return elapsed() >= wall + 20 * i; }, "next input");
            auto sent = elapsed();
            int previous = paints.count;
            int step = i < 60 ? i + 1 : 119 - i;
            if (grid)
                bar->setValue(step * 8);
            else
                splitter->setSizes({670 - step * 3, 360 + step * 3});
            waitFor([&] { return paints.count > previous; }, "repaint");
            latency << elapsed() - sent;
        }
        std::sort(latency.begin(), latency.end());
        result["paint_p95_ms"] = latency.at(113);
        result["wall_ms"] = elapsed() - wall;
        result["cpu_ms"] = cpuTime() - cpu;
        result["paints"] = paints.count;
        result["active_kib"] = memory();
        if (grid)
            w.view(false);
        else
            w.togglePane();
    } else
        return 7;
    settle(500);
    result["after_kib"] = memory();
    puts(QJsonDocument(result).toJson(QJsonDocument::Compact).constData());
    return 0;
}
