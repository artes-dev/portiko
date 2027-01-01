// Extra instrumentation for the separate playback controls. The
// standard rendering suite uses QApplication directly and pays no timing cost.
#include <chrono>
#include <thread>

struct ProbeApplication : QApplication {
    using QApplication::QApplication;
    QWidget *canvas = nullptr;
    QVector<qint64> durations;
    static constexpr int eventCount = 240;
    QVector<double> delays;
    std::jthread sender;

    void record(MediaCanvas *view, QJsonObject &result) {
        // Fingerprint the displayed RGB pixels, excluding stride padding and
        // the unused fourth byte. Do this while paused, outside the timed run.
        auto frame = view->gpu ? view->gpu->grabFramebuffer() : view->frame;
        const auto image = frame.convertToFormat(QImage::Format_RGB888);
        if (image.isNull())
            qFatal("Missing initial frame");
        QCryptographicHash digest(QCryptographicHash::Sha256);
        for (int y = 0; y < image.height(); ++y)
            digest.addData(QByteArrayView(image.constScanLine(y), image.width() * 3));
        result["rgb"] = QString::fromLatin1(digest.result().toHex());
        result["width"] = image.width();
        result["height"] = image.height();
        durations.reserve(350);
        canvas = view->gpu ? static_cast<QWidget *>(view->gpu) : view;
    }
    void startEvents() {
        // A GUI timer would miss the stalls we want to measure. Post from
        // outside Qt and timestamp the actual enqueue, excluding scheduler
        // jitter in the sender. Only the GUI thread touches delays.
        using Clock = std::chrono::steady_clock;
        delays.reserve(eventCount);
        sender = std::jthread([this] {
            const auto start = Clock::now();
            for (int i = 1; i <= eventCount; ++i) {
                std::this_thread::sleep_until(start + std::chrono::milliseconds(20 * i));
                QMetaObject::invokeMethod(this, [this, posted = Clock::now()] {
                    delays.append(std::chrono::duration<double, std::milli>(Clock::now() - posted).count());
                }, Qt::QueuedConnection);
            }
        });
    }
    bool notify(QObject *receiver, QEvent *event) override {
        if (event->type() != QEvent::Paint || QThread::currentThread() != thread() || receiver != canvas)
            return QApplication::notify(receiver, event);
        QElapsedTimer timer;
        timer.start();
        const bool delivered = QApplication::notify(receiver, event);
        durations.append(timer.nsecsElapsed());
        return delivered;
    }
    void finish(QJsonObject &result) {
        canvas = nullptr;
        if (durations.isEmpty() || durations.size() != result["paints"].toInt())
            qFatal("Video paint counts disagree");
        std::sort(durations.begin(), durations.end());
        result["gui_paint_p95_ms"] = durations.at(qCeil(.95 * durations.size()) - 1) / 1e6;
        if (sender.joinable()) {
            sender.join();
            if (delays.size() != eventCount)
                qFatal("Missing events during playback");
            std::sort(delays.begin(), delays.end());
            result["events"] = eventCount;
            result["dispatch_ms"] = (delays.at(eventCount / 2 - 1) + delays.at(eventCount / 2)) / 2;
            result["dispatch_p95_ms"] = delays.at(qCeil(.95 * eventCount) - 1);
            result["dispatch_max_ms"] = delays.back();
        }
    }
};
