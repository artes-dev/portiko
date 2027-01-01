static QImage videoFrame(MediaCanvas *canvas) {
    return canvas->gpu ? canvas->gpu->grabFramebuffer() : canvas->frame;
}

static void testMedia(const QString &base) {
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
    const QString track = "Rain #1.FLAC";
    if (ffmpeg) {
        expect(QProcess::execute("ffmpeg", {"-nostdin", "-loglevel", "error", "-f", "lavfi", "-i",
                                            "anullsrc=r=48000:cl=stereo", "-t", "5", "-metadata",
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
    audio->play->click();
    expect(QTest::qWaitFor([&] { return !audio->paused && audio->position > 0.15; }), "Audio did not play");
    audio->canvas->click();
    expect(QTest::qWaitFor([&] { return audio->paused; }), "Audio did not pause");
    audio->timeline->setValue(5000);
    expect(QTest::qWaitFor([&] { return audio->paused && std::abs(audio->position - 2.5) < 0.15; }),
           "Audio seek failed");
    audio->play->click();
    QPointer<MediaPreview> previous(audio);
    select("covered.flac");
    expect(!previous, "Changing tracks did not stop playback");
    expect(QTest::qWaitFor([&] {
               if (!w.playback || !w.playback->canvas->isVisible() || w.playback->canvas->frame.isNull())
                   return false;
               auto frame = w.playback->canvas->frame;
               return frame.pixelColor(frame.rect().center()).green() > 220;
           }) &&
               w.playback->expand->isHidden() && !has("Dimensions", "96 × 96 px"),
           "Album art missing or treated as video");
    select(clip);
    expect(QTest::qWaitFor([&] {
               return w.playback && w.playback->timeline->isEnabled() &&
                      !videoFrame(w.playback->canvas).isNull() && has("Frame rate", "12 fps") &&
                      has("Title", "Motion test");
           }),
           "Video did not load");
    auto v = w.playback;
    expect(v->paused && v->position == 0 && has("Duration", "00:05") && has("Dimensions", "320 × 180 px") &&
               v->mute->isHidden(),
           "Video should start paused with correct metadata");
    expect(!Acceleration::graphics() || v->canvas->gpu, "OpenGL video unavailable");
    auto initial = videoFrame(v->canvas).copy();
    QTest::mouseClick(v->canvas, Qt::LeftButton);
    expect(QTest::qWaitFor([&] { return !v->paused && v->position >= 0.3 && initial != videoFrame(v->canvas); }),
           "Video frames did not advance");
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
    w.togglePane();
    expect(!w.playback && w.mediaFields->isHidden(), "Hiding the inspector kept playback running");
    w.togglePane();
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
