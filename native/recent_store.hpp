#pragma once

#include <QtCore>
#include <QtDBus>
#include <fcntl.h>
#include <sys/stat.h>
#include "mounts.hpp"

namespace Recent {
struct Item {
    QString path;
    QDateTime opened;
    quint64 size = 0, modified = 0, created = 0;
};

namespace Detail {
constexpr int limit = 200;
constexpr qint64 lifetime = 90LL * 24 * 60 * 60 * 1000;

inline QString stateFile() {
    auto root = qEnvironmentVariable("XDG_STATE_HOME");
    if (!QDir::isAbsolutePath(root))
        root = QDir::homePath() + "/.local/state";
    return root + "/portiko/recent.json";
}
inline bool enabled() {
    if (!QSettings().value("recentFiles", true).toBool())
        return false;
    const auto config = QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation);
    for (auto file : {"/kdeglobals", "/kiorc"}) {
        QSettings kde(config + file, QSettings::IniFormat);
        if (!kde.value("RecentDocuments/UseRecent", true).toBool() ||
            kde.value("RecentDocuments/MaxEntries", limit).toInt() == 0)
            return false;
    }
    return QSettings(config + "/gtk-3.0/settings.ini", QSettings::IniFormat)
        .value("Settings/gtk-recent-files-enabled", true)
        .toBool();
}
inline QByteArray read(const QString &name, int maxBytes) {
    const QFileInfo info(name);
    QFile file(name);
    if (info.isSymLink() || !info.isFile() || info.size() > maxBytes || !file.open(QIODevice::ReadOnly))
        return {};
    auto data = file.read(maxBytes + 1);
    return data.size() > maxBytes ? QByteArray() : data;
}
inline QJsonObject state() {
    return QJsonDocument::fromJson(read(stateFile(), 2 * 1024 * 1024)).object();
}
inline QString key(const QString &path) {
    return QString::fromLatin1(QCryptographicHash::hash(path.toUtf8(), QCryptographicHash::Sha256).toHex());
}

// All writes are private to Portiko. A timestamp hides older desktop entries
// without removing them from other applications or storing forgotten paths.
enum class Change { Open, Forget, Clear };
inline bool change(Change op, const QStringList &paths = {}) {
    const auto file = stateFile();
    if (!QDir().mkpath(QFileInfo(file).absolutePath()))
        return false;
    QLockFile lock(file + ".lock");
    if (!lock.tryLock(40))
        return false;
    const auto prior = state();
    auto opened = prior.value("opened").toObject();
    auto hidden = prior.value("hidden").toObject();
    auto after = prior.value("after").toInteger();
    const auto now = QDateTime::currentMSecsSinceEpoch();
    if (op == Change::Clear) {
        opened = {};
        hidden = {};
        after = now;
    } else if (op == Change::Forget) {
        for (const auto &path : paths) {
            opened.remove(path);
            hidden.insert(key(path), now);
        }
    } else {
        // Two opens can share a millisecond, including a reopen just after clear.
        auto latest = after;
        for (auto it = opened.constBegin(); it != opened.constEnd(); ++it)
            latest = qMax(latest, it.value().toInteger());
        opened.insert(paths.first(), qMax(now, qMin(latest, now + 999) + 1));
        hidden.remove(key(paths.first()));
    }
    for (auto entries : {&opened, &hidden}) {
        for (auto it = entries->begin(); it != entries->end();) {
            if (it.value().toInteger() < now - lifetime)
                it = entries->erase(it);
            else
                ++it;
        }
        const int cap = entries == &opened ? limit : 4096;
        if (entries->size() > cap) {
            auto names = entries->keys();
            std::sort(names.begin(), names.end(), [&](const auto &a, const auto &b) {
                return entries->value(a).toInteger() > entries->value(b).toInteger();
            });
            for (int i = cap; i < names.size(); ++i)
                entries->remove(names[i]);
        }
    }
    const auto bytes = QJsonDocument(QJsonObject{{"opened", opened}, {"hidden", hidden}, {"after", after}})
                           .toJson(QJsonDocument::Compact);
    QSaveFile out(file);
    return out.open(QIODevice::WriteOnly) &&
           out.setPermissions(QFileDevice::ReadOwner | QFileDevice::WriteOwner) &&
           out.write(bytes) == bytes.size() && out.commit();
}

inline QString localPath(const QString &href) {
    const QUrl url(href);
    if (!url.isValid() || !url.isLocalFile() || url.hasQuery() || url.hasFragment() ||
        (!url.authority().isEmpty() && url.authority() != "localhost"))
        return {};
    return url.path(QUrl::FullyDecoded);
}
inline bool valid(const QString &path) {
    return path.startsWith('/') && !path.startsWith("//") && !path.contains(QChar::Null) &&
           path.size() <= 4096 && QDir::cleanPath(path) == path;
}

// Each worker gets its own snapshot. Never use the UI thread's cached mount
// table here or stat a recent file on an offline share to test availability.
inline Mounts::Table mounts() {
    QFile file("/proc/self/mountinfo");
    Mounts::Table table;
    if (file.open(QIODevice::ReadOnly))
        table.parse(file.readAll());
    return table;
}
inline bool inspect(Item &item, const Mounts::Table &mounts) {
    if (!valid(item.path) || mounts.slow(item.path))
        return false;
    struct statx st{};
    if (::statx(AT_FDCWD, QFile::encodeName(item.path).constData(),
                AT_SYMLINK_NOFOLLOW | AT_NO_AUTOMOUNT | AT_STATX_DONT_SYNC,
                STATX_TYPE | STATX_SIZE | STATX_BTIME | STATX_MTIME, &st) ||
        !S_ISREG(st.stx_mode))
        return false;
    item.size = st.stx_size;
    item.modified = std::max<int64_t>(0, st.stx_mtime.tv_sec);
    item.created = std::max<int64_t>(0, st.stx_btime.tv_sec);
    return true;
}

using Times = QHash<QString, qint64>;
inline void add(Times &entries, const QString &path, qint64 when) {
    if (when > entries.value(path) && valid(path))
        entries.insert(path, when);
}

inline void bookmarks(Times &entries, const QString &file) {
    QXmlStreamReader xml(read(file, 4 * 1024 * 1024));
    if (!xml.readNextStartElement() || xml.name() != u"xbel")
        return;
    while (xml.readNextStartElement()) {
        if (xml.name() != u"bookmark") {
            xml.skipCurrentElement();
            continue;
        }
        const auto attributes = xml.attributes();
        const auto path = localPath(attributes.value("href").toString());
        qint64 opened = 0;
        for (auto field : {"added", "modified", "visited"}) {
            const auto stamp = QDateTime::fromString(attributes.value(field).toString(), Qt::ISODate);
            if (stamp.isValid())
                opened = qMax(opened, stamp.toMSecsSinceEpoch());
        }
        bool hidden = false;
        while (!xml.atEnd() && !(xml.isEndElement() && xml.name() == u"bookmark")) {
            xml.readNext();
            hidden |= xml.isStartElement() && xml.name() == u"private";
        }
        if (!hidden && !xml.hasError())
            add(entries, path, opened);
    }
}
inline void legacy(Times &entries, const QString &folder) {
    QDirIterator it(folder, {"*.desktop"}, QDir::Files | QDir::NoSymLinks);
    for (int i = 0; i < 512 && it.hasNext(); ++i) {
        const auto file = it.next();
        const auto info = it.fileInfo();
        if (info.size() > 16384)
            continue;
        QSettings link(file, QSettings::IniFormat);
        const auto path = localPath(link.value("Desktop Entry/URL").toString());
        add(entries, path, info.lastModified().toMSecsSinceEpoch());
    }
}

// Plasma's Recent Files view also includes opens reported only to the activity
// manager. Query just the current activity, without starting a service or
// requiring QtSql, KDE libraries or SQLite development headers on other desktops.
struct sqlite3;
inline void activityFiles(Times &entries, const QString &database, const QUuid &id) {
    QLibrary lib("sqlite3", 0);
    using Open = int (*)(const char *, sqlite3 **, int, const char *);
    using Callback = int (*)(void *, int, char **, char **);
    using Exec = int (*)(sqlite3 *, const char *, Callback, void *, char **);
    using Close = int (*)(sqlite3 *);
    auto open = reinterpret_cast<Open>(lib.resolve("sqlite3_open_v2"));
    auto exec = reinterpret_cast<Exec>(lib.resolve("sqlite3_exec"));
    auto close = reinterpret_cast<Close>(lib.resolve("sqlite3_close"));
    if (!open || !exec || !close)
        return;
    sqlite3 *db = nullptr;
    constexpr int readOnly = 1; // SQLITE_OPEN_READONLY
    if (open(QFile::encodeName(database).constData(), &db, readOnly, nullptr) == 0) {
        const auto sql = QStringLiteral("SELECT targettedResource, MAX(start) FROM ResourceEvent "
                                        "WHERE usedActivity='%1' AND targettedResource LIKE '/%' "
                                        "GROUP BY targettedResource ORDER BY MAX(start) DESC LIMIT 1024")
                             .arg(id.toString(QUuid::WithoutBraces))
                             .toUtf8();
        exec(
            db, sql.constData(),
            [](void *ctx, int count, char **row, char **) {
                if (count == 2 && row[0] && row[1]) {
                    const auto seconds = QByteArray(row[1]).toLongLong();
                    if (seconds > 0 && seconds < 10000000000LL)
                        add(*static_cast<Times *>(ctx), QString::fromUtf8(row[0]), seconds * 1000);
                }
                return 0;
            },
            &entries, nullptr);
    }
    if (db)
        close(db);
}
inline void activity(Times &entries, const QString &database) {
    const QFileInfo info(database);
    if (!info.isFile() || info.isSymLink() || info.size() > 64 * 1024 * 1024)
        return;
    auto message = QDBusMessage::createMethodCall("org.kde.ActivityManager", "/ActivityManager/Activities",
                                                  "org.kde.ActivityManager.Activities", "CurrentActivity");
    message.setAutoStartService(false);
    const QDBusReply<QString> reply = QDBusConnection::sessionBus().call(message, QDBus::Block, 300);
    const QUuid id(reply.value());
    if (reply.isValid() && !id.isNull())
        activityFiles(entries, database, id);
}
} // namespace Detail

