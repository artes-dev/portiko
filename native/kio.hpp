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
    Locations::mount(this, KdePlaces::mountUrl(dest), connected);
}
bool virtualArchive() const {
    const auto scheme = QUrl(remote).scheme();
    return (scheme == "zip" || scheme == "tar" || scheme == "ar" || scheme == "archive") &&
           !kioClient().isEmpty();
}
void listVirtual(int scroll) {
    connecting = false;
    files.base.clear();
    const QString key = "virtual:" + remote;
    if (files.rows.isEmpty())
        showRemotePreview(key, scroll);
    QStringList args{"ls", remote};
    if (Network::server(remote))
        args.prepend("--interactive");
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
        [this, key](QString error) {
            scanner = nullptr;
            folderCache().forgetPreview(key);
            files.replace({});
            info->setText("Unable to connect");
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
