#pragma once
#include <atomic>
#include <sys/stat.h>

// In memory only. A separate inotify instance belongs to each completed
// traversal. Any event (including overflow) retires the entire index.
struct SearchIndex {
    const int fd = ::inotify_init1(IN_NONBLOCK | IN_CLOEXEC);
    const QString root;
    const bool hidden;
    QElapsedTimer age;
    QByteArray paths, basenames;
    QVector<QPair<qsizetype, QByteArray>> folders;
    SearchIndex(QString path, bool dots) : root(std::move(path)), hidden(dots) { age.start(); }
    ~SearchIndex() {
        if (fd >= 0)
            ::close(fd);
    }
    bool valid() const {
        pollfd item{fd, POLLIN, 0};
        return fd >= 0 && age.elapsed() < 120000 && ::poll(&item, 1, 0) == 0;
    }
    bool splitReply(QByteArray &data) {
        if (data.size() < 9)
            return false;
        const auto size = qFromLittleEndian<quint64>(data.constData() + data.size() - 8);
        if (size > quint64(data.size() - 9))
            return false;
        const auto end = data.size() - 9 - qsizetype(size);
        if (uchar(data[end]) != 255)
            return false;
        bool complete = size && size <= 4194304 && uchar(data.at(end + 1)) == 255 &&
                        data.at(data.size() - 9) == '\0' && valid();
        if (complete) {
            paths = data.mid(end + 1, size);
            // QByteArray uses ASCII case folding, matching the worker.
            basenames = paths.toLower();
            for (qsizetype offset = 0; offset < paths.size();) {
                auto start = paths.indexOf(char(255), offset);
                if (start < 0)
                    break;
                offset = paths.indexOf('\0', start) + 1;
                if (offset <= start + 1 || folders.size() >= 2048) {
                    complete = false;
                    break;
                }
                folders.append({offset, paths.mid(start + 1, offset - start - 2)});
                memset(basenames.data() + start, 0, offset - start);
            }
        }
        data.truncate(end);
        return complete;
    }
    static bool append(DirectoryRows &rows, const QByteArray &path, QByteArrayView name) {
        struct statx st{};
        if (::statx(AT_FDCWD, path.constData(), AT_SYMLINK_NOFOLLOW | AT_STATX_DONT_SYNC,
                    STATX_BASIC_STATS | STATX_BTIME, &st))
            return false;
        int mode = st.stx_mode;
        int kind = S_ISDIR(mode) ? 1 : S_ISLNK(mode) ? 2 : S_ISREG(mode) ? 0 : 3;
        rows.append(name, st.stx_size, std::max<int64_t>(0, st.stx_mtime.tv_sec),
                    std::max<int64_t>(0, st.stx_btime.tv_sec), kind);
        return true;
    }
    // Match only basenames, just like scan.blood. Re-read metadata only
    // for actual hits, never trust a cached size or timestamp.
    std::optional<DirectoryRows> find(const QString &query, const std::atomic_bool &cancel) const {
        const auto needle = query.toUtf8().toLower();
        if (needle.isEmpty() || needle.contains('\0') || !valid())
            return {};
        qsizetype folder = 0;
        DirectoryRows rows;
        const auto base = QFile::encodeName(root) + '/';
        for (qsizetype offset = 0; offset < basenames.size();) {
            const auto *found = static_cast<const char *>(::memmem(basenames.constData() + offset,
                                                                   basenames.size() - offset,
                                                                   needle.constData(), needle.size()));
            if (!found)
                break;
            const auto pos = found - basenames.constData();
            while (folder + 1 < folders.size() && folders[folder + 1].first <= pos)
                ++folder;
            const auto start = pos == 0 ? 0 : paths.lastIndexOf('\0', pos - 1) + 1;
            const auto end = paths.indexOf('\0', pos);
            if (end < 0 || cancel.load() || rows.size() >= 49999)
                return {};
            auto name = folders[folder].second + paths.mid(start, end - start);
            if (!append(rows, base + name, name))
                return {};
            offset = end + 1;
        }
        if (!valid())
            return {};
        return rows;
    }
};

// Baloo can provide a useful first page while the full substring search
// runs. Its coverage and tokenization differ, so never use it for final counts.
namespace Baloo {
inline QString executable(const QString &query) {
    static const QRegularExpression simple("^[a-zA-Z0-9_]{2,80}$");
    if (!simple.match(query).hasMatch())
        return {};
    const auto config = QStandardPaths::locate(QStandardPaths::GenericConfigLocation, "baloofilerc");
    if (!config.isEmpty() &&
        !QSettings(config, QSettings::IniFormat).value("Basic Settings/Indexing-Enabled", true).toBool())
        return {};
    return QStandardPaths::findExecutable("baloosearch6");
}
inline DirectoryRows preview(const QString &exe, const QString &root, const QString &query, bool hidden) {
    DirectoryRows rows;
    QProcess p;
    p.start(exe, {"-d", root, "-l", "256", "-s", "none", "filename:" + query});
    if (!p.waitForFinished(1200)) {
        p.kill();
        p.waitForFinished();
        return rows;
    }
    const auto base = QFile::encodeName(root == "/" ? root : root + "/");
    const auto needle = query.toUtf8().toLower();
    QSet<QByteArray> seen;
    for (auto path : p.readAllStandardOutput().split('\n')) {
        if (!path.startsWith(base) || path.contains('\0') || seen.contains(path))
            continue;
        const auto name = path.mid(base.size());
        if (name.startsWith('/') || name.endsWith('/') || name.contains("//") ||
            name.split('/').contains("..") || name.split('/').contains(".") ||
            (!hidden && (name.startsWith('.') || name.contains("/."))) ||
            !name.mid(name.lastIndexOf('/') + 1).toLower().contains(needle))
            continue;
        const auto folder = QFileInfo(QFile::decodeName(path)).absolutePath();
        if (QFileInfo(folder).canonicalFilePath() != folder)
            continue;
        seen.insert(path);
        SearchIndex::append(rows, path, name);
    }
    return rows;
}
} // namespace Baloo
