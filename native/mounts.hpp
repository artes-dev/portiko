#pragma once
#include <poll.h>

namespace Mounts {
inline QString decode(QByteArray field) {
    return QString::fromUtf8(
        field.replace("\\040", " ").replace("\\011", "\t").replace("\\012", "\n").replace("\\134", "\\"));
}
inline bool network(const QByteArray &fs) {
    return fs == "fuse.rclone" || fs == "fuse.sshfs" || fs.startsWith("nfs") || fs == "cifs" ||
           fs == "smb3" || fs == "davfs" || fs == "fuse.davfs" || fs == "fuse.s3fs";
}
struct Table {
    QList<QPair<QString, bool>> roots;
    void parse(const QByteArray &snapshot) {
        roots.clear();
        for (const auto &line : snapshot.split('\n')) {
            auto fields = line.split(' ');
            int sep = fields.indexOf("-");
            if (sep < 6 || sep + 2 >= fields.size())
                continue;
            const auto &fs = fields[sep + 1];
            roots.append({decode(fields[4]), network(fs) || fs.startsWith("fuse.") || fs == "fuse" ||
                                                 fs == "autofs" || fs == "9p"});
        }
    }
    bool slow(const QString &path) const {
        qsizetype longest = 0;
        bool result = false;
        for (const auto &[root, remote] : roots) {
            if (root.size() >= longest && path.startsWith(root) &&
                (root == "/" || path.size() == root.size() || path[root.size()] == '/')) {
                result = remote;
                longest = root.size();
            }
        }
        return result;
    }
};
// Linux signals mount namespace changes on the open descriptor. Never probe
// free space, resolve symlinks or contact a remote server to classify a path.
inline bool slow(const QString &path) {
    static QFile file("/proc/self/mountinfo");
    static Table table;
    pollfd descriptor{file.handle(), POLLPRI, 0};
    if (!file.isOpen() || ::poll(&descriptor, 1, 0) != 0) {
        file.close();
        if (!file.open(QFile::ReadOnly))
            return true;
        table.parse(file.readAll());
    }
    return table.slow(path);
}
} // namespace Mounts
