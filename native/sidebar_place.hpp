#pragma once
#include "mounts.hpp"
#include "devices.hpp"
#include <optional>

namespace Sidebar {
// Sidebar identities are scoped by section. Hiding a mount must not hide a
// bookmark for the same path, and editing a default place keeps its identity.
struct Place {
    QString section, name, symbol, folder, id;
    QString mountId, fs, device;
    QStringList otherFolders;
    std::optional<Devices::Volume> offline;
    bool canUnmount = false;
    Place(QString section = {}, QString name = {}, QString symbol = {}, QString folder = {})
        : section(section), name(name), symbol(symbol), folder(folder) {
        if (!folder.isEmpty())
            id = section + "/" +
                 (section == "Places" ? symbol : QString::fromLatin1(QUrl::toPercentEncoding(folder)));
    }
    QString key() const { return "sidebar/entries/" + id + "/"; }
    bool drive() const { return section == "Devices" || section == "Remote"; }
    bool hidden(const QSettings &settings) const {
        auto keyNow = key() + "hidden";
        if (!drive() || settings.contains(keyNow))
            return settings.value(keyNow).toBool();
        // Keep per-entry choices from before Devices and Remote were split.
        const auto oldId = folder == "network:/" ? "Places/cloud" : "Drives/" + id.section('/', 1);
        return settings.value("sidebar/entries/" + oldId + "/hidden").toBool();
    }
    bool bookmark() const { return section == "Pinned"; }
    bool trash() const { return id == "Places/trash"; }
};

inline bool removablePath(const QString &folder) {
    return folder.startsWith("/mnt/") || folder.startsWith("/media/") || folder.startsWith("/run/media/");
}

// Data disks may be mounted directly at /data, /scratch, etc. Exclude OS
// trees and the usual service mounts rather than requiring a desktop prefix.
inline bool dataPath(const QString &folder) {
    if (removablePath(folder))
        return true;
    static const QSet<QString> system{"boot", "efi", "etc", "dev",  "proc", "sys",   "run",  "tmp",  "usr",
                                      "var",  "opt", "bin", "sbin", "lib",  "lib64", "root", "snap", "nix"};
    return folder.startsWith('/') && !folder.startsWith("/.") && folder != "/home" && folder != "/srv" &&
           !system.contains(folder.section('/', 1, 1));
}

// Read the kernel snapshot without probing free space on remote filesystems.
template <class Label>
inline QList<Place> driveEntries(const QByteArray &snapshot, Label labelOf,
                                 const Devices::Snapshot &info = {}) {
    QList<Place> result;
    Place root("Devices", "File System", "drive", "/");
    QHash<QString, int> users;
    struct Mount {
        Place place;
        bool topLevel;
    };
    QList<QList<Mount>> local;
    QHash<QString, int> group;
    for (auto line : snapshot.split('\n')) {
        auto fields = line.split(' ');
        int sep = fields.indexOf("-");
        if (sep < 6 || sep + 2 >= fields.size())
            continue;
        auto fs = fields[sep + 1];
        auto device = Mounts::decode(fields[sep + 2]);
        bool block = device.startsWith("/dev/");
        if (block)
            ++users[device];
        bool net = Mounts::network(fs);
        auto folder = Mounts::decode(fields[4]);
        const bool topLevel = fields[3] == "/";
        if (folder != "/" && !net &&
            (!block || info.ignored.contains(device) || !dataPath(folder) || (!topLevel && fs != "btrfs")))
            continue;
        Place item(net ? "Remote" : "Devices", labelOf(folder), net ? "cloud" : "drive", folder);
        item.mountId = QString::fromLatin1(fields[0]);
        item.fs = QString::fromLatin1(fs);
        item.device = device;
        if (folder == "/") {
            root.device = device;
            root.mountId = item.mountId;
        } else if (net) {
            item.canUnmount = true;
            result << std::move(item);
        } else {
            if (!group.contains(device)) {
                group.insert(device, local.size());
                local.append(QList<Mount>{});
            }
            local[group.value(device)].append({std::move(item), topLevel});
        }
    }
    result.prepend(root);
    for (auto &mounts : local) {
        if (mounts.first().place.device == root.device)
            continue;
        // Prefer the whole filesystem, then the shallowest mount point.
        // Btrfs may expose only subvolumes, in arbitrary mount order.
        std::sort(mounts.begin(), mounts.end(), [](const Mount &a, const Mount &b) {
            if (a.topLevel != b.topLevel)
                return a.topLevel;
            const auto x = a.place.folder.count('/'), y = b.place.folder.count('/');
            return x == y ? a.place.folder < b.place.folder : x < y;
        });
        auto &item = mounts.first().place;
        item.name = info.labels.value(item.device, item.name);
        item.canUnmount = removablePath(item.folder) && users.value(item.device) == 1;
        for (int i = 1; i < mounts.size(); ++i)
            item.otherFolders << mounts.at(i).place.folder;
        result << std::move(item);
    }
    return result;
}
} // namespace Sidebar
