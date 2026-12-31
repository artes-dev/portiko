#pragma once

#include <QtCore>
#include <QtDBus>

namespace Devices {
inline const QString service = "org.freedesktop.UDisks2";
inline const QString objectRoot = "/org/freedesktop/UDisks2";
inline const QString manager = "org.freedesktop.DBus.ObjectManager";
inline const QString filesystem = service + ".Filesystem";
using Interfaces = QMap<QString, QVariantMap>;
using Objects = QMap<QDBusObjectPath, Interfaces>;
struct Volume {
    QString object, device, uuid, label, type;
    quint64 size = 0;
    bool operator==(const Volume &) const = default;
};
using Volumes = QList<Volume>;
inline Volumes unmounted(const Objects &objects) {
    Volumes result;
    for (auto it = objects.cbegin(); it != objects.cend(); ++it) {
        const auto &interfaces = it.value();
        auto block = interfaces.value(service + ".Block");
        if (!interfaces.contains(filesystem) || block.value("HintIgnore").toBool() ||
            block.value("IdUsage") != "filesystem")
            continue;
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
        auto bytes = block.value("Device").toByteArray();
        if (bytes.endsWith('\0'))
            bytes.chop(1);
        if (!bytes.startsWith("/dev/") || bytes.contains('\0'))
            continue;
        Volume v{it.key().path(),
                 QFile::decodeName(bytes),
                 block.value("IdUUID").toString(),
                 block.value("IdLabel").toString(),
                 block.value("IdType").toString(),
                 block.value("Size").toULongLong()};
        if (v.label.isEmpty())
            v.label = QLocale().formattedDataSize(v.size) + " · " + QFileInfo(v.device).fileName();
        result.append(v);
    }
    return result;
}
inline void discover(QObject *context, std::function<void(Volumes, QString)> done) {
    auto request = QDBusMessage::createMethodCall(service, objectRoot, manager, "GetManagedObjects");
    auto call = new QDBusPendingCallWatcher(QDBusConnection::systemBus().asyncCall(request, 5000), context);
    QObject::connect(call, &QDBusPendingCallWatcher::finished, context, [call, done] {
        call->deleteLater();
        const auto reply = call->reply();
        if (reply.type() == QDBusMessage::ErrorMessage)
            return done({}, reply.errorMessage());
        if (reply.signature() != "a{oa{sa{sv}}}")
            return done({}, "Invalid UDisks2 device list.");
        done(unmounted(qdbus_cast<Objects>(reply.arguments().first())), {});
    });
}
inline void mount(QObject *context, const Volume &volume, std::function<void(QString, QString)> done) {
    // A block object path can be reused after unplugging a drive.
    discover(context, [context, volume, done](Volumes list, QString error) {
        if (!error.isEmpty() || !list.contains(volume))
            return done({}, error.isEmpty()
                                ? "The drive changed or is already mounted. Refresh Drives and try again."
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
