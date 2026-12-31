#include "../native/trash_store.hpp"

static void check(bool pass, const char *message) {
    if (!pass)
        qFatal("%s", message);
}

static void write(const QString &path, QByteArray data = "example") {
    QFile file(path);
    check(file.open(QIODevice::WriteOnly) && file.write(data) == data.size(), "Fixture creation failed");
}

int main(int argc, char **argv) {
    QTemporaryDir root("build/trash-XXXXXX");
    check(root.isValid(), "No test directory");
    const auto base = QDir(root.path()).absolutePath();
    for (auto name : {"HOME", "XDG_DATA_HOME", "XDG_CONFIG_HOME", "XDG_CACHE_HOME"})
        qputenv(name, QFile::encodeName(base));
    qputenv("GIO_USE_VFS", "local");
    QCoreApplication app(argc, argv);
    check(QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation) == base,
          "Unsafe test path");
    check(Trash::scan().items.isEmpty(), "Trash should be empty at first");
    auto move = [](const QString &path) {
        check(QProcess::execute("gio", {"trash", "--", path}) == 0, "Move to Trash failed");
    };
    const auto source = base + "/Tax 20% + café.txt";
    write(source);
    move(source);
    auto list = Trash::scan();
    check(list.items.size() == 1 && list.items.first().original == source &&
              list.items.first().deleted.isValid() && list.items.first().size == 7,
          "GIO metadata or filename was not read correctly");
    write(source, "keep");
    check(!Trash::apply(list.items.first(), Trash::Operation::Restore) && QFileInfo(source).size() == 4,
          "Restore must never overwrite a file");
    check(QFile::remove(source) && Trash::apply(list.items.first(), Trash::Operation::Restore) &&
              QFileInfo(source).size() == 7 && Trash::scan().items.isEmpty(),
          "Restore failed");

    auto dir = base + "/nested";
    check(QDir().mkpath(dir + "/sub") && QFile::link(base, dir + "/sub/link") &&
              QFile::link(source, base + "/shortcut"),
          "Could not create links");
    write(dir + "/sub/.hidden");
    move(dir);
    move(base + "/shortcut");
    list = Trash::scan();
    check(list.items.size() == 2, "Missing folder or symlink");
    write(base + "/later");
    move(base + "/later");
    for (const auto &item : list.items)
        check(Trash::apply(item, Trash::Operation::Empty), "Could not empty a folder and a link");
    check(QFileInfo::exists(source) && Trash::scan().items.size() == 1 &&
              QDir(base + "/Trash/info").entryList(QDir::Files).size() == 1,
          "Empty followed a link, left metadata, or removed an item added after confirmation");
    list = Trash::scan();
    auto payload = base + "/Trash/files/later";
    check(QFile::rename(payload, base + "/saved"), "Could not swap entry");
    write(payload);
    check(!Trash::apply(list.items.first(), Trash::Operation::Empty) && QFileInfo::exists(payload),
          "Replaced item was erased");
    check(Trash::apply(Trash::scan().items.first(), Trash::Operation::Empty),
          "Refresh did not pick up replacement");

    // A fake mount is the only volume passed to the test. Never visit the machine's real drives.
    const auto drive = base + "/media";
    const auto bin = drive + "/.Trash-" + QString::number(geteuid());
    check(QDir().mkpath(bin + "/files") && QDir().mkpath(bin + "/info"), "No drive fixture");
    write(bin + "/files/duplicate.1");
    write(bin + "/info/duplicate.1.trashinfo",
          "[Trash Info]\nPath=original%20name\nDeletionDate=2026-01-01T12:00:00\n");
    list = Trash::scan({drive, drive});
    check(list.items.size() == 1 && list.items.first().name() == "original name" &&
              Trash::apply(list.items.first(), Trash::Operation::Restore) &&
              QFileInfo::exists(drive + "/original name"),
          "Volume-relative path or drive deduplication failed");
    write(bin + "/files/bad");
    write(bin + "/info/bad.trashinfo", "[Trash Info]\nPath=../escaped\n");
    list = Trash::scan({drive});
    check(list.items.size() == 1 && list.items.first().original.isEmpty() &&
              !Trash::apply(list.items.first(), Trash::Operation::Restore),
          "Unsafe restore path accepted");
    check(QDir().rename(bin + "/files", bin + "/previous") && QFile::link(base, bin + "/files"),
          "Could not prepare invalid bin");
    list = Trash::scan({drive});
    check(list.items.isEmpty() && !list.problems.isEmpty(), "Followed a redirected Trash folder");
    puts("Trash listing, restore conflicts, snapshot checks, local drives and safe emptying passed");
}
