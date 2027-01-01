#include <QSignalSpy>

static QImage videoFrame(MediaCanvas *canvas) {
    return canvas->gpu ? canvas->gpu->grabFramebuffer() : canvas->frame;
}

static void testInspectorText() {
    InspectorText value;
    value.setTextFormat(Qt::PlainText);
    value.setTextInteractionFlags(Qt::TextSelectableByMouse);
    value.setWordWrap(true);
    value.setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    for (bool bold : {false, true}) {
        auto font = QApplication::font();
        font.setBold(bold);
        if (bold)
            font.setPointSize(17);
        value.setFont(font);
        for (auto text : {"3840 × 2160 px", "cover.jpg", "日本語", "مرحبا بالعالم", "first\nsecond",
                          "A long file name with spaces that can wrap onto several lines.png"}) {
            value.setText(text);
            const int ideal = value.sizeHint().width();
            for (int width : {520, ideal, ideal + 1, 37, ideal - 1, 241, 520})
                expect(value.heightForWidth(width) == value.QLabel::heightForWidth(width),
                       "Inspector label height diverged from Qt after resizing");
        }
    }
}

static void testMedia(const QString &base) {
    testInspectorText();
    expect(!Acceleration::memoryStalled({}) &&
               !Acceleration::memoryStalled("some avg10=90.12\nfull avg10=9.99 avg60=15.00") &&
               Acceleration::memoryStalled("some avg10=88.00\nfull avg10=10.00 avg60=2.50") &&
               !Acceleration::useDecoder("off"),
           "Unexpected hardware decoder policy under memory pressure");
    QDir dir(base);
    QSettings().setValue("pane", true);
    QImage photo(2048, 1152, QImage::Format_ARGB32);
    photo.fill(QColor(20, 30, 40, 127));
    expect(photo.save(dir.filePath("large.png")), "Cannot create image");
    auto info = photoInfo(
        R"([{"Make":"Nikon","Model":"NIKON D810","ExposureTime":"1/120","ISO":320,"FNumber":2.8}])");
    expect(info == MediaInfo{{"Camera", "NIKON D810"}, {"Exposure", "ƒ/2.8 · 1/120 s · ISO 320"}},
           "Photo details or camera name incorrect");
    expect(photoInfo("broken").isEmpty(), "Invalid EXIF output accepted");
    const bool ffmpeg = !QStandardPaths::findExecutable("ffmpeg").isEmpty();
    const QString clip = "Clip #1.MP4";
    const QString interleaved = "B frames.mp4";
    bool h264 = false;
    const QString track = "Rain #1.FLAC";
    if (ffmpeg) {
        // A seek across the colour boundary has to display the right frame
        // even when the decoder reorders pictures from a long GOP.
        QProcess encoders;
        encoders.start("ffmpeg", {"-nostdin", "-hide_banner", "-encoders"});
        h264 = encoders.waitForFinished(4000) && encoders.readAllStandardOutput().contains(" libx264 ");
        if (h264)
            expect(QProcess::execute(
                       "ffmpeg",
                       {"-nostdin", "-loglevel", "error", "-f", "lavfi", "-i",
                        "color=red:s=640x360:r=24:d=4,drawbox=color=blue:t=fill:enable='gte(t,2)'",
                        "-c:v", "libx264", "-pix_fmt", "yuv420p", "-threads", "1", "-g", "96",
                        "-bf", "3", "-sc_threshold", "0", dir.filePath(interleaved)}) == 0,
                   "Cannot create H.264 seek fixture");
        expect(QProcess::execute("ffmpeg", {"-nostdin", "-loglevel", "error", "-f", "lavfi", "-i",
                                            "sine=frequency=330:sample_rate=48000:duration=2,apad", "-ac", "2",
                                            "-t", "5", "-metadata",
                                            "title=Rain", "-metadata", "artist=Field Sessions", "-metadata",
                                            "album=Daybreak", dir.filePath(track)}) == 0,
               "Cannot create audio fixture");
        auto cover = QImage(96, 96, QImage::Format_RGB32);
        cover.fill(Qt::green);
        expect(cover.save(dir.filePath("art.png")), "Cannot save artwork");
        expect(QProcess::execute("ffmpeg",
                                 {"-nostdin", "-loglevel", "error", "-i", dir.filePath(track), "-i",
                                  dir.filePath("art.png"), "-map", "0:a", "-map", "1:v", "-c", "copy",
                                  "-disposition:v", "attached_pic", dir.filePath("covered.flac")}) == 0,
               "Cannot attach album art");
        expect(
            QProcess::execute(
                "ffmpeg",
                {"-loglevel", "error", "-nostdin", "-f", "lavfi", "-i",
                 "testsrc2=size=320x180:rate=12,drawbox=0:0:80:180:red:fill,drawbox=240:0:80:180:blue:fill",
                 "-t", "5", "-c:v", "mpeg4", "-threads", "1", "-metadata", "title=Motion test",
                 dir.filePath(clip)}) == 0,
            "Cannot create test clip");
        // Preserve the same encoded frames and change only the display matrix.
        const auto rotated = dir.filePath("portrait.mov");
        QProcess rotate;
        rotate.start("ffmpeg", {"-nostdin", "-display_rotation", "90", "-i", dir.filePath(clip), "-c",
                                "copy", rotated});
        expect(rotate.waitForFinished(4000), "Timed out adding rotation");
        if (rotate.exitCode()) // FFmpeg 5 and earlier
            expect(QProcess::execute("ffmpeg", {"-nostdin", "-loglevel", "error", "-i", dir.filePath(clip),
                                                "-c", "copy", "-metadata:s:v", "rotate=90", rotated}) == 0,
                   "Cannot rotate clip");
    }
    QFile corrupt(dir.filePath("broken.mov"));
    expect(corrupt.open(QFile::WriteOnly), "Cannot create corrupt video");
    corrupt.write("invalid");
    corrupt.close();
    Window w(base);
    w.show();
    loaded(w);
    auto has = [&](QString key, QString value) { return w.mediaFields->values.contains({key, value}); };
    auto select = [&](const QString &file) { expect(w.selectNames({file}), "Cannot select media"); };
    select("large.png");
    expect(QTest::qWaitFor([&] { return w.paper->isVisible() && has("Dimensions", "2048 × 1152 px"); }),
           "Inspector lost original resolution");
    expect(w.paper->image.width() == 1024 && has("Resolution", "2.4 MP") && has("Alpha channel", "Yes"),
           "Scaled image properties incorrect");
    if (Acceleration::graphics())
        expect(w.paper->surface && QTest::qWaitFor([&] { return w.paper->surface->isValid(); }),
               "No accelerated image preview");
    w.prefs.setValue("imageLimit", 0);
    w.inspect();
    expect(QTest::qWaitFor([&] { return has("Dimensions", "2048 × 1152 px") && !w.paper->isVisible(); }),
           "Image header inspection ignored the preview size limit");
    expect(!w.paper->surface, "Disabled preview retained a GPU surface");
    select("broken.mov");
    expect(QTest::qWaitFor(
               [&] { return w.playback && w.playback->failed && w.playback->status->isVisible(); }) &&
               w.mediaFields->isHidden(),
           "Corrupt video retained previous image data");
    select("file2.md");
    expect(!w.playback, "Video survived selection change");
    if (!ffmpeg) {
        qWarning("ffmpeg absent, skipping playback tests");
        return;
    }
    select(track);
    expect(QTest::qWaitFor([&] {
               return w.playback && w.playback->timeline->isEnabled() && has("Artist", "Field Sessions") &&
                      has("Audio", "FLAC · stereo · 48 kHz");
           }),
           "Audio preview or metadata missing");
    auto audio = w.playback;
    expect(audio->paused && audio->canvas->audioLabel == "Rain" && audio->expand->isHidden() &&
               audio->volume->isVisible() && has("Album", "Daybreak") && has("Duration", "00:05"),
           "Incorrect audio controls or tags");
    audio->mute->click();
    expect(audio->mute->isChecked(), "Mute failed");
    audio->volume->setValue(30);
    expect(!audio->mute->isChecked(), "Volume did not unmute");
    auto scope = audio->canvas->scope;
    expect(scope && !scope->decoder && !scope->timer.isActive(), "Idle audio launched the scope");
    audio->play->click();
    expect(QTest::qWaitFor([&] { return !audio->paused && audio->position > 0.15; }), "Audio did not play");
    expect(QTest::qWaitFor([&] { return scope->ready && scope->peak > .05f; }),
           "Playing the test tone produced no waveform");
    const auto first = scope->samples;
    expect(QTest::qWaitFor([&] { return scope->samples != first; }), "Waveform did not advance");
    audio->canvas->click();
    expect(QTest::qWaitFor([&] { return audio->paused; }), "Audio did not pause");
    expect(scope->ready && !scope->decoder && !scope->timer.isActive(), "Pause did not freeze the trace");
    audio->timeline->setValue(5000);
    expect(QTest::qWaitFor([&] { return audio->paused && std::abs(audio->position - 2.5) < 0.15; }),
           "Audio seek failed");
    audio->play->click();
    expect(QTest::qWaitFor([&] { return scope->last > 0 && scope->decoder && scope->peak == 0; }),
           "Seeking into silence retained the previous signal");
    audio->timeline->setValue(1000);
    expect(QTest::qWaitFor([&] { return scope->peak > .05f && audio->position < 2; }),
           "Seeking while playing did not restore the signal");
    QPointer<MediaPreview> previous(audio);
    QPointer<QProcess> decoder(scope->decoder);
    select("covered.flac");
    expect(!previous, "Changing tracks did not stop playback");
    expect(QTest::qWaitFor([&] { return !decoder; }), "Changing tracks leaked a waveform decoder");
    expect(QTest::qWaitFor([&] {
               if (!w.playback || !w.playback->canvas->isVisible() || w.playback->canvas->frame.isNull())
                   return false;
               auto frame = w.playback->canvas->frame;
               return frame.pixelColor(frame.rect().center()).green() > 220;
           }) &&
               w.playback->expand->isHidden() && !has("Dimensions", "96 × 96 px"),
           "Album art missing or treated as video");
    w.playback->play->click();
    expect(QTest::qWaitFor([&] { return w.playback->canvas->scope->ready; }) &&
               w.playback->canvas->targetRect().bottom() < w.playback->canvas->scopeRect().top(),
           "Waveform overlapped album art");
    w.playback->timeline->setValue(9500);
    expect(QTest::qWaitFor([&] { return w.playback->ended && !w.playback->canvas->scope->decoder; }),
           "Waveform kept decoding at the end of playback");
    // Strip FFmpeg from the test process's search path for one playback.
    select(track);
    expect(QTest::qWaitFor([&] { return w.playback && w.playback->play->isEnabled(); }),
           "Missing audio after switching back");
    const auto path = qgetenv("PATH");
    qputenv("PATH", dir.absolutePath().toUtf8());
    w.playback->play->click();
    const bool playing = QTest::qWaitFor([&] {
        const auto trace = w.playback->canvas->scope;
        return w.playback->position > .15 && !trace->ready && !trace->timer.isActive() &&
               trace->decoder && trace->decoder->error() == QProcess::FailedToStart;
    });
    qputenv("PATH", path);
    expect(playing, "Audio stopped working without the optional FFmpeg command");
    select(clip);
    expect(QTest::qWaitFor([&] {
               return w.playback && w.playback->timeline->isEnabled() &&
                      !videoFrame(w.playback->canvas).isNull() && has("Frame rate", "12 fps") &&
                      has("Title", "Motion test");
           }),
           "Video did not load");
    auto v = w.playback;
    expect(!v->canvas->scope, "Video started an audio visualizer");
    expect(v->paused && v->position == 0 && has("Duration", "00:05") && has("Dimensions", "320 × 180 px") &&
               v->mute->isHidden(),
           "Video should start paused with correct metadata");
    expect(!Acceleration::graphics() || v->canvas->gpu, "OpenGL video unavailable");
    auto initial = videoFrame(v->canvas).copy();
    QSignalSpy conversions(&v->converted, &QFutureWatcherBase::finished);
    QTest::mouseClick(v->canvas, Qt::LeftButton);
    expect(QTest::qWaitFor([&] { return !v->paused && v->position >= 0.3 && initial != videoFrame(v->canvas); }),
           "Video frames did not advance");
    if (!v->canvas->gpu) {
        const auto previous = conversions.count();
        const auto minimum = v->canvas->minimumSize(), maximum = v->canvas->maximumSize();
        v->canvas->setFixedSize(420, 236);
        expect(QTest::qWaitFor([&] {
            return conversions.count() >= previous + 2 && v->canvas->frame.size() == v->canvas->outputSize();
        }), "Resized preview did not receive converted frames");
        const auto &frame = v->canvas->frame;
        expect(frame.pixelColor(frame.width() / 8, frame.height() / 2).red() > 200 &&
                   frame.pixelColor(7 * frame.width() / 8, frame.height() / 2).blue() > 200,
               "Raster worker lost the video edges");
        v->canvas->setMinimumSize(minimum);
        v->canvas->setMaximumSize(maximum);
    } else {
        expect(conversions.isEmpty(), "OpenGL also started a raster conversion");
    }
    v->play->click();
    expect(QTest::qWaitFor([&] { return v->paused; }), "Pause failed");
    QTest::mouseClick(v->timeline, Qt::LeftButton, Qt::NoModifier, v->timeline->rect().center());
    expect(QTest::qWaitFor([&] { return v->paused && v->position > 2.3 && v->position < 2.7; }),
           "Click to seek failed");
    auto timeline = v->timeline;
    auto start = timeline->rect().center();
    auto end = QPoint(timeline->width() / 4, start.y());
    QTest::mousePress(timeline, Qt::LeftButton, Qt::NoModifier, start);
    QTest::mouseMove(timeline, end);
    QTest::mouseRelease(timeline, Qt::LeftButton, Qt::NoModifier, end);
    expect(QTest::qWaitFor([&] { return v->paused && v->position > 1 && v->position < 1.5; }),
           "Drag to seek failed");
    w.inspect();
    expect(w.playback == v && v->position > 1, "Refreshing a selected video reset playback");
    v->expand->click();
    expect(QTest::qWaitFor([&] {
               return v->fullscreen && v->fullscreen->isActiveWindow() && v->fullscreen->isFullScreen() &&
                      v->canvas->isVisible();
           }),
           "Full screen failed");
    if (v->canvas->gpu) {
        expect(QTest::qWaitFor([&] {
            return v->panel->size() == v->fullscreen->size() && !videoFrame(v->canvas).isNull();
        }), "OpenGL framebuffer lost in full screen");
    }
    QTest::keyClick(v->fullscreen, Qt::Key_Escape);
    expect(QTest::qWaitFor(
               [&] { return !v->fullscreen && v->panel->parentWidget() == v && v->canvas->isVisible(); }),
           "Escape failed");
    v->timeline->setValue(9300);
    v->play->click();
    expect(QTest::qWaitFor([&] { return v->ended && v->paused; }), "Did not pause at end");
    v->play->click();
    expect(QTest::qWaitFor([&] { return !v->ended && !v->paused && v->position < 1; }), "Replay failed");
    if (!v->canvas->gpu) {
        // Hold the dedicated worker briefly so even a tiny test clip has
        // an outstanding conversion when the inspector destroys the player.
        v->conversions.start([] { QThread::msleep(300); });
        expect(QTest::qWaitFor([&] { return v->canvas->converting; }), "No outstanding conversion on close");
    }
    w.togglePane();
    expect(!w.playback && w.mediaFields->isHidden(), "Hiding the inspector kept playback running");
    w.togglePane();
    if (h264) {
        select(interleaved);
        auto shows = [&](bool blue) {
            auto player = w.playback;
            if (!player || !player->timeline->isEnabled() || !player->paused)
                return false;
            auto frame = videoFrame(player->canvas);
            if (frame.isNull())
                return false;
            auto color = frame.pixelColor(frame.rect().center());
            return blue ? color.blue() > 200 && color.red() < 50 : color.red() > 200 && color.blue() < 50;
        };
        expect(QTest::qWaitFor([&] { return shows(false); }), "Missing initial H.264 frame");
        w.playback->timeline->setValue(7500);
        expect(QTest::qWaitFor([&] { return shows(true); }), "Forward seek kept a stale H.264 frame");
        w.playback->timeline->setValue(2500);
        expect(QTest::qWaitFor([&] { return shows(false); }), "Backward seek kept a stale H.264 frame");
    }
    select("portrait.mov");
    expect(QTest::qWaitFor([&] {
               if (!w.playback || !has("Dimensions", "180 × 320 px") || !w.playback->canvas->isVisible())
                   return false;
               auto canvas = w.playback->canvas;
               auto frame = canvas->gpu ? videoFrame(canvas) : canvas->grab().toImage();
               if (frame.isNull())
                   return false;
               int x = frame.width() / 2;
               auto top = frame.pixelColor(x, frame.height() / 6);
               auto bottom = frame.pixelColor(x, frame.height() * 5 / 6);
               return top.blue() > 200 && top.red() < 50 && bottom.red() > 200 && bottom.blue() < 50;
           }),
           "Portrait pixels did not match the camera orientation");
    for (int i = 0; i < 4; ++i) {
        select("file2.md");
        select(clip);
        w.inspect();
    }
    select("file2.md");
    expect(
        QTest::qWaitFor([&] { return w.preview->isVisible() && w.mediaFields->isHidden() && !w.playback; }),
        "Stale video after a rapid selection change");
    w.close();
    qInfo("Image metadata, audio playback, album art, video playback, seeking, full screen and media "
          "cleanup passed");
}
