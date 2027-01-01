#pragma once

#include <QtCore>
#include <QtDBus>

// History and bookmarks use the URL. Only filesystem operations see the
// session-specific FUSE path. Keep literal local names (including # and %) intact.
namespace Locations {
inline bool isUrl(const QString &value) {
    if (value.isEmpty() || !value.front().isLetter())
        return false;
    static const QRegularExpression scheme("^[a-zA-Z][a-zA-Z0-9+.-]*:/");
    return scheme.match(value).hasMatch();
}
inline QString normalize(const QString &text) {
    if (!isUrl(text))
        return text;
    QUrl url(text);
    if (!url.isValid() || !url.password().isEmpty() || url.path().contains(QChar::Null))
        return {};
    if (url.isLocalFile()) {
        if (!url.host().isEmpty() && url.host() != "localhost")
            return {};
        url.setHost({});
        return QDir::cleanPath(url.toLocalFile());
    }
    if (url.path().isEmpty())
        url.setPath("/");
    return url.toString(QUrl::FullyEncoded | QUrl::NormalizePathSegments | QUrl::RemovePassword);
}
inline QString title(const QString &address) {
    QUrl url(address);
    auto name = url.adjusted(QUrl::StripTrailingSlash).fileName(QUrl::FullyDecoded);
    if (!name.isEmpty())
        return name;
    return url.host().isEmpty() ? url.scheme() + ":/" : url.host();
}
inline QString child(const QString &address, const QString &name) {
    QUrl base(address);
    auto path = base.path(QUrl::FullyEncoded);
    if (!path.endsWith('/'))
        path += '/';
    base.setPath(path + QString::fromLatin1(QUrl::toPercentEncoding(name, "/")), QUrl::StrictMode);
    return base.toString(QUrl::FullyEncoded | QUrl::NormalizePathSegments);
}
inline QString parent(const QString &address) {
    QUrl url(address);
    auto path = url.adjusted(QUrl::StripTrailingSlash).path(QUrl::FullyEncoded);
    int slash = path.lastIndexOf('/');
    url.setPath(slash > 0 ? path.left(slash) : QString("/"), QUrl::StrictMode);
    return url.toString(QUrl::FullyEncoded);
}
inline void mount(QObject *context, const QUrl &url, std::function<void(QString, QString, bool)> done) {
    auto request = QDBusMessage::createMethodCall("org.kde.KIOFuse", "/org/kde/KIOFuse",
                                                  "org.kde.KIOFuse.VFS", "mountUrl");
    request << url.toString(QUrl::FullyEncoded);
    auto call =
        new QDBusPendingCallWatcher(QDBusConnection::sessionBus().asyncCall(request, 120000), context);
    const bool privateUrl = !url.password().isEmpty();
    QObject::connect(call, &QDBusPendingCallWatcher::finished, context, [call, done, privateUrl] {
        call->deleteLater();
        QDBusPendingReply<QString> reply = *call;
        if (reply.isError()) {
            const auto error = reply.error();
            bool missing =
                error.type() == QDBusError::ServiceUnknown || error.type() == QDBusError::Disconnected;
            // KIO Fuse can echo the entire requested URL in its error.
            if (privateUrl && !missing)
                return done({},
                            "KDE could not open this SMB share with its saved sign-in. "
                            "Check the bookmark in Dolphin and your access to the share.",
                            false);
            done({},
                 missing ? "KIO Fuse is unavailable. Install kio-fuse and kio-extras and check the desktop "
                           "session."
                         : "KIO could not open this location. " + error.message(),
                 missing);
            return;
        }
        const auto path = reply.value();
        if (!path.startsWith('/') || QDir::cleanPath(path) != path)
            return done({}, "KIO Fuse returned an invalid path.", false);
        done(path, {}, false);
    });
}
} // namespace Locations
