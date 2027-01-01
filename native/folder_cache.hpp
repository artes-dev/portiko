#pragma once
#include "mounts.hpp"
#include <list>
#include <sys/inotify.h>

// Store only complete listings. The rows and sort permutation share storage
// with the active model until it changes. All calls run on the UI thread.
struct FolderCache {
    struct Snapshot {
        QString path;
        int wd;
        quint64 ticket;
        QElapsedTimer age;
        DirectoryRows rows;
        QVector<int> order;
        int sort = -1;
        qsizetype cost = 0;
        static int sortKey(const Filter &f) {
            return f.column * 16 + f.direction * 8 + f.natural * 4 + f.hiddenLast * 2 + f.foldersFirst;
        }
        void restore(Filter &filter) const {
            if (filter.column != 1 && sort == sortKey(filter))
                filter.restoredOrder = order;
        }
    };
    static constexpr qsizetype budget = 8 * 1024 * 1024;
    static constexpr int maxFolders = 12;
    static constexpr unsigned changes = IN_ONLYDIR | IN_CREATE | IN_DELETE | IN_ATTRIB | IN_CLOSE_WRITE |
                                        IN_MOVED_FROM | IN_MOVED_TO | IN_MOVE_SELF | IN_DELETE_SELF |
                                        IN_MODIFY;
    int fd = ::inotify_init1(IN_NONBLOCK | IN_CLOEXEC);
    quint64 next = 0;
    qsizetype used = 0;
    std::list<Snapshot> recent;
    ~FolderCache() {
        if (fd >= 0)
            ::close(fd);
    }
    void erase(std::list<Snapshot>::iterator it) {
        if (it->wd >= 0)
            ::inotify_rm_watch(fd, it->wd);
        used -= it->cost;
        recent.erase(it);
    }
    // Drain synchronously so an immediate Back after a write cannot race
    // queued Qt signals. Overflow, lost watches and cancellations fail closed.
    void drain() {
        alignas(inotify_event) char events[8192];
        while (fd >= 0) {
            auto n = ::read(fd, events, sizeof(events));
            if (n < 0 && errno == EINTR)
                continue;
            if (n < 0 && errno == EAGAIN)
                return;
            if (n <= 0) {
                while (!recent.empty())
                    erase(recent.begin());
                return;
            }
            for (ssize_t offset = 0; offset < n;) {
                auto event = reinterpret_cast<const inotify_event *>(events + offset);
                for (auto it = recent.begin(); it != recent.end();) {
                    auto current = it++;
                    if ((event->mask & IN_Q_OVERFLOW) || current->wd == event->wd)
                        erase(current);
                }
                offset += sizeof(inotify_event) + event->len;
            }
        }
    }
    quint64 begin(const QString &path) {
        drain();
        for (auto it = recent.begin(); it != recent.end();) {
            auto current = it++;
            if (current->path == path)
                erase(current);
        }
        if (fd < 0 || Mounts::slow(path))
            return 0;
        int wd = ::inotify_add_watch(fd, QFile::encodeName(path).constData(), changes);
        if (wd < 0)
            return 0;
        // Different path strings can resolve to the same watch.
        for (auto &other : recent)
            if (other.wd == wd)
                return 0;
        return insert(path, wd);
    }
    quint64 insert(const QString &path, int wd) {
        if (recent.size() >= maxFolders)
            erase(std::prev(recent.end()));
        auto &s = recent.emplace_front();
        s.path = path;
        s.wd = wd;
        s.ticket = ++next;
        s.age.start();
        return s.ticket;
    }
    // A remote snapshot is useful only while a fresh scan is running.
    // It can never satisfy a local lookup, even after a drive is unmounted.
    std::optional<Snapshot> preview(const QString &key) {
        for (const auto &s : recent)
            if (s.wd < 0 && s.path == key && s.age.elapsed() < 30000)
                return s;
        return {};
    }
    void forgetPreview(const QString &key) {
        for (auto it = recent.begin(); it != recent.end();) {
            auto current = it++;
            if (current->wd < 0 && current->path == key)
                erase(current);
        }
    }
    void rememberPreview(const QString &key, const Filter &filter) {
        forgetPreview(key);
        publish(insert(key, -1), filter);
    }
    void publish(quint64 ticket, const Filter &filter) {
        if (!ticket)
            return;
        drain();
        for (auto it = recent.begin(); it != recent.end(); ++it) {
            if (it->ticket != ticket)
                continue;
            const qsizetype cost =
                1024 + filter.files.rows.storageBytes() + filter.order.capacity() * sizeof(int);
            if (cost > budget) {
                erase(it);
                return;
            }
            it->rows = filter.files.rows;
            it->sort = Snapshot::sortKey(filter);
            it->order = filter.order;
            it->cost = cost;
            used += cost;
            recent.splice(recent.begin(), recent, it);
            while (used > budget)
                erase(std::prev(recent.end()));
            return;
        }
    }
    bool sameDirectory(const Snapshot &s) {
        if (s.age.elapsed() > 60000 || Mounts::slow(s.path))
            return false;
        const int wd = ::inotify_add_watch(fd, QFile::encodeName(s.path).constData(), changes);
        if (wd == s.wd)
            return true;
        if (wd >= 0 &&
            std::none_of(recent.begin(), recent.end(), [wd](auto &item) { return item.wd == wd; }))
            ::inotify_rm_watch(fd, wd);
        return false;
    }
    std::optional<Snapshot> lookup(const QString &path) {
        drain();
        for (auto it = recent.begin(); it != recent.end(); ++it) {
            if (it->wd < 0 || it->path != path || !it->cost)
                continue;
            // Re-check the watch identity in case an ancestor was replaced.
            // Expire even quiet folders to bound missed external hardlink writes.
            if (!sameDirectory(*it)) {
                erase(it);
                break;
            }
            recent.splice(recent.begin(), recent, it);
            return recent.front();
        }
        return {};
    }
};
inline FolderCache &folderCache() {
    static FolderCache cache;
    return cache;
}
