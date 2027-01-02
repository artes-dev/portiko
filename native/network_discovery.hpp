#pragma once
#include "kde_places.hpp"

// Only browse services announced to the desktop. Leave bookmark credentials
// and filesystem mounts to explicit user actions.
namespace Network {
inline const QString location = "network:/";
struct Item {
    QString name, url, type;
};
inline bool server(const QString &address) {
    const QUrl url(address);
    return url.scheme() == "smb" && !url.host().isEmpty() && (url.path().isEmpty() || url.path() == "/");
}
inline bool loginRequired(const QString &error) {
    static const QRegularExpression denied(
        "access denied|permission denied|authentication (required|failed)|login failed|logon_failure|"
        "operation not permitted|not authorized",
        QRegularExpression::CaseInsensitiveOption);
    return denied.match(error).hasMatch();
}
inline bool unreachable(const QString &error) {
    static const QRegularExpression offline(
        "host unreachable|network is unreachable|host is unreachable|no route to host|unknown host|"
        "could not resolve|connection (timed out|refused)",
        QRegularExpression::CaseInsensitiveOption);
    return offline.match(error).hasMatch();
}
inline bool localServer(const QString &address) {
    const QUrl url(address);
    return server(address) && url.userInfo().isEmpty() && url.port(445) == 445 && !url.hasQuery() &&
           !url.hasFragment() &&
           (url.host().endsWith(".local") || (!url.host().contains('.') && !url.host().contains(':')));
}
// A local service name is only a hint. Never forward a login, share path or
// port, and require the user to confirm a single unambiguous online peer.
inline QString alternativeServer(const QString &address, const QByteArray &status) {
    if (!localServer(address) || status.size() > 4 * 1024 * 1024)
        return {};
    auto name = QUrl(address).host();
    if (name.endsWith(".local"))
        name.chop(6);
    const auto root = QJsonDocument::fromJson(status).object();
    const auto suffix = root.value("MagicDNSSuffix").toString().toLower();
    if (root.value("BackendState") != "Running" || !suffix.endsWith(".ts.net"))
        return {};
    QString match;
    const auto peers = root.value("Peer").toObject();
    for (auto it = peers.begin(); it != peers.end(); ++it) {
        const auto peer = it.value().toObject();
        if (!peer.value("Online").toBool() ||
            peer.value("HostName").toString().compare(name, Qt::CaseInsensitive))
            continue;
        auto host = peer.value("DNSName").toString().toLower();
        if (host.endsWith('.'))
            host.chop(1);
        if (!match.isEmpty() || host.section('.', 1) != suffix)
            return {};
        QUrl url;
        url.setScheme("smb");
        url.setHost(host, QUrl::StrictMode);
        url.setPath("/");
        if (!url.isValid() || url.host() != host)
            return {};
        match = url.toString(QUrl::FullyEncoded);
    }
    return match;
}
inline QString type(QString protocol) {
    if (protocol.startsWith("fuse."))
        protocol.remove(0, 5);
    if (protocol == "rclone")
        return protocol;
    if (protocol == "webdav" || protocol == "webdavs" || protocol == "davfs")
        return "WebDAV";
    if (protocol == "cifs" || protocol == "smb3")
        return "SMB";
    return protocol.toUpper();
}
inline bool validName(const QString &name) {
    return !name.isEmpty() && name.size() <= 255 && name != "." && name != ".." && !name.contains('/') &&
           !name.contains('\\') &&
           std::none_of(name.cbegin(), name.cend(), [](QChar c) { return !c.isPrint(); });
}
inline QString endpoint(const QString &protocol, const QString &host, int port, const QString &path) {
    if (!validName(host) || host.contains('@') || host.contains('%') || host.contains(':') ||
        !path.startsWith('/') || path.startsWith("//") || path.size() > 2048 || path.contains('\\') ||
        QDir::cleanPath(path) != path)
        return {};
    QUrl url;
    url.setScheme(protocol);
    url.setHost(host, QUrl::StrictMode);
    url.setPort(port);
    url.setPath(path, QUrl::DecodedMode);
    return KdePlaces::address(url.toString(QUrl::FullyEncoded));
}
inline QString serverKey(const QString &address) {
    const QUrl url(address);
    auto host = url.host().toLower();
    if (host.endsWith(".local"))
        host.chop(6);
    return host + ':' + QString::number(url.port(445));
}
inline QList<Item> announcements(const QByteArray &data) {
    struct Protocol {
        QString scheme;
        int port;
    };
    static const QMap<QByteArray, Protocol> types{
        {"_smb._tcp", {"smb", 445}},       {"_sftp-ssh._tcp", {"sftp", 22}},
        {"_webdav._tcp", {"webdav", 80}},  {"_webdavs._tcp", {"webdavs", 443}},
        {"_ftp._tcp", {"ftp", 21}},        {"_nfs._tcp", {"nfs", 2049}},
        {"_afpovertcp._tcp", {"afp", 548}}};
    QList<Item> result;
    for (const auto &line : data.split('\n')) {
        // avahi-browse -kpr emits one resolved record per interface and family.
        const auto fields = line.split(';');
        if (fields.size() < 9 || fields[0] != "=" || !types.contains(fields[4]))
            continue;
        const auto protocol = types.value(fields[4]);
        const auto host = QString::fromUtf8(fields[6]);
        const int port = fields[8].toInt();
        if (port <= 0 || port > 65535)
            continue;
        QString path = "/";
        for (const auto &value : fields.value(9).split('"'))
            if (value.startsWith("path=/")) {
                path = QString::fromUtf8(value.mid(5));
                if (path.size() > 1 && path.endsWith('/'))
                    path.chop(1);
                break;
            }
        const auto url = endpoint(protocol.scheme, host, port == protocol.port ? -1 : port, path);
        if (!url.isEmpty())
            result.append({path == "/" ? host : path.section('/', -1), url, type(protocol.scheme)});
    }
    return result;
}

// A short-lived discovery belongs to one visit. Limit concurrent KIO workers,
// cap their output and disconnect them immediately on refresh or navigation.
struct Discovery final : QObject {
    explicit Discovery(QObject *parent) : QObject(parent) {}
    QString client;
    QList<Item> items;
    QSet<QString> seen, hosts;
    QSet<QString> failed, protectedServers, offline;
    QStringList pending;
    QSet<QProcess *> workers;
    std::function<void()> changed;
    bool busy() const { return !workers.isEmpty() || !pending.isEmpty(); }
    QString reason(const QString &url) const {
        if (protectedServers.contains(url))
            return "Sign in with KDE to list this server’s shares.";
        if (offline.contains(url))
            return "The server is unreachable on this network. Open it to retry.";
        return "Could not list shares. Open the server to retry or sign in.";
    }
    void stop() {
        changed = {};
        pending.clear();
        for (auto proc : std::as_const(workers)) {
            proc->disconnect(this);
            proc->kill();
            proc->deleteLater();
        }
        workers.clear();
    }
    ~Discovery() override { stop(); }

