#pragma once

#include "locations.hpp"
#include <optional>

// Dolphin shares network bookmarks through KDE's per-user XBEL file. Keep
// these URLs separate from kernel mount paths, especially for trash/unmount.
namespace KdePlaces {
struct Share {
    QString url, name;
    bool operator==(const Share &) const = default;
};
using Shares = QList<Share>;

inline QString address(const QString &href) {
    static const QSet<QString> protocols{"smb",    "sftp",    "fish", "ftp", "ftps",
                                         "webdav", "webdavs", "nfs",  "afp"};
    const QUrl url(href);
    if (!url.isValid() || !protocols.contains(url.scheme()) || url.host().isEmpty() || url.hasQuery() ||
        url.hasFragment())
        return {};
    // The public address is used in the sidebar, history and clipboard.
    return Locations::normalize(
        url.toString(QUrl::FullyEncoded | QUrl::StripTrailingSlash | QUrl::RemovePassword));
}

inline bool visible(QXmlStreamReader &xml) {
    bool show = true;
    while (xml.readNextStartElement()) {
        if (xml.name() != u"metadata" || xml.attributes().value("owner") != u"http://www.kde.org") {
            xml.skipCurrentElement();
            continue;
        }
        while (xml.readNextStartElement()) {
            if (xml.name() == u"IsHidden") {
                const auto flag = xml.readElementText().trimmed().toLower();
                if (flag == "true" || flag == "1")
                    show = false;
            } else if (xml.name() == u"OnlyInApp") {
                if (!xml.readElementText().trimmed().isEmpty())
                    show = false;
            } else {
                xml.skipCurrentElement();
            }
        }
    }
    return show;
}

inline QString placesFile() {
    return QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation) + "/user-places.xbel";
}

template <typename Visit> inline bool visitBookmarks(const QString &path, Visit visit) {
    const QFileInfo info(path);
    if (!info.exists())
        return true;
    QFile file(path);
    constexpr int limit = 2 * 1024 * 1024;
    if (!info.isFile() || info.size() > limit || !file.open(QIODevice::ReadOnly))
        return false;
    const auto data = file.read(limit + 1);
    if (file.error() != QFile::NoError || data.size() > limit)
        return false;
    QXmlStreamReader xml(data);
    if (!xml.readNextStartElement() || xml.name() != u"xbel")
        return false;
    QSet<QString> seen;
    while (xml.readNextStartElement()) {
        const auto href = xml.name() == u"bookmark" ? xml.attributes().value("href").toString() : QString();
        const auto url = address(href);
        if (url.isEmpty() || seen.contains(url)) {
            xml.skipCurrentElement();
            continue;
        }
        QString name;
        bool show = true;
        while (xml.readNextStartElement()) {
            if (xml.name() == u"title")
                name = xml.readElementText().trimmed();
            else if (xml.name() == u"info")
                show &= visible(xml);
            else
                xml.skipCurrentElement();
        }
        if (show) {
            if (Locations::isUrl(name) && !QUrl(name).password().isEmpty())
                name.clear();
            seen.insert(url);
            visit(url, name, href);
        }
    }
    // Keep the previous snapshot while a writer is midway through a save.
    while (!xml.atEnd())
        xml.readNext();
    return !xml.hasError();
}

inline std::optional<Shares> read(const QString &path) {
    Shares shares;
    if (!visitBookmarks(path, [&](const QString &url, const QString &name, const QString &) {
            shares.append({url, name.isEmpty() ? Locations::title(url) : name});
        }))
        return std::nullopt;
    return shares;
}

// Resolve a saved SMB sign-in only for the KIO Fuse call. Match the full
// normalized authority (including user and port) and whole path components.
// Re-read on demand so changing or removing a login takes effect immediately.
inline QUrl mountUrl(const QString &url) {
    const auto target = QUrl(url).adjusted(QUrl::RemovePassword);
    if (target.scheme() != "smb")
        return target;
    const auto key = address(url);
    if (key.isEmpty())
        return target;
    QUrl connection = target;
    qsizetype best = 0;
    const bool valid =
        visitBookmarks(placesFile(), [&](const QString &root, const QString &, const QString &href) {
            if (root.size() <= best || (key != root && !key.startsWith(root + '/')))
                return;
            best = root.size();
            connection.setPassword(QUrl(href).password(QUrl::FullyEncoded), QUrl::StrictMode);
        });
    return valid ? connection : target;
}

struct Watcher : QObject {
    QFileSystemWatcher watcher;
    QTimer debounce;
    const QString path = placesFile();

    Watcher(QObject *parent, std::function<void()> changed) : QObject(parent) {
        // A save can replace the inode, and the first bookmark can create the file.
        watcher.addPath(QFileInfo(path).absolutePath());
        debounce.setSingleShot(true);
        debounce.setInterval(120);
        connect(&watcher, &QFileSystemWatcher::fileChanged, this, [this] { debounce.start(); });
        connect(&watcher, &QFileSystemWatcher::directoryChanged, this, [this] {
            if (!watcher.files().contains(path) && QFileInfo::exists(path))
                debounce.start();
        });
        connect(&debounce, &QTimer::timeout, this, changed);
    }

    bool refresh(Shares &current) {
        if (!watcher.files().contains(path) && QFileInfo::exists(path))
            watcher.addPath(path);
        auto next = read(path);
        if (!next || *next == current)
            return false;
        current = std::move(*next);
        return true;
    }
};
} // namespace KdePlaces
