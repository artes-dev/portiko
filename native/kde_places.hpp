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
    // A KDE bookmark can contain credentials. Keep the user for KIO's
    // authentication prompt, but never copy a password into sidebar state.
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

inline std::optional<Shares> read(const QString &path) {
    const QFileInfo info(path);
    if (!info.exists())
        return Shares{};
    QFile file(path);
    constexpr int limit = 2 * 1024 * 1024;
    if (!info.isFile() || info.size() > limit || !file.open(QIODevice::ReadOnly))
        return std::nullopt;
    const auto data = file.read(limit + 1);
    if (file.error() != QFile::NoError || data.size() > limit)
        return std::nullopt;
    QXmlStreamReader xml(data);
    if (!xml.readNextStartElement() || xml.name() != u"xbel")
        return std::nullopt;
    Shares shares;
    QSet<QString> seen;
    while (xml.readNextStartElement()) {
        const auto url =
            xml.name() == u"bookmark" ? address(xml.attributes().value("href").toString()) : QString();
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
            shares.append({url, name.isEmpty() ? Locations::title(url) : name});
        }
    }
    // Keep the previous snapshot while a writer is midway through a save.
    while (!xml.atEnd())
        xml.readNext();
    if (xml.hasError())
        return std::nullopt;
    return shares;
}

struct Watcher : QObject {
    QFileSystemWatcher watcher;
    QTimer debounce;
    const QString dir = QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation);
    const QString path = dir + "/user-places.xbel";

    Watcher(QObject *parent, std::function<void()> changed) : QObject(parent) {
        // A save can replace the inode, and the first bookmark can create the file.
        watcher.addPath(dir);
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
