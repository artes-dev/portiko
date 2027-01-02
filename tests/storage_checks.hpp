// This process uses dbus-run-session with a private bus for BOTH connections.
// It never mounts a real volume or opens a file in a real application.
struct RunnerMatch {
    QString action, caption;
};
static QDBusArgument &operator<<(QDBusArgument &arg, const RunnerMatch &match) {
    arg.beginStructure();
    arg << match.action << match.caption << QString() << 30 << 0.7 << QVariantMap{};
    arg.endStructure();
    return arg;
}
static const QDBusArgument &operator>>(const QDBusArgument &arg, RunnerMatch &match) {
    arg.beginStructure();
    arg >> match.action >> match.caption;
    arg.endStructure();
    return arg;
}

struct StorageService : QDBusVirtualObject {
    QList<RunnerMatch> matches;
    QVariantMap windowInfo;
    QString root, uuid = "test-uuid", lastUrl, chooserFile;
    QString diskLabel = "Test disk";
    int mounts = 0, protectedMounts = 0;
    bool inserted = false;
    const QString block = Devices::objectRoot + "/block_devices/pk_test";
    QString introspect(const QString &) const override { return {}; }
    bool handleMessage(const QDBusMessage &m, const QDBusConnection &bus) override {
        if (m.interface() == "org.kde.krunner1" && m.member() == "Match") {
            expect(m.arguments().first() == "--json", "Window search changed the literal filename");
            return bus.send(m.createReply(QVariant::fromValue(matches)));
        }
        if (m.member() == "getWindowInfo") {
            expect(m.arguments().first() == matches.first().action.mid(2), "Wrong window UUID");
            return bus.send(m.createReply(QVariant::fromValue(windowInfo)));
        }
        if (m.path() == "/org/freedesktop/portal/desktop") {
            if (m.interface() == "org.freedesktop.DBus.Properties" && m.member() == "Get" &&
                m.arguments() == QVariantList{"org.freedesktop.portal.OpenURI", "version"})
                return bus.send(m.createReply(QVariant::fromValue(QDBusVariant(3u))));
            if (m.interface() != "org.freedesktop.portal.OpenURI")
                return false;
            expect(m.member() == "OpenFile" && m.signature() == "sha{sv}", "Wrong portal method");
            const auto fd = m.arguments().at(1).value<QDBusUnixFileDescriptor>();
            const auto options = qdbus_cast<QVariantMap>(m.arguments().at(2));
            expect(fd.isValid() && options.value("ask").toBool(),
                   "Open With must request a chooser even if the file has a default application");
            chooserFile = QFileInfo(QString("/proc/self/fd/%1").arg(fd.fileDescriptor())).symLinkTarget();
            return bus.send(m.createReply(QVariant::fromValue(QDBusObjectPath("/test/request"))));
        }
        if (m.member() == "mountUrl") {
            const auto url = QUrl(m.arguments().first().toString());
            lastUrl = url.toString(QUrl::FullyEncoded | QUrl::RemovePassword);
            if (url.host() == "server.invalid" && url.scheme() == "smb") {
                expect(url.password() == "secret@100%", "Missing saved SMB sign-in in KIO request");
                if (url.path().endsWith("/denied"))
                    return bus.send(m.createErrorReply("org.kde.KIOFuse.VFS.Error.CannotMount",
                                                       "Mount failed: " + url.toString()));
            } else {
                expect(url.password().isEmpty(), "Unexpected credentials in KIO request");
            }
            if (url.host() == "denied.invalid")
                return bus.send(
                    m.createErrorReply("org.kde.KIOFuse.VFS.Error.CannotMount", "Access denied"));
            if (url.host() == "login.local" && ++protectedMounts == 1)
                return bus.send(
                    m.createErrorReply("org.kde.KIOFuse.VFS.Error.CannotMount", "Permission denied"));
            auto dest = QDir::cleanPath(root + url.path());
            if (url.host() == "slow.invalid") {
                QTimer::singleShot(80, this, [bus, m, dest] { bus.send(m.createReply(dest)); });
                return true;
            }
            return bus.send(m.createReply(dest));
        }
        if (m.member() == "GetManagedObjects") {
            Devices::Objects objects;
            if (inserted) {
                QVariantMap info{{"Device", QByteArray("/dev/pk_test").append('\0')},
                                 {"IdLabel", diskLabel},
                                 {"Size", 1048576},
                                 {"HintSystem", true},
                                 {"IdUUID", uuid},
                                 {"IdType", "ext4"},
                                 {"IdUsage", "filesystem"}};
                QList<QByteArray> points;
                if (mounts)
                    points.append(root.toUtf8());
                auto &interfaces = objects[QDBusObjectPath(block)];
                interfaces[Devices::blockDevice] = info;
                interfaces[Devices::filesystem] = {{"MountPoints", QVariant::fromValue(points)}};
                auto ignored = interfaces;
                ignored[Devices::blockDevice]["Device"] = QByteArray("/dev/pk_test2");
                ignored[Devices::blockDevice]["HintIgnore"] = true;
                objects[QDBusObjectPath(block + "2")] = ignored;
            }
            return bus.send(m.createReply(QVariant::fromValue(objects)));
        }
        if (m.member() == "Mount") {
            expect(m.path() == block && m.signature() == "a{sv}" && m.interface() == Devices::filesystem,
                   "Wrong UDisks mount arguments");
            ++mounts;
            return bus.send(m.createReply(root));
        }
        return false;
    }
};
static void testActivation(StorageService &service, const QString &base) {
    QFile file(base + "/--json");
    expect(file.open(QIODevice::WriteOnly), "Cannot create empty --json fixture");
    file.close();
    QFile mime(base + "/xdg-mime");
    expect(mime.open(QIODevice::WriteOnly), "Cannot simulate the desktop association");
    mime.write("#!/bin/sh\necho test.editor.desktop\n");
    mime.close();
    expect(mime.setPermissions(QFile::ReadOwner | QFile::ExeOwner), "Cannot set helper permissions");
    const auto path = qgetenv("PATH");
    qputenv("PATH", base.toUtf8() + ":" + path);
    auto candidate = [&] {
        auto lookup = QtConcurrent::run(Activation::minimizedDocument, file.fileName());
        expect(QTest::qWaitFor([&] { return lookup.isFinished(); }, 2000), "Window lookup timed out");
        return lookup.result();
    };
    const auto id = QUuid::createUuid().toString();
    const QString caption = "Project — --json";
    service.matches = {{"0_" + id, caption}};
    service.windowInfo = {{"minimized", true}, {"desktopFile", "test.editor"}, {"caption", caption}};
    expect(candidate() == "0_" + id, "Could not identify the minimized editor for --json");
    service.windowInfo["minimized"] = false;
    expect(candidate().isEmpty(), "Visible window should be left alone");
    service.windowInfo["minimized"] = true;
    service.windowInfo["desktopFile"] = "other.editor";
    expect(candidate().isEmpty(), "Wrong application matched the filename");
    service.windowInfo["desktopFile"] = "test.editor";
    service.matches.append({"0_" + QUuid::createUuid().toString(), caption});
    expect(candidate().isEmpty(), "Ambiguous window match");
    service.matches = {{"2_" + id, caption}};
    expect(candidate().isEmpty(), "Non-activation action accepted");
    service.matches = {{"0_" + id, caption + ".bak"}};
    expect(candidate().isEmpty(), "Partial filename matched");
    qputenv("PATH", path);
    puts("Minimized document activation and ambiguous window safeguards passed");
}

