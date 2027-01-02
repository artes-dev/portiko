#pragma once

// Runs on the private KIO Fuse bus. Only the fixtures below advertise or list
// services. No real network queries or system mounts occur during this test.
static void testNetwork(Window &w, StorageService &service, const QString &base, const QString &saved) {
    QTemporaryDir scripts;
    expect(scripts.isValid(), "Missing network test directory");
    const auto originalPath = qgetenv("PATH");
    const auto restore = qScopeGuard([&] { qputenv("PATH", originalPath); });
    auto install = [&](QString name, QByteArray content) {
        QFile file(scripts.filePath(name));
        expect(file.open(QFile::WriteOnly) && file.write(content) == content.size() &&
                   file.setPermissions(QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner),
               "Missing network service fixture");
    };
    install("kioclient", R"(#!/bin/sh
if test "$1 $2 $3" = "--interactive stat smb://login.local/subfolder"; then
    printf 'FILE_TYPE 0040000\n'
    exit 0
fi
case "$1 $2 $3" in
    "--interactive ls smb://login.local/"|"--interactive ls smb://files-1.example.ts.net/")
        echo subfolder; exit 0 ;;
    "--noninteractive ls smb://login.local/") echo 'Access denied' >&2; exit 1 ;;
    "--noninteractive ls smb://files.local/") echo 'Host unreachable.' >&2; exit 1 ;;
    "--interactive ls smb://cancel.invalid/") exit 1 ;;
esac
if test "$1 $2 $3" = "--interactive ls smb://closed.invalid/"; then
    printf '%s\n' . .. subfolder 'IPC$'
    exit 0
fi
test "$1 $2" = "--noninteractive ls" || exit 1
case "$3" in
    smb:/) printf '%s\n' . .. NAS nas closed.invalid login.local 'bad/host' 'user:pass@server' ;;
    smb://nas/|smb://nas.local/) printf '%s\n' . .. 'subfolder' 'Music #1%' 'subfolder' 'IPC$' 'a/b' ;;
    *) exit 1 ;;
