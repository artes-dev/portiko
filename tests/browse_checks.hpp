static void testRevisit() {
    QTemporaryDir root;
    QDir dir(root.path());
    expect(dir.mkpath("second"), "Cannot make cache test folder");
    QFile file(dir.filePath("sample"));
    expect(file.open(QIODevice::WriteOnly) && file.write("1") == 1, "Cannot create sample");
    file.close();
    Window w(dir.path());
    w.show();
    loaded(w);
    auto away = [&] {
        w.navigate(dir.filePath("second"));
        loaded(w);
    };
    away();
    w.navigate(dir.path());
    expect(!w.scanner && w.sorted.rowCount() == 2, "Unmodified revisit started another scan");
    w.revealAfterNavigation("sample");
    expect(w.selection() == QStringList{"sample"}, "Cached reveal lost selection");
    away();
    expect(file.open(QIODevice::Append) && file.write("2") == 1, "Cannot update sample");
    file.close();
    w.navigate(dir.path());
    expect(w.scanner, "File write failed to invalidate cache");
    loaded(w);
    expect(w.files.rows.at(w.sorted.order.last()).size == 2, "Stale file size");
    away();
    expect(file.remove(), "Cannot delete sample");
    w.navigate(dir.path());
    loaded(w);
    expect(w.sorted.rowCount() == 1, "Stale deleted item");
    w.load(true);
    expect(w.scanner, "Explicit refresh reused cached data");
    loaded(w);
    w.close();
}

static void testDesktopCache(const QString &root) {
    const QString photo = root + "/photo #1-é.png";
    QImage source(500, 250, QImage::Format_RGB32);
    source.fill(Qt::blue);
    source.setText("Private", "camera notes");
    expect(source.save(photo), "Cannot save cache fixture");
    struct stat st{};
    expect(::stat(QFile::encodeName(photo).constData(), &st) == 0, "Missing source");
    DesktopThumbnail entry(photo, 96, st);
    expect(entry.file.contains("/normal/") && entry.uri.endsWith("photo%20%231-%C3%A9.png"),
           "Wrong desktop URI");
    auto read = [&] { return readThumbnail(photo, "png", 96, nullptr, false, true); };
    expect(read().size() == QSize(96, 48), "Incorrect grid thumbnail size");
    auto cached = entry.read();
    expect(cached.size() == QSize(128, 64) && cached.text("Private").isEmpty(),
           "Invalid desktop thumbnail");
    struct stat info{};
    expect(!::stat(QFile::encodeName(entry.file).constData(), &info) && (info.st_mode & 0777) == 0600,
           "Thumbnail file is not private");
    QImage external(128, 64, QImage::Format_RGB32);
    external.fill(Qt::green);
    external.setText("Thumb::URI", entry.uri);
    external.setText("Thumb::MTime", entry.seconds);
    expect(external.save(entry.file) && read().pixelColor(0, 0) == Qt::green,
           "Compatible external thumbnail not used");
    external.setText("Thumb::URI", "file:///wrong");
    expect(external.save(entry.file) && read().pixelColor(0, 0) == Qt::blue, "Accepted wrong URI");
    source.fill(Qt::red);
    expect(source.save(photo) && read().pixelColor(0, 0) == Qt::red, "Stale local thumbnail");
    QFile bad(entry.file);
    expect(bad.open(QIODevice::WriteOnly) && bad.write("bad") == 3, "Cannot corrupt test thumbnail");
    bad.close();
    expect(read().pixelColor(0, 0) == Qt::red, "Corrupt cache prevented source decode");
    expect(QFile::remove(entry.file) && !readThumbnail(photo, "png", 96).isNull() &&
               !QFile::exists(entry.file),
           "Opt-out wrote a thumbnail");
}