#include "network_checks.hpp"
static void testStorage(const QString &base) {
    expect(!qgetenv("DBUS_SESSION_BUS_ADDRESS").isEmpty() &&
               qgetenv("DBUS_SYSTEM_BUS_ADDRESS") == qgetenv("DBUS_SESSION_BUS_ADDRESS"),
           "Storage tests require a private bus");
    StorageService service;
    service.root = base;
    qDBusRegisterMetaType<RunnerMatch>();
    qDBusRegisterMetaType<QList<RunnerMatch>>();
    qDBusRegisterMetaType<Devices::Interfaces>();
    qDBusRegisterMetaType<Devices::Objects>();
    qDBusRegisterMetaType<QList<QByteArray>>();
    auto bus = QDBusConnection::connectToBus(QDBusConnection::SessionBus, "fixture");
    expect(bus.registerVirtualObject("/", &service, QDBusConnection::SubPath) &&
               bus.registerService("org.kde.KIOFuse") && bus.registerService(Devices::service) &&
               bus.registerService("org.freedesktop.portal.Desktop") && bus.registerService("org.kde.KWin"),
           "Cannot start simulated desktop services");
    const QString url = "sftp://user@demo.invalid/";
    expect(Locations::normalize("sftp://user:secret@demo.invalid/").isEmpty() &&
               Locations::normalize("file:///tmp/a%20b") == "/tmp/a b" &&
               Locations::child(url, "file #1%") == url + "file%20%231%25" && Locations::parent(url) == url,
           "URL validation or encoding failed");
    const QString placesPath = QDir(qEnvironmentVariable("XDG_DATA_HOME")).filePath("user-places.xbel");
    const QString shareUrl = "smb://user@server.invalid:5445/subfolder";
    auto savePlaces = [&](QString title) {
        const auto xbel = QString(R"(<?xml version="1.0"?>
<!DOCTYPE xbel>
<xbel>
    <bookmark href="smb://user:secret%40100%25@server.invalid:5445/subfolder"><title>%2</title></bookmark>
    <bookmark href="%1/"><title>Duplicate</title></bookmark>
    <bookmark href="smb://host/hidden"><info><metadata owner="http://www.kde.org">
        <IsHidden>true</IsHidden></metadata></info></bookmark>
    <bookmark href="sftp://host/private"><info><metadata owner="http://www.kde.org">
        <OnlyInApp>other-app</OnlyInApp></metadata></info></bookmark>
    <bookmark href="file:///tmp"/>
    <bookmark href="remote:/"/>
    <bookmark href="trash:/"/>
    <bookmark href="https://host/document"/>
</xbel>)")
                              .arg(shareUrl, title)
                              .toUtf8();
        QSaveFile file(placesPath);
        expect(file.open(QIODevice::WriteOnly) && file.write(xbel) == xbel.size() && file.commit(),
               "Cannot save KDE Places fixture");
    };
    savePlaces("Windows");
    expect(KdePlaces::mountUrl(shareUrl + "/child").password() == "secret@100%",
           "Child folder did not inherit the share's sign-in");
    for (const auto &other : QStringList{shareUrl + "2", shareUrl + "/../different",
                                          "smb://user@server.invalid:5446/subfolder",
                                          "smb://other@server.invalid:5445/subfolder",
                                          "smb://user@other.invalid:5445/subfolder",
                                          "sftp://user@server.invalid:5445/subfolder"})
        expect(KdePlaces::mountUrl(other).password().isEmpty(), "SMB sign-in escaped its bookmark");
    Window w(url);
    w.show();
    auto ready = [&] {
        expect(QTest::qWaitFor([&] { return !w.connecting && !w.scanner && !w.gitStatus && !w.mutation; }, 3500),
               "Remote navigation never finished");
    };
    ready();
    expect(w.path == base && w.location->text() == url && w.sorted.rowCount() == 3,
           "KIO startup did not scan the mounted folder");
    expect(w.thumbnails->network && folderCache().preview(url) && !folderCache().lookup(url),
           "KIO listing entered the local cache or skipped the remote preview");
    Mounts::Table mounts;
    mounts.parse("1 2 0:1 / / rw - ext4 root rw\n"
                 "2 3 0:2 / /mnt/a\\040b rw - fuse.sshfs sshfs rw\n"
                 "3 4 0:3 / /mnt/a\\040b/local rw - ext4 disk rw\n"
                 "4 5 0:4 / /mnt/cloud rw - fuse.rclone cloud rw\n"
                 "5 6 0:5 / /mnt/share rw - cifs share rw\n"
                 "6 1 0:6 / /run/kio rw - fuse.kio-fuse kio-fuse rw\n");
    expect(mounts.lookup("/mnt/share").portableCopy && mounts.lookup("/run/kio/smb/host/C$").portableCopy &&
               !mounts.lookup("/mnt/share2").portableCopy && !mounts.lookup("/mnt/cloud").portableCopy,
           "Wrong destination metadata policy");
    expect(mounts.slow("/mnt/a b/images") && !mounts.slow("/mnt/a b/local") &&
               mounts.slow("/mnt/cloud") && mounts.slow("/mnt/share") && !mounts.slow("/mnt/share2"),
           "Wrong mount classification");
    w.favorite();
    expect(w.pinned().contains(url) && !w.pinned().contains(base), "Saved temporary FUSE path");
    w.copyLocation({"file #1%"});
    expect(QApplication::clipboard()->text() == url + "file%20%231%25", "Copied local proxy path");
    w.open(w.sorted.index(0, 0));
    ready();
    expect(w.path == base + "/subfolder" && w.currentFolder() == url + "subfolder", "KIO child URL lost");
    QFile added(base + "/added");
    expect(added.open(QIODevice::WriteOnly), "Cannot simulate remote change");
    added.close();
    w.up();
    ready();
    expect(w.currentFolder() == url && w.sorted.rowCount() == 4 &&
               folderCache().preview(url)->rows.size() == 5, "KIO revisit did not revalidate");
    expect(added.remove(), "Cannot remove remote change");
    w.travel(-1);
    ready();
    expect(w.currentFolder() == url + "subfolder", "KIO Back failed");
    w.navigate("sftp://u:secret@demo.invalid/");
    expect(!w.currentFolder().contains("secret") && !service.lastUrl.contains("secret"),
           "Password retained in a URL");
    w.navigate("sftp://slow.invalid/");
    w.navigate(QUrl::fromLocalFile(base + "/subfolder").toString());
    ready();
    QTest::qWait(120);
    expect(w.remote.isEmpty() && w.path.endsWith("/subfolder"), "Stale mount reply replaced local folder");
    w.navigate("sftp://denied.invalid/");
    ready();
    expect(w.path.isEmpty() && w.files.rows.isEmpty() && w.notice->text().contains("Access denied"),
           "Failed connection left an active folder");
    w.navigate("trash:/");
    ready();
    expect(w.readOnlyLocation() && w.pasteTarget().isEmpty() && w.sorted.rowCount() == 3,
           "KDE Trash unavailable or writable");
    w.perform("mkdir", {}, "unwanted");
    expect(!w.mutation && !QFileInfo::exists(base + "/unwanted"), "Trash accepted a write");
    w.navigate(base + "/subfolder");
    ready();
    expect(QTest::qWaitFor([&] { return w.driveRequest > 0; }, 2000), "No drive discovery");
    auto shareButton = [&](QString section, QString name) -> QPushButton * {
        QPushButton *found = nullptr;
        for (int i = 0; i < w.places->count(); ++i) {
            auto b = qobject_cast<QPushButton *>(w.places->itemAt(i)->widget());
            if (!b || b->property("folder").toString() != shareUrl)
                continue;
            expect(!found, "Duplicate KDE share in sidebar");
            found = b;
        }
        return found && found->property("placeId").toString().startsWith(section + "/") &&
                       found->property("placeName") == name
                   ? found
                   : nullptr;
    };
    auto windows = shareButton("Remote", "Windows");
    expect(w.networkPlaces.size() == 1 && windows && windows->accessibleName() == "Windows" &&
               windows->accessibleDescription() == shareUrl && windows->toolTip() == shareUrl &&
               !windows->property("placeId").toString().contains("secret"),
           "KDE network places missing, unfiltered or retaining credentials at startup");
    w.navigate(shareUrl + "/denied");
    ready();
    expect(w.path.isEmpty() && w.notice->toolTip().contains("saved sign-in") &&
               !w.notice->toolTip().contains("secret") && !w.currentFolder().contains("secret"),
           "Failed SMB connection exposed the saved password or left a writable location");
    const auto previousUrl = service.lastUrl;
    savePlaces("Work &amp; home");
    expect(QTest::qWaitFor([&] { return shareButton("Remote", "Work & home"); }, 2000),
           "Did not follow KDE bookmark replacement");
    savePlaces("Windows");
    expect(QTest::qWaitFor([&] { return shareButton("Remote", "Windows"); }, 2000) &&
               service.lastUrl == previousUrl,
           "Replaced KDE bookmark stopped updating or mounted eagerly");
    QTemporaryDir downloads;
    expect(downloads.isValid(), "Could not create Downloads fixture");
    const QString first = "report #1%.txt", second = "report #2%.txt";
    for (const auto &name : {first, second}) {
        QFile source(downloads.filePath(name));
        expect(source.open(QIODevice::WriteOnly) && source.write(name.toUtf8()) == name.size(),
               "Could not create paste fixture");
    }
    auto copied = [&](const QString &name) {
        QFile result(base + "/subfolder/" + name);
        return result.open(QIODevice::ReadOnly) && result.readAll() == name.toUtf8() &&
               QFile::exists(downloads.filePath(name));
    };
    w.navigate(downloads.path());
    ready();
    expect(w.selectNames({first}), "Cannot select copy fixture");
    QTest::keyClick(w.active(), Qt::Key_C, Qt::ControlModifier);
    auto row = shareButton("Remote", "Windows");
    QTimer::singleShot(0, [] {
        auto popup = qobject_cast<QMenu *>(QApplication::activePopupWidget());
        expect(popup, "Missing Windows drive context menu");
        for (auto action : popup->actions()) {
            if (action->text() == "Paste into Folder") {
                expect(action->isEnabled(), "Paste into Folder disabled on an SMB bookmark");
                popup->close();
                action->trigger();
                return;
            }
        }
        qFatal("Missing Paste into Folder on an SMB bookmark");
    });
    const auto point = row->rect().center();
    QContextMenuEvent context(QContextMenuEvent::Mouse, point, row->mapToGlobal(point));
    QApplication::sendEvent(row, &context);
    ready();
    expect(w.path == downloads.path() && copied(first), "Sidebar paste changed folders or lost the copy");
    expect(w.selectNames({second}), "Cannot select second copy fixture");
    QTest::keyClick(w.active(), Qt::Key_C, Qt::ControlModifier);
    shareButton("Remote", "Windows")->click();
    ready();
    expect(service.lastUrl == shareUrl && w.currentFolder() == shareUrl && w.path == base + "/subfolder",
           "Clicking a KDE network place did not open the SMB location via KIO");
    QTest::keyClick(w.active(), Qt::Key_V, Qt::ControlModifier);
    ready();
    expect(copied(second) && w.selection() == QStringList{second}, "SMB Ctrl+V did not copy and reveal");
    QMenu fileMenu;
    w.fileContext(fileMenu, w.selection());
    const auto entries = fileMenu.actions();
    expect(std::any_of(entries.begin(), entries.end(), [](auto action) {
        return action->text().startsWith("Paste Here") && action->isEnabled();
    }), "Right-clicking a file hid Paste Here");
    puts("Paste to a network sidebar entry and Ctrl+V in an open SMB folder passed");
    w.favorite();
    expect(shareButton("Pinned", "Windows") && w.pinned().contains(shareUrl) &&
               !w.pinned().join(' ').contains("secret"),
           "Pinning a KDE share lost its name or saved a password");
    w.copyLocation({});
    expect(QApplication::clipboard()->text() == shareUrl, "Copied SMB address contained a password");
    w.favorite();
    expect(shareButton("Remote", "Windows"), "Unpinning a KDE share lost the drive");
    w.navigate(QUrl::fromLocalFile(base + "/subfolder").toString());
    ready();
    expect(QFile::remove(placesPath) && QTest::qWaitFor([&] { return w.networkPlaces.isEmpty(); }, 2000),
           "Deleted KDE network places still present");
    expect(KdePlaces::mountUrl(shareUrl).password().isEmpty(), "Removed bookmark still supplies a password");
    savePlaces("Restored");
    expect(QTest::qWaitFor([&] { return shareButton("Remote", "Restored"); }, 2000),
           "Did not pick up newly created KDE places file");
    puts("KDE share discovery, live updates, pinning and on-demand SMB navigation passed");
    testNetwork(w, service, base, shareUrl);
    service.inserted = true;
    auto signal = QDBusMessage::createSignal(Devices::objectRoot, Devices::manager, "InterfacesAdded");
    signal << QDBusObjectPath(service.block) << QVariant::fromValue(Devices::Interfaces{});
    bus.send(signal);
    expect(QTest::qWaitFor([&] { return w.detection.mountable.size() == 1; }, 3000),
           "Drive hotplug failed");
    auto volume = w.detection.mountable.first();
    service.uuid = "replacement";
    bool rejected = false;
    Devices::mount(&w, volume,
                   [&](QString mount, QString err) { rejected = mount.isEmpty() && !err.isEmpty(); });
    expect(QTest::qWaitFor([&] { return rejected; }) && !service.mounts, "Mounted a swapped drive");
    service.uuid = volume.uuid;
    QPushButton *drive = nullptr;
    for (int i = 0; i < w.places->count(); ++i) {
        auto b = qobject_cast<QPushButton *>(w.places->itemAt(i)->widget());
        if (b && b->property("placeName").toString().startsWith("Test disk"))
            drive = b;
    }
    expect(drive, "Unmounted drive missing from sidebar");
    auto meter = meterAfter(w, drive);
    expect(meter && meter->summary == QLocale().formattedDataSize(1048576, 1) + " · Unmounted" &&
               !service.mounts, "Unmounted drive should show its size without mounting");
    drive->click();
    expect(QTest::qWaitFor([&] { return w.path == base && !w.mutation && w.detection.mountable.isEmpty(); },
                           3000) &&
               service.mounts == 1,
           "Mount did not open the selected device or refresh the sidebar");
    ready();
    expect(w.detection.labels.value("/dev/pk_test") == service.diskLabel &&
               w.detection.ignored.contains("/dev/pk_test2"),
           "UDisks dropped the label of a mounted system disk or an ignored device");
    // A filesystem rename can update only Block.IdLabel, without changing the mount table.
    service.diskLabel = "Local projects";
    auto change =
        QDBusMessage::createSignal(service.block, "org.freedesktop.DBus.Properties", "PropertiesChanged");
    change << Devices::blockDevice << QVariantMap{{"IdLabel", service.diskLabel}} << QStringList{};
    expect(bus.send(change) &&
               QTest::qWaitFor(
                   [&] { return w.detection.labels.value("/dev/pk_test") == service.diskLabel; }, 3000),
           "Mounted disk name did not update on a UDisks label change");
    const auto disks = Window::driveEntries("1 1 0:1 / / rw - ext4 /dev/system rw\n"
                                            "2 1 8:1 / /data rw - ext4 /dev/pk_test rw\n"
                                            "3 1 8:2 / /media/hidden rw - ext4 /dev/pk_test2 rw\n",
                                            w.detection);
    expect(disks.size() == 2 && disks[1].name == service.diskLabel && disks[1].folder == "/data" &&
               !disks[1].offline && service.mounts == 1,
           "Mounted label lost, ignored device exposed or mounted drive offered for mounting again");
    const QString name = "open #1%.txt";
    QFile file(QDir(base).filePath(name));
    expect(file.open(QIODevice::WriteOnly), "Cannot create application chooser fixture");
    file.close();
    w.load(true);
    ready();
    expect(w.selectNames({name}), "Cannot select application chooser fixture");
    QMenu menu;
    w.fileContext(menu, w.selection());
    auto actions = menu.actions();
    auto chooser = std::find_if(actions.begin(), actions.end(),
                                [](auto action) { return action->text() == "Open With…"; });
    expect(chooser != actions.end(), "Missing Open With context action");
    (*chooser)->trigger();
    expect(QTest::qWaitFor([&] { return service.chooserFile == file.fileName(); }, 2500),
           "Open With did not send the selected file to the desktop chooser");
    w.reload.start();
    w.close();
    expect(!w.reload.isActive() && w.watcher.directories().isEmpty(),
           "Closed window can still schedule a directory scan");
    const auto closedGeneration = w.generation;
    testActivation(service, base);
    expect(w.generation == closedGeneration && !w.scanner, "Directory change restarted a closed window");
    puts("Native Open With chooser passed");
    puts("KIO URL navigation, stale replies, read-only Trash, hotplug and UDisks mounting passed");
}