esac
)");
    install("tailscale", R"(#!/bin/sh
test "$1 $2" = "status --json" || exit 1
echo '{"BackendState":"Running","MagicDNSSuffix":"example.ts.net","Peer":{"a":{"Online":true,"HostName":"Files","DNSName":"files-1.example.ts.net."}}}'
)");
    install("avahi-browse", R"(#!/bin/sh
cat <<'DATA'
=;eth0;IPv4;nas;_smb._tcp;local;nas.local;192.0.2.1;445;
=;eth0;IPv4;server;_sftp-ssh._tcp;local;demo.local;192.0.2.2;2222;
=;eth0;IPv6;server;_sftp-ssh._tcp;local;demo.local;2001:db8::1;2222;
=;eth0;IPv4;server;_webdavs._tcp;local;dav.local;192.0.2.3;443;"path=/A #1/"
=;eth0;IPv4;denied;_sftp-ssh._tcp;local;denied.invalid;192.0.2.4;22;
=;eth0;IPv4;invalid;_ftp._tcp;local;bad@server;192.0.2.5;21;
=;eth0;IPv4;web;_http._tcp;local;server.local;192.0.2.6;80;
DATA
)");
    qputenv("PATH", scripts.path().toUtf8() + ":" + originalPath);
    auto buttonFor = [&](const QString &url) -> QPushButton * {
        for (int i = 0; i < w.places->count(); ++i) {
            auto b = qobject_cast<QPushButton *>(w.places->itemAt(i)->widget());
            if (b && b->property("folder") == url &&
                b->property("placeId").toString().startsWith("Remote/"))
                return b;
        }
        return nullptr;
    };
    auto complete = [&] {
        expect(QTest::qWaitFor([&] {
                   return w.showingNetwork() && w.network && w.network->discovery &&
                          !w.network->discovery->busy();
               }),
               "Network discovery did not finish");
    };
    auto find = [&](const QString &name) -> QTreeWidgetItem * {
        const auto matches = w.network->tree->findItems(name, Qt::MatchRecursive | Qt::MatchExactly);
        return matches.size() == 1 ? matches.first() : nullptr;
    };
    const auto previous = service.lastUrl;
    auto network = buttonFor(Network::location);
    expect(network && network->accessibleName() == "Network", "Network must appear under Remote");
    w.view(true);
    network->click();
    complete();
    auto page = w.network;
    const auto &seen = page->discovery->seen;
    expect(w.active() == page->tree && !w.scanner && !w.connecting && w.readOnlyLocation() &&
               !w.newButton->isEnabled() && service.lastUrl == previous,
           "Network listing mounted a resource or was writable");
    expect(seen.size() == 8 && page->discovery->hosts.size() == 3 &&
               page->discovery->failed.contains("smb://closed.invalid/") && find("closed.invalid") &&
               find("closed.invalid")->toolTip(0).contains("retry") &&
               seen.contains("webdavs://dav.local/A%20%231") && seen.contains("sftp://demo.local:2222/") &&
               find("Music #1%") &&
               find("Music #1%")->data(0, Qt::UserRole).toString().endsWith("Music%20%231%25") &&
               !find("IPC$") && find("Restored") && find("Restored")->text(2) == saved,
           "Discovery lost, duplicated or mis-encoded a share, or showed a hidden service");
    expect(find("login.local"), "Protected server missing");
    page->tree->setCurrentItem(find("login.local"));
    expect(page->open->text() == "Sign In…" && !page->mount->isEnabled(),
           "Authentication failure was treated as a disconnected server");
    w.filter->setText("SUBFOLDER");
    auto item = find("subfolder");
    expect(item, "Filter hid the requested share");
    page->tree->setCurrentItem(item);
    const auto url = item->text(2);
    expect(page->mount->isEnabled() && page->open->isEnabled(), "Missing share actions");
    page->mount->click();
    expect(QTest::qWaitFor([&] { return w.sessionShares.contains(url) && buttonFor(url); }) &&
               service.lastUrl == url && w.mountPath(url) == base + "/subfolder" && w.showingNetwork(),
           "Mount did not create a session entry, or navigated away");
    page->mount->click();
    expect(QApplication::clipboard()->text() == base + "/subfolder", "Cannot copy the local mount path");
    page->open->click();
    loaded(w);
    expect(QTest::qWaitFor([&] { return !w.connecting && !w.scanner; }) && w.currentFolder() == url &&
               w.path == base + "/subfolder" && w.active() == w.grid,
           "Browse did not open the mounted share or restore the grid");
    w.travel(-1);
    complete();
    expect(find("denied.invalid"), "Missing protected share");
    page->tree->setCurrentItem(find("denied.invalid"));
    QString failure;
    QTimer close;
    QObject::connect(&close, &QTimer::timeout, [&] {
        if (auto box = qobject_cast<QMessageBox *>(QApplication::activeModalWidget())) {
            failure = box->text();
            box->accept();
        }
    });
    close.start(10);
    page->mount->click();
    expect(QTest::qWaitFor([&] { return failure.contains("Access denied") && w.mounting.isEmpty(); }),
           "Missing mount error");
    failure.clear();
    page->tree->setCurrentItem(find("Music #1%"));
    page->mount->click();
    expect(
        QTest::qWaitFor([&] { return failure.contains("could not be opened") && w.mounting.isEmpty(); }) &&
            w.sessionShares.size() == 1,
        "A missing FUSE path was reported as a successful mount");
    close.stop();
    expect(w.showingNetwork() && !buttonFor("sftp://denied.invalid/"), "Failed mount added a remote");
    const auto lastMount = service.lastUrl;
    page->tree->setCurrentItem(find("closed.invalid"));
    expect(!page->mount->isEnabled(), "Offered to mount a server root");
    page->open->click();
    loaded(w);
    expect(w.currentFolder() == "smb://closed.invalid/" && w.path.isEmpty() && w.pasteTarget().isEmpty() &&
               w.selectNames({"subfolder"}) && service.lastUrl == lastMount,
           "Interactive server listing attempted to mount a server root");
    w.open(w.active()->selectionModel()->selectedRows().first());
    expect(QTest::qWaitFor([&] { return !w.connecting && !w.scanner; }) &&
               service.lastUrl == "smb://closed.invalid/subfolder" && w.path == base + "/subfolder",
           "Opening a share did not navigate from the server to its filesystem");
    w.navigate("smb://login.local/");
    loaded(w);
    expect(w.selectNames({"subfolder"}), "Access denial did not request KDE authentication");
    w.open(w.active()->selectionModel()->selectedRows().first());
    expect(QTest::qWaitFor([&] { return !w.connecting && !w.scanner; }) && service.protectedMounts == 2 &&
               w.path == base + "/subfolder",
           "KDE sign-in did not retry the protected share");
    w.navigate("smb://cancel.invalid/");
    loaded(w);
    expect(w.notice->toolTip().contains("cancelled") && w.files.rows.isEmpty() && w.readOnlyLocation(),
           "Cancelling sign-in kept rows from an earlier location or retried a login");
    const QString offline = "smb://files.local/";
    const QByteArray peers = R"({"BackendState":"Running","MagicDNSSuffix":"example.ts.net",
       "Peer":{"a":{"Online":true,"HostName":"Files","DNSName":"files-1.example.ts.net."},
               "b":{"Online":true,"HostName":"Files","DNSName":"files-2.example.ts.net."}}})";
    expect(Network::alternativeServer(offline, peers).isEmpty() &&
               !Network::localServer("smb://user@files.local/") &&
               !Network::localServer("smb://files.local:5445/") &&
               !Network::localServer("smb://files.local/share"),
           "Ambiguous or scoped SMB address offered another host");
    for (bool accept : {false, true}) {
        bool asked = false;
        QTimer respond;
        QObject::connect(&respond, &QTimer::timeout, [&] {
            auto box = qobject_cast<QMessageBox *>(QApplication::activeModalWidget());
            if (!box)
                return;
            expect(box->informativeText().contains("smb://files-1.example.ts.net/") &&
                       box->defaultButton() == box->button(QMessageBox::Cancel),
                   "Alternate host was not explained or required no confirmation");
            asked = true;
            for (auto button : box->buttons())
                if (accept ? box->buttonRole(button) == QMessageBox::AcceptRole
                           : button == box->button(QMessageBox::Cancel)) {
                    button->click();
                    return;
                }
            qFatal("Missing server choice");
        });
        respond.start(10);
        w.navigate(offline);
        loaded(w);
        expect(asked && (accept ? w.currentFolder() == "smb://files-1.example.ts.net/" &&
                                      w.selectNames({"subfolder"})
                                : w.currentFolder() == offline && w.files.rows.isEmpty()),
               "Unreachable SMB server ignored the alternate host choice");
    }
    w.navigate(Network::location);
    w.load(true);
    w.navigate(RecentTree::location);
    expect(w.active() == w.recent && !page->discovery, "Leaving Network kept discovery active");
    w.navigate(base);
    loaded(w);
    expect(w.active() == w.grid && w.path == base, "Special views lost the original folder mode");
    puts("Network discovery, mount, browse, KDE sign-in, alternate server and cancellation passed");
}
