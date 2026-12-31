#pragma once

#include <QtCore>
#include <dirent.h>
#include <fcntl.h>
#include <linux/openat2.h>
#include <sys/stat.h>
#include <sys/syscall.h>
#include <unistd.h>

// The freedesktop Trash layout is shared by GIO, Qt and KDE. Keep the two
// directories open for the lifetime of the listing. Neither a mount change
// nor a Path= line in a .trashinfo file can redirect permanent deletion.
namespace Trash {
struct Directory {
    int fd;
    explicit Directory(int fd) : fd(fd) {}
    Directory(const Directory &) = delete;
    ~Directory() {
        if (fd >= 0)
            close(fd);
    }
    bool owned() const {
        struct stat st{};
        return fd >= 0 && !fstat(fd, &st) && st.st_uid == geteuid() && !(st.st_mode & 0022);
    }
};
inline int childDir(int parent, const char *name) {
    open_how how{};
    how.flags = O_DIRECTORY | O_RDONLY | O_CLOEXEC;
    how.resolve = RESOLVE_BENEATH | RESOLVE_NO_SYMLINKS | RESOLVE_NO_XDEV;
    return syscall(SYS_openat2, parent, name, &how, sizeof(how));
}
struct Bin {
    Directory files, info;
    explicit Bin(int parent) : files(childDir(parent, "files")), info(childDir(parent, "info")) {}
};

struct Identity {
    dev_t dev;
    ino_t ino;
    time_t seconds;
    long nanos;
    explicit Identity(const struct stat &st = {})
        : dev(st.st_dev), ino(st.st_ino), seconds(st.st_ctim.tv_sec), nanos(st.st_ctim.tv_nsec) {}
    bool operator==(const Identity &) const = default;
};

struct Item {
    std::shared_ptr<Bin> bin;
    QByteArray key;
    Identity payload, metadata;
    QString original;
    QDateTime deleted;
    qint64 size = 0;
    int kind = 0;
    QString name() const {
        return original.isEmpty() ? QFile::decodeName(key) : QFileInfo(original).fileName();
    }
    QByteArray infoName() const { return key + ".trashinfo"; }
};

struct Listing {
    QList<Item> items;
    QStringList problems;
};

inline void readInfo(Item &item, const QString &volume) {
    QFile f;
    const int fd =
        openat(item.bin->info.fd, item.infoName(), O_RDONLY | O_CLOEXEC | O_NONBLOCK | O_NOFOLLOW);
    if (fd < 0)
        return;
    struct stat st{};
    if (fstat(fd, &st) || !S_ISREG(st.st_mode) || st.st_uid != geteuid() ||
        !f.open(fd, QIODevice::ReadOnly, QFileDevice::AutoCloseHandle)) {
        close(fd);
        return;
    }
    item.metadata = Identity(st);
    auto lines = f.read(16384).split('\n');
    if (lines.takeFirst().trimmed() != "[Trash Info]")
        return;
    for (auto line : lines) {
        if (line.endsWith('\r'))
            line.chop(1);
        if (line.startsWith("DeletionDate="))
            item.deleted = QDateTime::fromString(QString::fromLatin1(line.mid(13)), Qt::ISODate);
        if (!line.startsWith("Path="))
            continue;
        const auto raw = QByteArray::fromPercentEncoding(line.mid(5));
        auto path = QFile::decodeName(raw);
        if (raw.contains('\0') || QFile::encodeName(path) != raw || path.isEmpty() || path.endsWith('/') ||
            QDir::cleanPath(path) != path || path == "." || path == ".." || path.startsWith("../"))
            continue;
        if (!volume.isEmpty()) {
            auto prefix = volume == "/" ? volume : volume + "/";
            if (!path.startsWith('/'))
                path.prepend(prefix);
            if (!path.startsWith(prefix))
                continue;
        }
        if (path.startsWith('/'))
            item.original = path;
    }
}

template <typename F> bool forEntries(int fd, F visit) {
    int copy = dup(fd);
    if (copy < 0)
        return false;
    DIR *dir = fdopendir(copy);
    if (!dir) {
        close(copy);
        return false;
    }
    const auto guard = qScopeGuard([dir] { closedir(dir); });
    for (;;) {
        errno = 0;
        auto e = readdir(dir);
        if (!e)
            return !errno;
        QByteArray name(e->d_name);
        if (name != "." && name != ".." && !visit(name))
            return false;
    }
}

inline Listing scan(QStringList volumes = {}) {
    Listing out;
    QSet<QPair<quint64, quint64>> seen;
    auto add = [&](int parent, const QByteArray &name, QString volume) {
        Directory root(childDir(parent, name));
        if (root.fd < 0 && errno == ENOENT)
            return;
        auto problem = [&] { out.problems << (volume.isEmpty() ? QString("Home") : volume); };
        if (!root.owned())
            return problem();
        auto bin = std::make_shared<Bin>(root.fd);
        struct stat st{};
        if (!bin->files.owned() || !bin->info.owned() || fstat(bin->files.fd, &st))
            return problem();
        auto id = qMakePair(quint64(st.st_dev), quint64(st.st_ino));
        if (seen.contains(id))
            return;
        seen.insert(id);
        bool ok = forEntries(bin->files.fd, [&](const QByteArray &key) {
            struct stat entry{};
            if (fstatat(bin->files.fd, key, &entry, AT_SYMLINK_NOFOLLOW)) {
                if (errno != ENOENT)
                    problem();
                return true;
            }
            Item item;
            item.bin = bin;
            item.key = key;
            item.payload = Identity(entry);
            item.size = entry.st_size;
            item.kind = S_ISDIR(entry.st_mode) ? 1 : S_ISLNK(entry.st_mode) ? 2 : 0;
            readInfo(item, volume);
            out.items.append(std::move(item));
            return true;
        });
        if (!ok)
            problem();
    };
    auto data = QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation);
    Directory home(open(QFile::encodeName(data), O_RDONLY | O_DIRECTORY | O_CLOEXEC));
    if (home.fd >= 0)
        add(home.fd, "Trash", {});
    else if (errno != ENOENT)
        out.problems << "Home";
    const auto uid = QByteArray::number(geteuid());
    for (auto &path : volumes) {
        Directory drive(open(QFile::encodeName(path), O_RDONLY | O_DIRECTORY | O_CLOEXEC | O_NOFOLLOW));
        if (drive.fd < 0)
            continue;
        Directory shared(childDir(drive.fd, ".Trash"));
        struct stat st{};
        if (shared.fd >= 0 && !fstat(shared.fd, &st) && (st.st_mode & S_ISVTX))
            add(shared.fd, uid, path);
        add(drive.fd, ".Trash-" + uid, path);
    }
    out.problems.removeDuplicates();
    std::sort(out.items.begin(), out.items.end(), [](const Item &a, const Item &b) {
        return a.deleted != b.deleted ? a.deleted > b.deleted : a.key < b.key;
    });
    return out;
}

