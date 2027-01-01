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
// Their read-only listings have no filesystem path. Resolve type on activation
// instead of starting one stat job per item in a network directory.
static QString kioClient() {
    for (auto name : {"kioclient", "kioclient6", "kioclient5"}) {
        auto exe = QStandardPaths::findExecutable(name);
        if (!exe.isEmpty())
            return exe;
    }
    return {};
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
    scanner = job(
        {"ls", remote}, {},
        [this, scroll, key](QByteArray output) {
            scanner = nullptr;
            DirectoryRows rows;
            for (const auto &line : output.split('\n')) {
                if (line.isEmpty() || line == "." || line == ".." || line.contains('/') ||
                    line.contains('\0'))
                    continue;
                rows.append(line, 0, 0, 0, 4);
            }
            files.replace(std::move(rows));
            folderCache().rememberPreview(key, sorted, output.size());
            search.clear();
            refilter(filter->text());
            active()->verticalScrollBar()->setValue(scroll);
            say("KIO · Read-only browsing");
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
