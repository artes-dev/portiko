#pragma once

#include <array>

// mpv owns the playback clock and sound output. Decode just a mono scope
// signal at playback speed, with no device access and no full-track cache.
struct AudioScope final : QObject {
    // A 16 ms trace plus one window of headroom for the trigger.
    static constexpr int rate = 12000, window = 192;
    static constexpr int bufferBytes = 2 * rate * sizeof(qint16);
    QWidget *canvas;
    const QString file;
    QProcess *decoder = nullptr;
    QTimer timer;
    QByteArray pcm;
    qint64 received = 0, last = -1;
    QElapsedTimer clock;
    double origin = 0, position = 0;
    bool ready = false;
    std::array<float, window> samples{};
    float peak = 0;

    AudioScope(QWidget *canvas, const QString &file) : QObject(canvas), canvas(canvas), file(file) {
        timer.setInterval(33);
        timer.setTimerType(Qt::PreciseTimer);
        connect(&timer, &QTimer::timeout, this, &AudioScope::tick);
    }
    ~AudioScope() override { stop(); }

    void stop() {
        timer.stop();
        pcm.clear();
        if (!decoder)
            return;
        decoder->disconnect(this);
        if (decoder->state() == QProcess::NotRunning)
            decoder->deleteLater();
        else {
            // Never wait for a slow file in the GUI thread on selection changes.
            connect(decoder, &QProcess::finished, decoder, &QObject::deleteLater);
            connect(decoder, &QProcess::errorOccurred, decoder, &QObject::deleteLater);
            decoder->kill();
        }
        decoder = nullptr;
    }
    void seek() {
        stop();
        peak = 0;
        samples.fill(0);
        canvas->update();
    }
    void sync(double seconds, bool playing) {
        if (!playing || !canvas->isVisible() || canvas->window()->isMinimized()) {
            stop();
            return;
        }
        position = seconds;
        clock.start();
        if (!timer.isActive() && !decoder)
            timer.start();
    }
    void start() {
        origin = position;
        received = 0;
        last = -1;
        decoder = new QProcess(qApp);
        decoder->setStandardErrorFile(QProcess::nullDevice());
        connect(decoder, &QProcess::readyReadStandardOutput, this, [this] {
            const auto chunk = decoder->readAllStandardOutput();
            received += chunk.size();
            pcm.append(chunk);
            // Allow for the initial decoder burst and uneven packet delivery.
            if (pcm.size() > bufferBytes)
                pcm.remove(0, (pcm.size() - bufferBytes + 1) & ~1);
        });
        connect(decoder, &QProcess::errorOccurred, this, [this] { timer.stop(); });
        // Only direct audio containers. In particular, never interpret a
        // renamed playlist, URL, image sequence or concat script as audio.
        const auto containers = QStringLiteral(
            "mp3,wav,flac,ogg,mov,mp4,m4a,3gp,3g2,mj2,aac,aiff,asf,ape,wv,ac3,matroska,webm,amr,au,caf");
        const QStringList input{"-nostdin", "-loglevel", "error", "-threads", "1", "-filter_threads", "1",
                                "-protocol_whitelist", "file", "-format_whitelist", containers, "-re",
                                "-ss", QString::number(origin, 'f', 6), "-i", "file:" + file};
        const QStringList output{"-map", "0:a:0", "-vn", "-sn", "-dn", "-ac", "1", "-ar",
                                 QString::number(rate), "-flush_packets", "1", "-f", "s16le", "pipe:1"};
        decoder->start("ffmpeg", input + output);
    }
    void tick() {
        if (!decoder)
            start();
        const qint64 end = received / 2;
        const qint64 first = (received - pcm.size()) / 2;
        const qint64 playhead = qRound64((position - origin + clock.elapsed() / 1000.) * rate);
        if (pcm.size() < 4 * window) {
            if (decoder->state() == QProcess::NotRunning)
                timer.stop();
            return;
        }
        const auto at = qBound(first, playhead - window, end - window * 2);
        if (at == last)
            return;
        last = at;
        std::array<qint16, window * 2> raw;
        qFromLittleEndian<qint16>(pcm.constData() + 2 * (at - first), raw.size(), raw.data());
        // Trigger on a rising zero crossing near the middle, keeping
        // sustained pitches steady while leaving transients intact.
        auto trigger = [&] {
            for (int i = 0; i < window / 2; ++i)
                for (int x : {window + i, window - i})
                    if (raw[x - 1] <= 0 && raw[x] > 0)
                        return x;
            return window;
        };
        const int center = trigger();
        peak *= .95f;
        for (int i = 0; i < window; ++i) {
            const int x = center - window / 2 + i;
            samples[i] = (raw[x - 1] + 2 * raw[x] + raw[x + 1]) / (4.f * 32768);
            peak = qMax(peak, std::abs(samples[i]));
        }
        ready = true;
        canvas->update();
    }

    void paint(QPainter &p, const QRectF &area) const {
        if (area.width() < 16 || area.height() < 16)
            return;
        p.save();
        p.setRenderHint(QPainter::Antialiasing);
        const auto palette = canvas->palette();
        const bool light = palette.window().color().lightness() >= 128;
        const auto mid = area.center().y();
        const auto step = area.width() / (window - 1);
        const auto gain = area.height() * .42 / qMax(.10f, peak);
        auto grid = palette.windowText().color();
        grid.setAlpha(30);
        p.setPen(QPen(grid, 1));
        p.drawLine(QPointF(area.left(), mid), QPointF(area.right(), mid));
        grid.setAlpha(46);
        p.setPen(QPen(grid, 1.3, Qt::SolidLine, Qt::RoundCap));
        for (int x = -10; x <= 10; ++x)
            for (int y = -4; y <= 4; ++y)
                if (y)
                    p.drawPoint(area.center() + QPointF(x * area.width() / 20, y * area.height() / 9));

        QPainterPath trace;
        auto point = [&](int i) { return QPointF(area.left() + i * step, mid - samples[i] * gain); };
        trace.moveTo(point(0));
        for (int i = 1; i < window - 1; ++i)
            trace.quadTo(point(i), (point(i) + point(i + 1)) / 2);
        trace.lineTo(point(window - 1));
        QLinearGradient ink(area.topLeft(), area.topRight());
        ink.setColorAt(0, QColor(light ? "#8636c6" : "#e7a0ff"));
        ink.setColorAt(.48, QColor(light ? "#523bdc" : "#a9a0ff"));
        ink.setColorAt(1, QColor(light ? "#007d9a" : "#57dfed"));
        auto line = [&](qreal width, qreal opacity) {
            p.setOpacity(opacity);
            p.strokePath(trace, QPen(ink, width, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        };
        line(10, .05);
        line(5, .12);
        line(2, 1);
        p.restore();
    }
};
