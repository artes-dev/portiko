#pragma once
#include "devices.hpp"
#include <optional>

namespace Sidebar {
// Sidebar identities are scoped by section. Hiding a mount must not hide a
// bookmark for the same path, and editing a default place keeps its identity.
struct Place {
    QString section, name, symbol, folder, id;
    QString mountId, fs, device;
    std::optional<Devices::Volume> offline;
    bool canUnmount = false;
    Place(QString section = {}, QString name = {}, QString symbol = {}, QString folder = {})
        : section(section), name(name), symbol(symbol), folder(folder) {
        if (!folder.isEmpty())
            id = section + "/" +
                 (section == "Places" ? symbol : QString::fromLatin1(QUrl::toPercentEncoding(folder)));
    }
    QString key() const { return "sidebar/entries/" + id + "/"; }
    bool drive() const { return section == "Drives"; }
    bool bookmark() const { return section == "Pinned"; }
    bool trash() const { return id == "Places/trash"; }
};

// Read the kernel snapshot without probing free space on remote filesystems.
template <class Label> inline QList<Place> driveEntries(const QByteArray &snapshot, Label labelOf) {
    QList<Place> local, remote;
    Place root("Drives", "File System", "drive", "/");
    QHash<QString, int> users;
    auto decode = [](QByteArray field) {
        return QString::fromUtf8(field.replace("\\040", " ")
                                     .replace("\\011", "\t")
                                     .replace("\\012", "\n")
                                     .replace("\\134", "\\"));
    };
    for (auto line : snapshot.split('\n')) {
        auto fields = line.split(' ');
        int sep = fields.indexOf("-");
        if (sep < 6 || sep + 2 >= fields.size())
            continue;
        auto fs = fields[sep + 1];
        auto device = decode(fields[sep + 2]);
        bool block = device.startsWith("/dev/");
        if (block)
            ++users[device];
        bool net = fs == "fuse.rclone" || fs == "fuse.sshfs" || fs.startsWith("nfs") || fs == "cifs" ||
                   fs == "smb3" || fs == "davfs" || fs == "fuse.davfs" || fs == "fuse.s3fs";
        auto folder = decode(fields[4]);
        bool volume = block && (folder.startsWith("/mnt/") || folder.startsWith("/media/") ||
                                folder.startsWith("/run/media/"));
        if (folder != "/" && !volume && !net)
            continue;
        Place item("Drives", labelOf(folder), net ? "cloud" : "drive", folder);
        item.mountId = QString::fromLatin1(fields[0]);
        item.fs = QString::fromLatin1(fs);
        item.device = device;
        if (folder == "/") {
            root.device = device;
            root.mountId = item.mountId;
        } else if (net) {
            item.canUnmount = true;
            remote << item;
        } else {
            local << item;
        }
    }
    for (auto &item : local)
        item.canUnmount = users.value(item.device) == 1 && item.device != root.device;
    remote.prepend(root);
    return remote + local;
}
} // namespace Sidebar
