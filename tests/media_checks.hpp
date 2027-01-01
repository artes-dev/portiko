static void testMedia(const QString &base) {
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
    if (ffmpeg) {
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
    w.prefs.setValue("imageLimit", 0);
    w.inspect();
    expect(QTest::qWaitFor([&] { return has("Dimensions", "2048 × 1152 px") && !w.paper->isVisible(); }),
           "Image header inspection ignored the preview size limit");
    select("broken.mov");
    expect(QTest::qWaitFor([&] { return w.video && w.video->failed && w.video->status->isVisible(); }) &&
               w.mediaFields->isHidden(),
           "Corrupt video retained previous image data");
    select("file2.md");
    expect(!w.video, "Video survived selection change");
    if (!ffmpeg) {
        qWarning("ffmpeg absent, skipping playback tests");
        return;
    }
    select(clip);
    expect(QTest::qWaitFor([&] {
               return w.video && w.video->timeline->isEnabled() && !w.video->canvas->frame.isNull() &&
                      has("Frame rate", "12 fps") && has("Title", "Motion test");
           }),
           "Video did not load");
    auto v = w.video;
    expect(v->paused && v->position == 0 && has("Duration", "00:05") && has("Dimensions", "320 × 180 px") &&
               v->mute->isHidden(),
           "Video should start paused with correct metadata");
    auto initial = v->canvas->frame.copy();
    QTest::mouseClick(v->canvas, Qt::LeftButton);
    expect(QTest::qWaitFor([&] { return !v->paused && v->position >= 0.3 && initial != v->canvas->frame; }),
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
    expect(w.video == v && v->position > 1, "Refreshing a selected video reset playback");
    v->expand->click();
    expect(QTest::qWaitFor([&] {
               return v->fullscreen && v->fullscreen->isActiveWindow() && v->fullscreen->isFullScreen() &&
                      v->canvas->isVisible();
           }),
           "Full screen failed");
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
    expect(!w.video && w.mediaFields->isHidden(), "Hiding the inspector kept playback running");
    w.togglePane();
    select("portrait.mov");
    expect(QTest::qWaitFor([&] {
               if (!w.video || !has("Dimensions", "180 × 320 px") || !w.video->canvas->isVisible())
                   return false;
               auto frame = w.video->canvas->grab().toImage();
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
    expect(QTest::qWaitFor([&] { return w.preview->isVisible() && w.mediaFields->isHidden() && !w.video; }),
           "Stale video after a rapid selection change");
    w.close();
    qInfo("Image metadata, video playback, seeking, full screen and media cleanup passed");
}