inline bool record(const QString &path) {
    Item item{path, {}};
    return Detail::enabled() && Detail::inspect(item, Detail::mounts()) &&
           Detail::change(Detail::Change::Open, {path});
}
inline bool forget(const QStringList &paths) {
    return !paths.isEmpty() && std::all_of(paths.cbegin(), paths.cend(), Detail::valid) &&
           Detail::change(Detail::Change::Forget, paths);
}
inline bool forget(const QString &path) {
    return forget(QStringList{path});
}
inline bool clear() {
    return Detail::change(Detail::Change::Clear);
}

// Call off the GUI thread. Inspect only the newest candidates, never scan
// the folders containing the files or open a file to learn its type.
inline QList<Item> load() {
    if (!Detail::enabled())
        return {};
    const auto base = QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation);
    Detail::Times entries;
    Detail::bookmarks(entries, base + "/recently-used.xbel");
    Detail::legacy(entries, base + "/RecentDocuments");
    Detail::activity(entries, base + "/kactivitymanagerd/resources/database");
    const auto state = Detail::state();
    const auto opened = state.value("opened").toObject();
    const auto hidden = state.value("hidden").toObject();
    const auto now = QDateTime::currentMSecsSinceEpoch();
    const auto cutoff = qMax(state.value("after").toInteger(), now - Detail::lifetime);
    for (auto it = opened.begin(); it != opened.end(); ++it)
        Detail::add(entries, it.key(), it.value().toInteger());
    QList<Item> ordered;
    for (auto it = entries.cbegin(); it != entries.cend(); ++it) {
        if (it.value() <= cutoff || it.value() > now + 1000 ||
            (!hidden.isEmpty() && it.value() <= hidden.value(Detail::key(it.key())).toInteger()))
            continue;
        ordered.append({it.key(), QDateTime::fromMSecsSinceEpoch(it.value())});
    }
    std::sort(ordered.begin(), ordered.end(), [](const Item &a, const Item &b) {
        return a.opened == b.opened ? a.path < b.path : a.opened > b.opened;
    });
    const auto mounts = Detail::mounts();
    QList<Item> result;
    for (int i = 0; i < ordered.size() && i < 1024 && result.size() < Detail::limit; ++i)
        if (Detail::inspect(ordered[i], mounts))
            result << ordered[i];
    return result;
}
} // namespace Recent
