#pragma once

static void testRecentStore(const QString &base) {
    QTemporaryDir temporary(base + "/recent-XXXXXX");
    expect(temporary.isValid(), "Missing recent files test directory");
    const QDir root(temporary.path());
    const auto data = qgetenv("XDG_DATA_HOME");
    const auto config = qgetenv("XDG_CONFIG_HOME");
    const auto state = qgetenv("XDG_STATE_HOME");
    const auto cleanup = qScopeGuard([&] {
        qputenv("XDG_DATA_HOME", data);
        qputenv("XDG_CONFIG_HOME", config);
        qputenv("XDG_STATE_HOME", state);
    });
    for (const auto &name : {"XDG_DATA_HOME", "XDG_CONFIG_HOME", "XDG_STATE_HOME"})
        qputenv(name, temporary.path().toUtf8());
    expect(QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation) == root.path() &&
               Recent::Detail::stateFile().startsWith(root.path() + "/"),
           "Recent files test not isolated");
    auto write = [&](QString name, QByteArray data) {
        QFile file(root.filePath(name));
        expect(file.open(QFile::WriteOnly) && file.write(data) == data.size(),
               "Cannot create history fixture");
        return file.fileName();
    };
    const auto first = write("a #β.txt", "example");
    const auto second = write("second.txt", "other");
    const auto hidden = write("private.txt", "private");
    const auto legacy = write("old.txt", "old");
    auto url = [](const QString &path) { return QUrl::fromLocalFile(path).toEncoded(); };
    const auto now = QDateTime::currentDateTimeUtc();
    auto mark = [&](const QByteArray &href, int days, bool restricted = false) {
        return "<bookmark href=\"" + href + "\" visited=\"" +
               now.addDays(-days).toString(Qt::ISODate).toUtf8() + "\">" +
               (restricted ? "<info><metadata><bookmark:private/></metadata></info>" : "") + "</bookmark>";
    };
    const auto xbel =
        "<xbel xmlns:bookmark=\"http://www.freedesktop.org/standards/desktop-bookmarks\">" +
        mark(url(first), 8) + mark(url(second), 4) + mark(url(first), 1) + mark(url(hidden), 0, true) +
        mark(url(root.path()), 0) + mark(url(root.filePath("missing")), 0) + mark("smb://other/file", 0) +
        mark("file://remote" + url(hidden).mid(7), 0) + mark(url(write("expired", "old")), 110) + "</xbel>";
    const auto bookmarks = write("recently-used.xbel", xbel);
    expect(root.mkpath("RecentDocuments"), "Cannot make legacy recent documents directory");
    QFile link(
        write("RecentDocuments/app.desktop", "[Desktop Entry]\nType=Link\nURL=" + url(legacy) + "\n"));
    expect(link.open(QFile::ReadOnly) &&
               link.setFileTime(now.addSecs(-10), QFileDevice::FileModificationTime),
           "Cannot date legacy shortcut");
    link.close();

    if (QLibrary("sqlite3", 0).load()) {
        // No contact with the real desktop database or the session bus.
        const auto id = QUuid::createUuid();
        const auto database = root.filePath("activity.db");
        expect(QProcess::execute(
                   "python3",
                   {"-I", "-c",
                    "import sqlite3,sys\n"
                    "db=sqlite3.connect(sys.argv[1])\n"
                    "db.execute('CREATE TABLE ResourceEvent(usedActivity,targettedResource,start)')\n"
                    "db.executemany('INSERT INTO ResourceEvent VALUES (?,?,?)', "
                    "[(sys.argv[2],'/one',10),(sys.argv[2],'/one',15),('other','/two',20)])\n"
                    "db.commit()",
                    database, id.toString(QUuid::WithoutBraces)}) == 0,
               "Cannot create activity fixture");
        Recent::Detail::Times events;
        Recent::Detail::activityFiles(events, database, id);
        expect(events.size() == 1 && events.value("/one") == 15000,
               "Activity isolation or deduplication failed");
    }

    auto files = Recent::load();
    expect(files.size() == 3 && files.at(0).path == legacy && files.at(1).path == first &&
               files.at(1).size == 7 && files.at(1).modified > 0 &&
               files.at(1).opened.toSecsSinceEpoch() == now.addDays(-1).toSecsSinceEpoch() &&
               files.at(2).path == second,
           "Recent files source merge, dates or filtering failed");
    expect(!Recent::record(root.path()) && !Recent::record("smb://remote/file") &&
               !Recent::record(root.filePath("missing")),
           "Recorded a folder, remote URL or missing file");
    Mounts::Table mounts;
    mounts.parse("42 1 0:4 / " + QFile::encodeName(root.path()) + " rw - cifs //server/share rw\n");
    expect(!Recent::Detail::inspect(files[1], mounts), "Probed a network mount for a recent file");
    expect(Recent::record(second), "Cannot save recent file");
    const auto local = Recent::Detail::stateFile();
    expect(!(QFile::permissions(local) & (QFile::ReadGroup | QFile::ReadOther)), "History is not private");
    files = Recent::load();
    expect(files.size() == 3 && files.first().path == second, "Duplicate recent entry or wrong order");
    expect(Recent::forget(second) && Recent::load().size() == 2 &&
               !Recent::Detail::read(local, 4096).contains("second.txt"),
           "Forgetting kept the path");
    expect(Recent::record(second) && Recent::load().size() == 3,
           "Reopening did not restore forgotten file");
    expect(Recent::forget(QStringList{first, legacy}) && Recent::load().size() == 1,
           "Forgetting multiple recent files failed");
    expect(Recent::clear() && Recent::load().isEmpty() && Recent::Detail::read(bookmarks, 16384) == xbel &&
               QFile::exists(second),
           "Clear changed another application's history or a real file");
    expect(Recent::record(first) && Recent::load().size() == 1 && QFile::remove(first) &&
               Recent::load().isEmpty(),
           "Stale recent file survived deletion");
    write("kdeglobals", "[RecentDocuments]\nUseRecent=false\n");
    expect(!Recent::record(second) && Recent::load().isEmpty(), "Ignored recent documents opt-out");
    puts("Recent files grouping inputs, desktop import, privacy, reopening and stale entry checks passed");
}