    void add(Item item) {
        if (item.url.isEmpty() || seen.contains(item.url) || items.size() >= 2048)
            return;
        if (server(item.url)) {
            const auto key = serverKey(item.url);
            if (hosts.contains(key))
                return;
            hosts.insert(key);
            item.type = "SMB server";
            if (!client.isEmpty() && hosts.size() <= 128)
                pending.append(item.url);
        }
        seen.insert(item.url);
        items << std::move(item);
    }
    void probe(const QString &program, const QStringList &args, std::function<void(QByteArray)> receive,
               const QString &serverUrl = {}) {
        auto proc = new QProcess(this);
        workers.insert(proc);
        if (serverUrl.isEmpty())
            proc->setStandardErrorFile(QProcess::nullDevice());
        auto finish = [this, proc, receive, serverUrl](bool success) {
            if (!workers.remove(proc))
                return;
            proc->deleteLater();
            if (success)
                receive(proc->readAllStandardOutput());
            else if (!serverUrl.isEmpty()) {
                failed.insert(serverUrl);
                const auto error = QString::fromUtf8(proc->readAllStandardError());
                if (loginRequired(error))
                    protectedServers.insert(serverUrl);
                else if (unreachable(error))
                    offline.insert(serverUrl);
            }
            pump();
        };
        connect(proc, &QProcess::readyReadStandardOutput, this, [proc] {
            if (proc->bytesAvailable() > 1024 * 1024)
                proc->kill();
        });
        connect(proc, &QProcess::finished, this, [finish](int code, QProcess::ExitStatus state) {
            finish(!code && state == QProcess::NormalExit);
        });
        connect(proc, &QProcess::errorOccurred, this, [finish](auto error) {
            if (error == QProcess::FailedToStart)
                finish(false);
        });
        QTimer::singleShot(12000, proc, [proc] { proc->kill(); });
        proc->start(program, args, QIODevice::ReadOnly);
    }
    void pump() {
        while (!pending.isEmpty() && workers.size() < 4) {
            const auto address = pending.takeFirst();
            probe(
                client, {"--noninteractive", "ls", address},
                [this, address](QByteArray data) {
                    for (const auto &raw : data.split('\n')) {
                        auto name = QString::fromUtf8(raw);
                        if (validName(name) && !name.endsWith('$'))
                            add({name, Locations::child(address, name), "SMB share"});
                    }
                },
                address);
        }
        if (changed)
            changed();
    }
    void start(QString kio) {
        client = kio;
        const auto avahi = QStandardPaths::findExecutable("avahi-browse");
        if (!avahi.isEmpty())
            probe(avahi, {"-artpk"}, [this](QByteArray data) {
                for (const auto &item : announcements(data))
                    add(item);
            });
        if (!client.isEmpty())
            probe(client, {"--noninteractive", "ls", "smb:/"}, [this](QByteArray data) {
                for (const auto &raw : data.split('\n')) {
                    const auto host = QString::fromUtf8(raw).trimmed();
                    add({host, endpoint("smb", host, -1, "/"), "SMB server"});
                }
            });
        pump();
    }
};
} // namespace Network
