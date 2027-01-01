#pragma once

#include <QtCore>
#include <QtDBus>

// Some single-instance apps accept the document and leave their existing window
// minimized, even with a Wayland activation token. KWin's window runner can
// restore it. Never run a different runner action or guess between windows.
namespace Activation {
inline QDBusMessage runner(const QString &method) {
    return QDBusMessage::createMethodCall("org.kde.KWin", "/WindowsRunner", "org.kde.krunner1", method);
}
inline bool documentTitle(const QString &caption, const QString &name) {
    return caption == name || caption.endsWith(" — " + name) || caption.startsWith(name + " — ");
}
inline QString minimizedDocument(const QString &file) {
    const QString name = QFileInfo(file).fileName();
    auto bus = QDBusConnection::sessionBus();
    auto match = runner("Match");
    match << name;
    const auto reply = bus.call(match, QDBus::Block, 300);
    if (reply.type() != QDBusMessage::ReplyMessage ||
        (reply.signature() != "a(sssida{sv})" && reply.signature() != "a(sssuda{sv})"))
        return {};
    const auto rows = reply.arguments().first().value<QDBusArgument>();
    QString id;
    rows.beginArray();
    while (!rows.atEnd()) {
        QString action, caption;
        rows.beginStructure();
        rows >> action >> caption;
        rows.endStructure();
        // Only 0_<window UUID> means activate. Other results can be actions
        // such as close or minimize if the filename contains a command word.
        const QUuid uuid(action.mid(2));
        if (uuid.isNull() || action != "0_" + uuid.toString() || !documentTitle(caption, name))
            continue;
        if (!id.isEmpty())
            return {};
        id = action;
    }
    rows.endArray();
    if (id.isEmpty())
        return {};

    auto info = QDBusMessage::createMethodCall("org.kde.KWin", "/KWin", "org.kde.KWin", "getWindowInfo");
    info << id.mid(2);
    QDBusReply<QVariantMap> details = bus.call(info, QDBus::Block, 300);
    if (!details.isValid())
        return {};
    const auto props = details.value();
    const auto app = props.value("desktopFile").toString();
    if (!props.value("minimized").toBool() || app.isEmpty() ||
        !documentTitle(props.value("caption").toString(), name))
        return {};

    // Resolve the default only for an exact, minimized match. A browser tab
    // or a second editor with the same title must not be brought forward.
    QProcess query;
    query.start("xdg-mime", {"query", "default", QMimeDatabase().mimeTypeForFile(file).name()});
    if (!query.waitForFinished(600) || query.exitStatus() != QProcess::NormalExit || query.exitCode())
        return {};
    return QString::fromUtf8(query.readAllStandardOutput()).trimmed() == app + ".desktop" ? id : QString{};
}
} // namespace Activation