// Descend only through real directories on the same mount. A trashed link
// (including a dangling one) is itself unlinked, never its destination.
inline bool erase(int parent, const QByteArray &key) {
    if (!unlinkat(parent, key, 0))
        return true;
    if (errno != EISDIR)
        return false;
    Directory dir(childDir(parent, key));
    return dir.fd >= 0 &&
           forEntries(dir.fd, [&](const QByteArray &child) { return erase(dir.fd, child); }) &&
           !unlinkat(parent, key, AT_REMOVEDIR);
}

inline bool matches(int parent, const QByteArray &name, Identity expected) {
    struct stat st{};
    return !fstatat(parent, name, &st, AT_SYMLINK_NOFOLLOW) ? Identity(st) == expected
                                                            : errno == ENOENT && !expected.ino;
}

enum class Operation { Restore, Empty };
inline bool apply(const Item &item, Operation op) {
    auto &bin = *item.bin;
    auto info = item.infoName();
    if (!matches(bin.files.fd, item.key, item.payload) || !matches(bin.info.fd, info, item.metadata))
        return false;
    if (op == Operation::Restore) {
        if (item.original.isEmpty())
            return false;
        QFileInfo dest(item.original);
        open_how how{};
        how.flags = O_PATH | O_DIRECTORY | O_CLOEXEC;
        how.resolve = RESOLVE_NO_SYMLINKS;
        Directory parent(syscall(SYS_openat2, AT_FDCWD, QFile::encodeName(dest.absolutePath()).constData(),
                                 &how, sizeof(how)));
        if (parent.fd < 0 || renameat2(bin.files.fd, item.key, parent.fd,
                                       QFile::encodeName(dest.fileName()), RENAME_NOREPLACE))
            return false;
    } else if (!erase(bin.files.fd, item.key))
        return false;
    return !item.metadata.ino ||
           (matches(bin.info.fd, info, item.metadata) && !unlinkat(bin.info.fd, info, 0));
}
} // namespace Trash
