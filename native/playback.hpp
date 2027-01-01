#pragma once

#include "decoder_memory.hpp"
#include <mpv/client.h>
#include <mpv/render.h>

// Load the decoder and its dependencies on first media selection, never on
// directory listing, thumbnail generation or text/image inspection.
struct Mpv {
    QLibrary lib{"mpv", 2};
    bool available = false;
#define MPV_FUNCTION(name) decltype(&mpv_##name) name = nullptr
    MPV_FUNCTION(create);
    MPV_FUNCTION(initialize);
    MPV_FUNCTION(terminate_destroy);
    MPV_FUNCTION(set_option_string);
    MPV_FUNCTION(command_async);
    MPV_FUNCTION(observe_property);
    MPV_FUNCTION(wait_event);
    MPV_FUNCTION(set_wakeup_callback);
    MPV_FUNCTION(render_context_create);
    MPV_FUNCTION(render_context_set_update_callback);
    MPV_FUNCTION(render_context_update);
    MPV_FUNCTION(render_context_render);
    MPV_FUNCTION(render_context_free);
#undef MPV_FUNCTION
    Mpv() {
        lib.setLoadHints(QLibrary::PreventUnloadHint);
        if (!lib.load())
            return;
#define LOAD(name)                                                                                         \
    if (!(name = reinterpret_cast<decltype(name)>(lib.resolve("mpv_" #name))))                             \
    return
        LOAD(create);
        LOAD(initialize);
        LOAD(terminate_destroy);
        LOAD(set_option_string);
        LOAD(command_async);
        LOAD(observe_property);
        LOAD(wait_event);
        LOAD(set_wakeup_callback);
        LOAD(render_context_create);
        LOAD(render_context_set_update_callback);
        LOAD(render_context_update);
        LOAD(render_context_render);
        LOAD(render_context_free);
#undef LOAD
        available = true;
    }
    static const Mpv &api() {
        static const Mpv instance;
        return instance;
    }
    using Handle = std::shared_ptr<mpv_handle>;
    static Handle make(bool audioFile) {
        const auto &mpv = api();
        if (!mpv.available)
            return {};
        Handle handle(mpv.create(), [destroy = mpv.terminate_destroy](mpv_handle *p) {
            if (!p)
                return;
            // Closing a decoder can wait for outstanding I/O.
            if (qApp && !QCoreApplication::closingDown() && QThread::currentThread() == qApp->thread())
                QThreadPool::globalInstance()->start([destroy, p] { destroy(p); });
            else
                destroy(p);
        });
        if (!handle)
            return {};
        // A preview is a single local file. Do not run scripts, resolve
        // playlists, search for sidecars or follow external media references.
        const char *options[][2] = {{"vo", "libmpv"},
                                    {"pause", "yes"},
                                    {"keep-open", "yes"},
                                    {"load-scripts", "no"},
                                    {"ytdl", "no"},
                                    {"access-references", "no"},
                                    {"demuxer", "lavf"},
                                    {"demuxer-lavf-o", "protocol_whitelist=fd"},
                                    {"sub-auto", "no"},
                                    {"audio-file-auto", "no"},
                                    {"audio-display", "no"},
                                    {"osd-level", "0"},
                                    {"cache", "no"},
                                    {"demuxer-max-bytes", "8MiB"},
                                    {"demuxer-max-back-bytes", "1MiB"},
                                    {"vd-lavc-threads", "2"}};
        for (const auto &pair : options)
            if (mpv.set_option_string(handle.get(), pair[0], pair[1]) < 0)
                return {};
        // Each additional hardware decode thread can retain several full-size
        // surfaces. Let the codec size its own reference pool and keep just
        // one decode thread feeding it. Older mpv versions lack this option.
        if (!audioFile)
            mpv.set_option_string(handle.get(), "hwdec-threads", "1");
        mpv.set_option_string(handle.get(), "autoload-files", "no");
#ifdef PORTIKO_TEST_NULL_AUDIO
        // The headless test build uses mpv's clocked output instead of a physical sound card.
        mpv.set_option_string(handle.get(), "ao", "null");
#endif
        // Only accept artwork inside this file, never scan the folder for covers.
        if (audioFile && mpv.set_option_string(handle.get(), "cover-art-auto", "no") >= 0)
            mpv.set_option_string(handle.get(), "audio-display", "embedded-first");
        if (mpv.initialize(handle.get()) < 0)
            return {};
        return handle;
    }
};

#include "video_surface.hpp"
#include "audio_scope.hpp"

inline QString playTime(double seconds) {
    const int t = int(qBound(0.0, seconds, double(INT_MAX)));
    const auto digits = [](int n) { return QString::number(n).rightJustified(2, '0'); };
    return (t >= 3600 ? QString::number(t / 3600) + ":" : QString()) + digits(t / 60 % 60) + ":" +
           digits(t % 60);
}

struct MediaCanvas : QAbstractButton {
    mpv_render_context *render = nullptr;
    VideoSurface *gpu = nullptr;
    QImage frame;
    QSize aspect;
    QString audioLabel;
    AudioScope *scope = nullptr;
    int rotation = 0;
    bool dirty = false, converting = false;

    QRect scopeRect() const {
        const int h = audioLabel.isEmpty() ? qMin(height() / 3, 96)
                                           : qMin(height() - 2 * fontMetrics().height(), width() / 2);
        const int top = audioLabel.isEmpty() ? height() - h : (height() - h - fontMetrics().height()) / 2;
        return QRect(12, top, width() - 24, h);
    }
    QRect targetRect() const {
        auto target = rect();
        if (scope && scope->ready)
            target.setBottom(scopeRect().top() - 6);
        if (!aspect.isEmpty()) {
            const auto center = target.center();
            target.setSize(aspect.scaled(target.size(), Qt::KeepAspectRatio));
            target.moveCenter(center);
        }
        return target;
    }
    QSize outputSize() const {
        auto pixels = targetRect().size() * devicePixelRatioF();
        return rotation % 180 ? pixels.transposed() : pixels;
    }
    // Only the destination image and the mpv context cross the thread boundary.
    static void convert(mpv_render_context *render, QImage &frame) {
        const auto size = frame.size();
        int dims[] = {size.width(), size.height()};
        size_t stride = frame.bytesPerLine();
        int blocking = 0;
        char format[] = "bgr0";
        mpv_render_param params[] = {{MPV_RENDER_PARAM_SW_SIZE, dims},
                                     {MPV_RENDER_PARAM_SW_FORMAT, format},
                                     {MPV_RENDER_PARAM_SW_STRIDE, &stride},
                                     {MPV_RENDER_PARAM_SW_POINTER, frame.bits()},
                                     {MPV_RENDER_PARAM_BLOCK_FOR_TARGET_TIME, &blocking},
                                     {MPV_RENDER_PARAM_INVALID, nullptr}};
        if (Mpv::api().render_context_render(render, params) < 0)
            frame.fill(Qt::black);
    }

    MediaCanvas() {
        setObjectName("videoCanvas");
        setAccessibleName("Play or pause video");
        setFocusPolicy(Qt::TabFocus);
        setCursor(Qt::PointingHandCursor);
        setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Expanding);
        setMinimumHeight(120);
    }
    void paintEvent(QPaintEvent *) override {
        if (gpu)
            return;
        QPainter painter(this);
        const bool tracing = scope && scope->ready;
        if (tracing)
            scope->paint(painter, scopeRect());
        if (!audioLabel.isEmpty()) {
            int y = scopeRect().bottom();
            if (!tracing) {
                const int side = qBound(40, height() / 3, 80);
                auto center = rect().center() - QPoint(0, fontMetrics().height());
                painter.setRenderHint(QPainter::Antialiasing);
                auto color = palette().highlight().color();
                color.setAlpha(isDown() ? 85 : 45);
                painter.setBrush(color);
                painter.setPen(Qt::NoPen);
                painter.drawEllipse(center, side / 2, side / 2);
                ::icon("music", accent)
                    .paint(&painter, QRect(center.x() - side / 4, center.y() - side / 4, side / 2, side / 2));
                y = center.y() + side / 2;
            }
            painter.setPen(palette().windowText().color());
            painter.drawText(QRect(0, y + 8, width(), fontMetrics().height()),
                             Qt::AlignCenter,
                             fontMetrics().elidedText(audioLabel, Qt::ElideMiddle, width() - 12));
            return;
        }
        if (!render || !isEnabled()) {
            painter.fillRect(rect(), Qt::black);
            return;
        }
        // Have mpv scale into a reusable, display-sized buffer. Avoid a
        // full-resolution copy of each decoded frame in the file browser.
        auto target = targetRect();
        if (window()->isFullScreen())
            painter.fillRect(rect(), Qt::black);
        // Render unrotated frames and apply the camera orientation here.
        // Older libmpv software renderers can crop rotated frames incorrectly.
        if (rotation) {
            const auto center = QRectF(target).center();
            painter.translate(center);
            painter.rotate(rotation);
            if (rotation % 180)
                target = target.transposed();
            target.moveTopLeft(QPoint(-target.width() / 2, -target.height() / 2));
        }
        auto size = target.size() * devicePixelRatioF();
        // While the worker owns the renderer, paint the previous image at
        // the new size. The next paint after completion corrects the buffer.
        if (!converting && frame.size() != size) {
            frame = QImage(size, QImage::Format_RGB32);
            frame.fill(Qt::black);
            dirty = true;
        }
        if (!converting && dirty && !frame.isNull()) {
            dirty = false;
            convert(render, frame);
        }
        painter.drawImage(target, frame);
        if (isDown())
            painter.fillRect(target, QColor(0, 0, 0, 36));
    }
};

struct MediaTimeline : QSlider {
    MediaTimeline() : QSlider(Qt::Horizontal) {
        setRange(0, 10000);
        setAccessibleName("Seek video");
        setObjectName("videoPosition");
        setTracking(false);
        setCursor(Qt::PointingHandCursor);
    }
    void pointAt(QMouseEvent *event) {
        QStyleOptionSlider opt;
        initStyleOption(&opt);
        const int handle = style()->pixelMetric(QStyle::PM_SliderLength, &opt, this);
        setSliderPosition(QStyle::sliderValueFromPosition(
            minimum(), maximum(), event->position().x() - handle / 2, width() - handle, opt.upsideDown));
    }
    void mousePressEvent(QMouseEvent *event) override {
        if (event->button() != Qt::LeftButton)
            return QSlider::mousePressEvent(event);
        setSliderDown(true);
        pointAt(event);
    }
    void mouseMoveEvent(QMouseEvent *event) override {
        if (isSliderDown())
            pointAt(event);
        else
            QSlider::mouseMoveEvent(event);
    }
    void mouseReleaseEvent(QMouseEvent *event) override {
        if (event->button() != Qt::LeftButton || !isSliderDown())
            return QSlider::mouseReleaseEvent(event);
        pointAt(event);
        setSliderDown(false);
    }
};

// One player belongs to one selected file. No decoder callbacks retain a
// Window, and all interaction with widgets takes place on the GUI thread.
struct MediaPreview : QWidget {
    MediaCanvas *canvas = new MediaCanvas;
    MediaTimeline *timeline = new MediaTimeline;
    QLabel *clock = label("00:00 / 00:00");
    QLabel *status = label("Loading video…");
    QToolButton *play = new QToolButton, *mute = new QToolButton, *expand = new QToolButton;
    QSlider *volume = new QSlider(Qt::Horizontal);
    QWidget *panel = new QWidget;
    QWidget *fullscreen = nullptr;
    Qt::WindowStates beforeFullscreen;
    MediaFields *fields;
    const QString file;
    const bool audioFile;
    const quint64 bytes, modified;
    Mpv::Handle player;
    std::optional<DecoderMemory::FrameCopies> copying;
    QMap<QString, QString> metadata;
    double duration = 0, position = 0;
    bool paused = true, ended = false, loaded = false, failed = false;
    std::atomic_bool pendingPoll{false};
    QElapsedTimer lastPosition;
    QThreadPool conversions;
    QFutureWatcher<qint64> converted;
    QImage nextFrame;
    int slowFrames = 0;
    bool singleScaler = false;

    static void control(QToolButton *button, QStyle::StandardPixmap glyph, const QString &hint) {
        button->setAutoRaise(true);
        button->setIcon(button->style()->standardIcon(glyph));
        button->setToolTip(hint);
        button->setAccessibleName(hint);
    }
    MediaPreview(QWidget *parent, MediaFields *info, const QString &path, const Entry &entry)
        : QWidget(parent), fields(info), file(path), audioFile(audioFormats().contains(entry.ext())),
          bytes(entry.size), modified(entry.modified) {
        if (audioFile) {
            canvas->scope = new AudioScope(canvas, file);
            canvas->setAccessibleName("Play or pause audio");
            timeline->setAccessibleName("Seek audio");
            status->setText("Loading audio…");
            expand->hide();
        }
        column(this)->addWidget(panel);
        auto layout = column(panel);
        layout->setSpacing(2);
        status->setWordWrap(true);
        status->setAlignment(Qt::AlignCenter);
        layout->addWidget(status, 1);
        layout->addWidget(canvas, 1);
        layout->addWidget(timeline);
        canvas->hide();
        canvas->setEnabled(false);
        control(play, QStyle::SP_MediaPlay, "Play");
        control(mute, QStyle::SP_MediaVolume, "Mute");
        fullscreenIcon();
        play->setEnabled(false);
        expand->setEnabled(false);
        timeline->setEnabled(false);
        mute->setCheckable(true);
        volume->setRange(0, 100);
        volume->setValue(100);
        volume->setAccessibleName("Volume");
        volume->setMinimumWidth(20);
        volume->setMaximumWidth(88);
        volume->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
        clock->setAlignment(Qt::AlignCenter);
        auto controls = row(nullptr, 3);
        controls->addWidget(play);
        controls->addWidget(clock);
        controls->addStretch();
        controls->addWidget(mute);
        controls->addWidget(volume, 1);
        controls->addWidget(expand);
        layout->addLayout(controls);
        audioControls(false);
        connect(play, &QToolButton::clicked, this, [this] { toggle(); });
        connect(canvas, &QAbstractButton::clicked, this, [this] { toggle(); });
        connect(timeline, &QSlider::sliderMoved, this,
                [this](int value) { updateClock(duration * value / 10000); });
        connect(timeline, &QSlider::valueChanged, this, [this](int value) {
            command("seek", QByteArray::number(value / 100.0), "absolute-percent+exact");
        });
        connect(mute, &QToolButton::toggled, this, [this](bool on) {
            command("set", "mute", on ? "yes" : "no");
            control(mute, on ? QStyle::SP_MediaVolumeMuted : QStyle::SP_MediaVolume,
                    on ? "Unmute" : "Mute");
        });
        connect(volume, &QSlider::valueChanged, this, [this](int value) {
            command("set", "volume", QByteArray::number(value));
            if (value)
                mute->setChecked(false);
        });
        connect(expand, &QToolButton::clicked, this, [this] { toggleFullscreen(); });
        auto startup = new QFutureWatcher<Mpv::Handle>(this);
        connect(startup, &QFutureWatcherBase::finished, this, [this, startup] {
            startup->deleteLater();
            if (failed)
                return;
            player = startup->result();
            if (!player) {
                fail("Media preview unavailable. Install libmpv to enable playback.");
                return;
            }
            start();
        });
        startup->setFuture(QtConcurrent::run(Mpv::make, audioFile));
        QTimer::singleShot(12000, this, [this] {
            if (!play->isEnabled() && !failed)
                fail(loaded ? "No playable media track found." : "Media preview timed out.");
        });
    }

    void audioControls(bool enabled) {
        mute->setVisible(enabled);
        volume->setVisible(enabled);
    }
    void fullscreenIcon() {
        control(expand, fullscreen ? QStyle::SP_TitleBarNormalButton : QStyle::SP_TitleBarMaxButton,
                fullscreen ? "Exit full screen" : "Full screen");
        expand->setIcon(QIcon::fromTheme(fullscreen ? "view-restore" : "view-fullscreen", expand->icon()));
    }
    // Reparenting a GL widget to another window destroys its context. Use
    // the existing top-level window as a host for the accelerated player.
    void leaveOverlay() {
        auto host = std::exchange(fullscreen, nullptr);
        qApp->removeEventFilter(this);
        layout()->addWidget(panel);
        panel->show();
        host->setWindowState(beforeFullscreen);
        fullscreenIcon();
        canvas->setFocus();
    }
    bool eventFilter(QObject *watched, QEvent *event) override {
        if (watched == fullscreen && event->type() == QEvent::Resize)
            panel->setGeometry(fullscreen->rect());
        if (event->type() == QEvent::KeyPress && QApplication::activeWindow() == fullscreen) {
            auto key = static_cast<QKeyEvent *>(event)->key();
            if (key == Qt::Key_Escape) {
                leaveOverlay();
                return true;
            }
            if (key == Qt::Key_Space) {
                toggle();
                return true;
            }
        }
        return false;
    }
    void toggleFullscreen() {
        if (fullscreen) {
            if (canvas->gpu)
                leaveOverlay();
            else
                fullscreen->close();
            return;
        }
        if (canvas->gpu) {
            fullscreen = window();
            beforeFullscreen = fullscreen->windowState();
            panel->setParent(fullscreen);
            panel->setAutoFillBackground(true);
            panel->setGeometry(fullscreen->rect());
            panel->show();
            panel->raise();
            qApp->installEventFilter(this);
            fullscreenIcon();
            fullscreen->showFullScreen();
            canvas->setFocus();
            return;
        }
        auto dialog = new QDialog(this);
        fullscreen = dialog;
        fullscreen->setWindowTitle(QFileInfo(file).fileName());
        fullscreen->setAttribute(Qt::WA_DeleteOnClose);
        column(fullscreen)->addWidget(panel);
        fullscreenIcon();
        connect(dialog, &QDialog::finished, this, [this] {
            fullscreen = nullptr;
            layout()->addWidget(panel);
            panel->show();
            fullscreenIcon();
        });
        auto space = new QShortcut(Qt::Key_Space, fullscreen);
        connect(space, &QShortcut::activated, this, [this] { toggle(); });
        panel->show();
        fullscreen->showFullScreen();
        canvas->setFocus();
    }
    // Automatic keeps the raster widget and lets mpv choose a supported
    // decoder. Direct rendering is opt-in so GL startup and driver memory
    // are never required to open a folder or listen to an audio file.
    bool prepareRenderer() {
        const auto mode = audioFile ? QString("off") : Acceleration::mode();
        if ((mode == "video" || mode == "on") && Acceleration::supported()) {
            auto surface = std::make_unique<VideoSurface>(canvas);
            column(canvas)->addWidget(surface.get());
            canvas->show();
            if (surface->initialize(player.get())) {
                DecoderMemory::prepare(DecoderMemory::Work::Video);
                canvas->gpu = surface.release();
                canvas->render = canvas->gpu->renderer;
                return true;
            }
            canvas->hide();
        }
        const auto &mpv = Mpv::api();
        mpv.set_option_string(player.get(), "video-rotate", "no");
        const bool copies = Acceleration::useDecoder(mode);
        if (copies)
            copying.emplace();
        else if (!audioFile)
            DecoderMemory::prepare(DecoderMemory::Work::Video);
        mpv.set_option_string(player.get(), "hwdec", copies ? "auto-copy" : "no");
        if (!audioFile) {
            // A single scaling pass avoids overlapping filter work on small
            // outputs. Older mpv versions may have no zimg controls.
            singleScaler = mpv.set_option_string(player.get(), "zimg-threads", "1") >= 0;
            conversions.setMaxThreadCount(1);
            connect(&converted, &QFutureWatcherBase::finished, this, &MediaPreview::frameReady);
        }
        char api[] = MPV_RENDER_API_TYPE_SW;
        mpv_render_param params[] = {{MPV_RENDER_PARAM_API_TYPE, api}, {MPV_RENDER_PARAM_INVALID, nullptr}};
        return mpv.render_context_create(&canvas->render, player.get(), params) >= 0;
    }
    void start() {
        const auto &mpv = Mpv::api();
        if (!prepareRenderer()) {
            fail("Cannot initialize video output.");
            return;
        }
        if (canvas->gpu) {
            mpv.render_context_set_update_callback(canvas->render, [](void *context) {
                QMetaObject::invokeMethod(static_cast<VideoSurface *>(context), "update", Qt::QueuedConnection);
            }, canvas->gpu);
        } else
            mpv.render_context_set_update_callback(canvas->render, wake, this);
        mpv.set_wakeup_callback(player.get(), wake, this);
        for (auto name : {"duration",
                          "time-pos",
                          "pause",
                          "eof-reached",
                          "seekable",
                          "width",
                          "height",
                          "video-format",
                          "hwdec-current",
                          "container-fps",
                          "current-tracks/video/demux-rotation",
                          "audio-codec-name",
                          "audio-params/samplerate",
                          "audio-params/hr-channels",
                          "video-params/aspect",
                          "metadata/by-key/title",
                          "metadata/by-key/creation_time",
                          "metadata/by-key/artist",
                          "metadata/by-key/album",
                          "metadata/by-key/date",
                          "metadata/by-key/genre"})
            mpv.observe_property(player.get(), 0, name, MPV_FORMAT_STRING);
        command("loadfile", QFile::encodeName(file));
    }
    void command(QByteArray name, QByteArray value = {}, QByteArray option = {}) {
        if (!player || failed)
            return;
        const char *args[] = {name.constData(), value.isNull() ? nullptr : value.constData(),
                              option.isNull() ? nullptr : option.constData(), nullptr};
        Mpv::api().command_async(player.get(), 0, args);
    }
    void toggle() {
        if (!loaded || failed)
            return;
        if (ended) {
            command("seek", "0", "absolute+exact");
            command("set", "pause", "no");
        } else
            command("cycle", "pause");
    }
    void updateClock(double seconds) { clock->setText(playTime(seconds) + " / " + playTime(duration)); }
    void fail(const QString &reason) {
        failed = true;
        status->setText(reason);
        status->show();
        canvas->hide();
        play->hide();
        timeline->hide();
        audioControls(false);
        clock->hide();
        expand->setVisible(fullscreen != nullptr);
        release();
    }
    void release() {
        if (canvas->scope)
            canvas->scope->stop();
        if (!player)
            return;
        const auto &mpv = Mpv::api();
        mpv.set_wakeup_callback(player.get(), nullptr, nullptr);
        if (canvas->gpu) {
            if (fullscreen)
                leaveOverlay();
            canvas->gpu->release();
            canvas->render = nullptr;
        } else if (canvas->render) {
            // mpv requires all calls on a render context to be serialized.
            // This pool only ever has one frame, independent of file I/O.
            if (canvas->converting)
                converted.waitForFinished();
            mpv.render_context_set_update_callback(canvas->render, nullptr, nullptr);
            mpv.render_context_free(canvas->render);
            canvas->render = nullptr;
        }
        player.reset();
        copying.reset();
        reclaimAfterBrowse();
    }
    ~MediaPreview() override { release(); }

    static void wake(void *context) {
        auto self = static_cast<MediaPreview *>(context);
        // libmpv can signal properties and frame readiness in the same burst.
        // A single poll drains all events and requests the newest frame.
        if (self->pendingPoll.exchange(true))
            return;
        QMetaObject::invokeMethod(self, [self] {
            self->pendingPoll = false;
            self->poll();
        }, Qt::QueuedConnection);
    }
    void poll() {
        if (!player || failed)
            return;
        const auto &mpv = Mpv::api();
        bool changed = false;
        bool updateScope = false;
        while (true) {
            auto ev = mpv.wait_event(player.get(), 0);
            if (ev->event_id == MPV_EVENT_NONE)
                break;
            if (ev->event_id == MPV_EVENT_SHUTDOWN || ev->event_id == MPV_EVENT_END_FILE ||
                (ev->event_id == MPV_EVENT_COMMAND_REPLY && ev->error < 0 && !loaded)) {
                fail(audioFile
                         ? "Cannot play this audio. Check the file, codec and audio output."
                         : "Cannot preview this video. It may be damaged or use an unsupported codec.");
                return;
            }
            if (ev->event_id == MPV_EVENT_FILE_LOADED) {
                loaded = true;
                changed = true;
            }
            if (canvas->scope && ev->event_id == MPV_EVENT_SEEK)
                canvas->scope->seek();
            if (ev->event_id == MPV_EVENT_PLAYBACK_RESTART)
                updateScope = true;
            if (ev->event_id != MPV_EVENT_PROPERTY_CHANGE)
                continue;
            auto p = static_cast<mpv_event_property *>(ev->data);
            if (p->format != MPV_FORMAT_STRING)
                continue;
            const auto key = QString::fromLatin1(p->name);
            const auto value = QString::fromUtf8(*static_cast<char **>(p->data));
            if (key == "time-pos") {
                position = value.toDouble();
                updateScope = true;
            } else if (key == "pause") {
                paused = value == "yes";
                updateScope = true;
                control(play, paused ? QStyle::SP_MediaPlay : QStyle::SP_MediaPause,
                        paused ? "Play" : "Pause");
            } else if (key == "eof-reached") {
                ended = value == "yes";
                updateScope = true;
            } else {
                metadata[key] = value.left(160);
                changed = true;
            }
        }
        if (changed && loaded)
            updateInfo();
        if (canvas->scope && updateScope)
            canvas->scope->sync(position, loaded && !paused && !ended && !timeline->isSliderDown());
        // The seek indicator needs much less frequent updates than the video.
        if (!timeline->isSliderDown() &&
            (changed || paused || ended || !lastPosition.isValid() || lastPosition.hasExpired(40))) {
            lastPosition.start();
            QSignalBlocker block(timeline);
            timeline->setValue(
                duration > 0 ? qRound(qBound(0.0, ended ? 1.0 : position / duration, 1.0) * 10000) : 0);
            updateClock(ended ? duration : position);
        }
        refreshFrame();
    }
    void parallelScaling() {
        if (singleScaler) {
            singleScaler = false;
            command("set", "zimg-threads", "auto");
        }
    }
    void frameReady() {
        if (!canvas->render)
            return;
        canvas->converting = false;
        if (!nextFrame.isNull()) {
            nextFrame.swap(canvas->frame);
            // A resize may have left a larger front buffer on the canvas.
            if (nextFrame.size() != canvas->frame.size())
                nextFrame = {};
            canvas->update();
        }
        // Give mpv its normal parallelism back if three consecutive
        // conversions each take at least three quarters of a frame period.
        if (singleScaler) {
            const double fps = qBound(24., metadata.value("container-fps").toDouble(), 240.);
            slowFrames = converted.result() * fps >= 750000 ? slowFrames + 1 : 0;
            if (slowFrames >= 3)
                parallelScaling();
        }
        // Drain any wakeups coalesced while the render context was busy.
        refreshFrame();
    }
    void refreshFrame() {
        auto context = canvas->render;
        if (!context || canvas->gpu || canvas->converting ||
            !(Mpv::api().render_context_update(context) & MPV_RENDER_UPDATE_FRAME))
            return;
        const auto size = canvas->outputSize();
        // Limit the spare RGB32 buffer to 8 MiB. Keep large outputs and
        // paused redraws on the existing single-buffer paint path.
        if (qint64(size.width()) * size.height() > 2 * 1024 * 1024) {
            parallelScaling();
            nextFrame = {};
        } else if (!audioFile && !paused && !size.isEmpty() && canvas->isVisible()) {
            canvas->converting = true;
            canvas->dirty = false;
            converted.setFuture(QtConcurrent::run(&conversions, [buffer = &nextFrame, context, size] {
                if (buffer->size() != size) {
                    *buffer = QImage(size, QImage::Format_RGB32);
                    buffer->fill(Qt::black);
                }
                QElapsedTimer work;
                work.start();
                if (!buffer->isNull())
                    MediaCanvas::convert(context, *buffer);
                return work.nsecsElapsed() / 1000;
            }));
            return;
        }
        canvas->dirty = true;
        canvas->update();
    }
    void updateInfo() {
        duration = metadata.value("duration").toDouble();
        int w = metadata.value("width").toInt(), h = metadata.value("height").toInt();
        const auto audio = metadata.value("audio-codec-name").toUpper();
        const auto title = metadata.value("metadata/by-key/title");
        if (audioFile ? audio.isEmpty() : (w <= 0 || h <= 0))
            return;
        if (audioFile && (w <= 0 || h <= 0))
            canvas->audioLabel = title.isEmpty() ? QFileInfo(file).completeBaseName() : title;
        else
            canvas->audioLabel.clear();
        // Aspect accounts for non-square pixels. The file details below
        // still report the real pixel count, with the camera rotation applied.
        const auto ratio = metadata.value("video-params/aspect").toDouble();
        canvas->aspect = ratio > 0.01 && ratio < 100 ? QSize(qRound(ratio * 10000), 10000) : QSize(w, h);
        canvas->rotation = metadata.value("current-tracks/video/demux-rotation").toInt();
        if (canvas->rotation % 180 != 0) {
            std::swap(w, h);
            canvas->aspect.transpose();
        }
        canvas->update();
        status->hide();
        canvas->setEnabled(true);
        canvas->show();
        play->setEnabled(true);
        expand->setEnabled(!audioFile);
        timeline->setEnabled(duration > 0 && metadata.value("seekable") == "yes");
        MediaInfo result;
        if (audioFile) {
            auto tag = [&](QString label, QString key) {
                auto value = metadata.value("metadata/by-key/" + key);
                if (!value.isEmpty())
                    result.append({label, value});
            };
            tag("Title", "title");
            tag("Artist", "artist");
            tag("Album", "album");
            tag("Date", "date");
            tag("Genre", "genre");
        } else {
            result.append({"Dimensions", pixelSize({w, h})});
        }
        if (duration > 0)
            result.append({"Duration", playTime(duration)});
        if (!audioFile) {
            auto video = metadata.value("video-format").toUpper();
            if (video == "H264")
                video = "H.264";
            else if (video == "HEVC")
                video = "HEVC (H.265)";
            if (!video.isEmpty())
                result.append({"Video codec", video});
            auto decoder = metadata.value("hwdec-current");
            if (!decoder.isEmpty() && decoder != "no")
                result.append({"Hardware decoder", decoder});
            auto fps = metadata.value("container-fps").toDouble();
            if (fps > 0)
                result.append({"Frame rate", QString::number(fps, 'g', 5) + " fps"});
        }
        if (duration > 0 && bytes > 0) {
            double kbps = bytes * 8.0 / duration / 1000;
            result.append({"Bit rate", kbps >= 1000 ? QString::number(kbps / 1000, 'f', 2) + " Mb/s"
                                                    : QString::number(qRound(kbps)) + " kb/s"});
        }
        audioControls(!audio.isEmpty());
        if (audio.isEmpty())
            result.emplaceBack("Audio", "None");
        else {
            QStringList track{audio};
            auto channels = metadata.value("audio-params/hr-channels");
            if (!channels.isEmpty())
                track << channels;
            auto rate = metadata.value("audio-params/samplerate").toDouble();
            if (rate > 0)
                track << QString::number(rate / 1000) + " kHz";
            result.append({"Audio", track.join(" · ")});
        }
        if (!audioFile && !title.isEmpty())
            result.append({"Title", title});
        auto date = QDateTime::fromString(metadata.value("metadata/by-key/creation_time"), Qt::ISODate);
        if (date.isValid())
            result.append({"Media date", date.toLocalTime().toString("yyyy-MM-dd HH:mm:ss")});
        fields->present(result);
    }
};
