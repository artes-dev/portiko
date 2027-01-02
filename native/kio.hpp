// Window methods for KDE URLs and read-only virtual folders.
QString currentFolder() const {
    return remote.isEmpty() ? path : remote;
}
bool readOnlyLocation() const {
    return path.isEmpty() || remote.startsWith("trash:");
}
bool requireFolder() {
    if (!readOnlyLocation())
        return true;
    say(connecting ? "Wait for the connection to finish" : "This location is read-only");
    return false;
}
void connectToServer() {
    bool ok = false;
    auto url = QInputDialog::getText(this, "Connect to Server",
                                     "KIO location, for example sftp://user@host/ or smb://server/share",
                                     QLineEdit::Normal, {}, &ok)
                   .trimmed();
    if (!ok)
        return;
    if (Locations::isUrl(url))
        navigate(url);
    else
        say("Enter a complete URL including the protocol");
}
QString publicLocation(const QString &local) const {
    if (!remote.isEmpty() && !path.isEmpty()) {
        if (local == path)
            return remote;
        if (local.startsWith(path + "/"))
            return Locations::child(remote, local.mid(path.size() + 1));
    }
    return local;
}

// Some workers (notably archive URLs) cannot present their root through FUSE.
// These listings have no filesystem path. Resolve type on activation
// instead of starting one stat job per item in a network directory.
static QString kioClient() {
    for (auto name : {"kioclient", "kioclient6", "kioclient5"}) {
        auto exe = QStandardPaths::findExecutable(name);
        if (!exe.isEmpty())
            return exe;
    }
    return {};
}
// KIO Fuse may run a worker without a UI delegate. When that worker denies
// access, let KDE handle the credentials, then try the original request once.
// Never put a password from a bookmark on a process command line.
void mountLocation(const QString &address, std::function<void(QString, QString, bool)> done,
                   bool navigation = false) {
    const auto url = KdePlaces::mountUrl(address);
    Locations::mount(this, url, [this, url, navigation, gen = generation, done](QString path, QString error,
                                                                                bool unavailable) {
        if (navigation && gen != generation)
            return;
        if (!path.isEmpty() || unavailable || url.scheme() != "smb" || !url.password().isEmpty() ||
            !Network::loginRequired(error) || kioClient().isEmpty())
            return done(path, error, unavailable);
        say("Waiting for KDE sign-in…");
        auto auth = job(
            {"--interactive", "stat", url.toString(QUrl::FullyEncoded | QUrl::RemovePassword)}, {},
            [this, url, navigation, done](QByteArray) {
                if (navigation)
                    scanner = nullptr;
                Locations::mount(this, url, done);
            },
            [this, navigation, done](QString) {
                if (navigation)
                    scanner = nullptr;
                done({}, "Sign-in cancelled or access denied.", false);
            },
            kioClient());
        if (navigation)
            scanner = auth;
    });
}
void transferToShare(QStringList names, QString dest, bool move) {
    if (mutation)
        return say("Wait for the current file operation to finish");
    dest = KdePlaces::address(dest);
    if (dest.isEmpty())
        return say("This location is read-only");
    const QString verb = move ? "move" : "copy";
    if (!path.isEmpty() && dest == remote)
        return runOperation(verb, names, {}, path);

    // Resolve the clicked bookmark without navigating. The clipboard and
    // active tab can both change while KIO is connecting.
    mutation = true;
    say("Connecting…");
    auto connected = [=, this](QString mounted, QString error, bool unavailable) {
        if (!mounted.isEmpty())
            return runOperation(verb, names, {}, mounted);
        auto failed = [this](QString message) {
            mutation = false;
            say("Transfer failed");
            problem(message);
        };
        const auto client = kioClient();
        if (!unavailable || client.isEmpty())
            return failed(error);
        QStringList args{"--noninteractive", verb};
        for (const auto &source : names)
            args << QUrl::fromLocalFile(source).toString(QUrl::FullyEncoded);
        args << (dest.endsWith('/') ? dest : dest + '/');
        say(move ? "Moving…" : "Copying…");
        job(
            args, {},
            [=, this](QByteArray) {
                mutation = false;
                transferDone(names, dest, move);
            },
            failed, client);
    };
    mountLocation(dest, connected);
}
bool virtualArchive() const {
    const auto scheme = QUrl(remote).scheme();
    return (scheme == "zip" || scheme == "tar" || scheme == "ar" || scheme == "archive") &&
           !kioClient().isEmpty();
}
void unavailableServer() {
    const auto name = QUrl(remote).host();
    say("Cannot reach " + name + ". Check the server and your network connection.");
    auto client = QStandardPaths::findExecutable("tailscale");
    if (client.isEmpty() || !Network::localServer(remote))
        return;
    scanner = job(
        {"status", "--json"}, {},
        [this, name, gen = generation](QByteArray status) {
            scanner = nullptr;
            auto alternative = Network::alternativeServer(remote, status);
            if (alternative.isEmpty() || gen != generation)
                return;
            QMessageBox box(QMessageBox::Question, "Server Unreachable", {}, QMessageBox::Cancel, this);
            box.setTextFormat(Qt::PlainText);
            box.setText("Cannot reach " + name + " on this network.");
            box.setInformativeText("A device with the same name is online on Tailscale. "
                                   "Connect to this address instead?\n\n" + alternative);
            auto retry = box.addButton("Try Tailscale", QMessageBox::AcceptRole);
            box.setDefaultButton(QMessageBox::Cancel);
            box.button(QMessageBox::Cancel)->setFocus();
            box.exec();
            if (gen != generation || box.clickedButton() != retry)
                return;
            // Replace the failed visit so Back returns to the Network page.
            tab().history[tab().pos].path = alternative;
            activate();
        },
        [this](QString) { scanner = nullptr; }, client);
    QTimer::singleShot(2500, scanner, [proc = scanner] { proc->kill(); });
}
void listVirtual(int scroll, bool authenticate = false) {
    connecting = false;
    files.base.clear();
    const QString key = "virtual:" + remote;
    if (files.rows.isEmpty())
        showRemotePreview(key, scroll);
    QStringList args{"ls", remote};
    // A noninteractive LAN error carries the connection diagnostic. KDE's
    // interactive command can exit with no message when a host is offline.
    const bool checkLan = !authenticate && Network::localServer(remote);
    const bool interactive = !checkLan && QUrl(remote).scheme() == "smb";
    if (checkLan)
        args.prepend("--noninteractive");
    else if (interactive) {
        args.prepend("--interactive");
        say("Connecting · Sign in if requested by KDE");
    }
    scanner = job(
        args, {},
        [this, scroll, key](QByteArray output) {
            scanner = nullptr;
            DirectoryRows rows;
            const bool server = Network::server(remote);
            for (const auto &line : output.split('\n')) {
                if (line.isEmpty() || line == "." || line == ".." || line.contains('/') ||
                    line.contains('\0'))
                    continue;
                if (server && (!Network::validName(QString::fromUtf8(line)) || (line.endsWith('$') && !hidden)))
                    continue;
                rows.append(line, 0, 0, 0, 4);
            }
            files.replace(std::move(rows));
            folderCache().rememberPreview(key, sorted);
            search.clear();
            refilter(filter->text());
            if (selectedAfter.isEmpty() || !selectNames(selectedAfter, true))
                active()->verticalScrollBar()->setValue(scroll);
            selectedAfter.clear();
            if (server)
                say(sorted.rowCount() ? "Open a share or right-click to mount" : "No visible shares");
            else
                say(pasteTarget().isEmpty() ? "KIO · Read-only browsing" : "KIO · Network folder");
        },
        [this, key, scroll, checkLan, interactive](QString error) {
            scanner = nullptr;
            if (checkLan && !Network::unreachable(error))
                return listVirtual(scroll, true);
            folderCache().forgetPreview(key);
            files.replace({});
            info->setText("Unable to connect");
            if (checkLan)
                return unavailableServer();
            if (interactive && (error.isEmpty() || error == "Unknown error"))
                return say("Sign-in cancelled or the server could not be reached. Press F5 to retry.");
            say(error);
        },
        kioClient());
}
void openVirtual(const QString &name) {
    auto url = Locations::child(remote, name);
    if (Network::server(remote))
        return navigate(url);
    auto client = kioClient();
    if (client.isEmpty())
        return say("Install kioclient to open this item");
    job(
        {"stat", url}, {},
        [this, url, client, gen = generation](QByteArray data) {
            if (generation != gen)
                return;
            for (const auto &line : data.split('\n')) {
                if (line.simplified() == "FILE_TYPE 0040000" ||
                    line.simplified() == "MIME_TYPE inode/directory")
                    return navigate(url);
            }
            launch(client, {"--interactive", "exec", url}, home());
        },
        [this, gen = generation](QString error) {
            if (generation == gen)
                say(error);
        },
        client);
}
