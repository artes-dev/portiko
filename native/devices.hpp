#pragma once

#include <QtCore>
#include <QtDBus>

namespace Devices {
inline const QString service = "org.freedesktop.UDisks2";
inline const QString objectRoot = "/org/freedesktop/UDisks2";
inline const QString manager = "org.freedesktop.DBus.ObjectManager";
inline const QString filesystem = service + ".Filesystem";
inline const QString blockDevice = service + ".Block";
using Interfaces = QMap<QString, QVariantMap>;
using Objects = QMap<QDBusObjectPath, Interfaces>;
struct Volume {
    QString object, device, uuid, label, type;
    quint64 size = 0;
    bool operator==(const Volume &) const = default;
};
using Volumes = QList<Volume>;
struct Snapshot {
    Volumes mountable;
    QHash<QString, QString> labels;
    QSet<QString> ignored;
    bool operator==(const Snapshot &) const = default;
};

// udev maintains these links on tmpfs. They give us labels on first paint
// and when UDisks is unavailable, without opening any block devices.
inline const QString labelDirectory = "/dev/disk/by-label";
inline Snapshot localLabels(const QDir &dir = QDir(labelDirectory)) {
    Snapshot result;
    const auto entries = dir.entryInfoList(QDir::System | QDir::Files | QDir::Hidden, QDir::Unsorted);
    for (const auto &link : entries) {
        const auto device = link.symLinkTarget();
        if (!device.startsWith("/dev/"))
            continue;
        // udev encodes spaces and unsafe bytes as \xNN. Literal '%' is data.
        auto encoded = link.fileName().toUtf8().replace("%", "%25").replace("\\x", "%");
        result.labels.insert(device, QUrl::fromPercentEncoding(encoded));
    }
    return result;
}

inline QString deviceName(QByteArray bytes) {
    if (bytes.endsWith('\0'))
        bytes.chop(1);
    if (!bytes.startsWith("/dev/") || bytes.contains('\0'))
        return {};
    return QFile::decodeName(bytes);
}
inline Snapshot parse(const Objects &objects) {
    Snapshot result;
    for (auto it = objects.cbegin(); it != objects.cend(); ++it) {
        const auto &interfaces = it.value();
        const auto block = interfaces.value(blockDevice);
        const auto device = deviceName(block.value("Device").toByteArray());
        if (device.isEmpty())
            continue;
        const auto preferred = deviceName(block.value("PreferredDevice").toByteArray());
        if (block.value("HintIgnore").toBool()) {
            result.ignored.insert(device);
            if (!preferred.isEmpty())
                result.ignored.insert(preferred);
            continue;
        }
        if (!interfaces.contains(filesystem) || block.value("IdUsage") != "filesystem")
            continue;
        // The kernel tells us which paths are mounted in our namespace.
        // UDisks supplies display names for both mounted and offline disks.
        auto label = block.value("IdLabel").toString().trimmed();
        if (label.isEmpty())
            label = block.value("HintName").toString().trimmed();
        if (label.isEmpty())
            label = interfaces.value(service + ".Partition").value("Name").toString().trimmed();
        if (label.isEmpty()) {
            auto drive = block.value("Drive").value<QDBusObjectPath>();
            label = objects.value(drive).value(service + ".Drive").value("Model").toString().trimmed();
        }
        if (!label.isEmpty()) {
            result.labels.insert(device, label);
            if (!preferred.isEmpty())
                result.labels.insert(preferred, label);
        }
        const auto paths = interfaces.value(filesystem).value("MountPoints");
        // A missing or malformed property is not evidence that the device is free.
        if (paths.userType() == qMetaTypeId<QDBusArgument>()) {
            auto arg = paths.value<QDBusArgument>();
            if (arg.currentSignature() != "aay" || !qdbus_cast<QList<QByteArray>>(arg).isEmpty())
                continue;
        } else if (paths.userType() != qMetaTypeId<QList<QByteArray>>() ||
                   !paths.value<QList<QByteArray>>().isEmpty()) {
            continue;
        }
        Volume v{it.key().path(),
                 device,
                 block.value("IdUUID").toString(),
                 label,
                 block.value("IdType").toString(),
                 block.value("Size").toULongLong()};
        if (v.label.isEmpty())
            v.label = QLocale().formattedDataSize(v.size) + " · " + QFileInfo(v.device).fileName();
        result.mountable.append(v);
    }
    return result;
}
inline void discover(QObject *context, std::function<void(Snapshot, QString)> done) {
    auto request = QDBusMessage::createMethodCall(service, objectRoot, manager, "GetManagedObjects");
    auto call = new QDBusPendingCallWatcher(QDBusConnection::systemBus().asyncCall(request, 5000), context);
    QObject::connect(call, &QDBusPendingCallWatcher::finished, context, [call, done] {
        call->deleteLater();
        const auto reply = call->reply();
        if (reply.type() == QDBusMessage::ErrorMessage)
            return done({}, reply.errorMessage());
        if (reply.signature() != "a{oa{sa{sv}}}")
            return done({}, "Invalid UDisks2 device list.");
        done(parse(qdbus_cast<Objects>(reply.arguments().first())), {});
    });
}
inline void mount(QObject *context, const Volume &volume, std::function<void(QString, QString)> done) {
    // A block object path can be reused after unplugging a drive.
    discover(context, [context, volume, done](Snapshot list, QString error) {
        if (!error.isEmpty() || !list.mountable.contains(volume))
            return done({}, error.isEmpty()
                                ? "The drive changed or is already mounted. Refresh Devices and try again."
                                : error);
        auto request = QDBusMessage::createMethodCall(service, volume.object, filesystem, "Mount");
        request.setInteractiveAuthorizationAllowed(true);
        request << QVariantMap{};
        auto call =
            new QDBusPendingCallWatcher(QDBusConnection::systemBus().asyncCall(request, 120000), context);
        QObject::connect(call, &QDBusPendingCallWatcher::finished, context, [call, done] {
            call->deleteLater();
            QDBusPendingReply<QString> reply = *call;
            if (reply.isError())
                return done({}, reply.error().message());
            if (!reply.value().startsWith('/') || reply.value() == "/")
                return done({}, "Invalid mount point returned by UDisks2.");
            done(QDir::cleanPath(reply.value()), {});
        });
    });
}
} // namespace Devices
