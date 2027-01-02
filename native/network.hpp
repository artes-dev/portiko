// Network is a virtual location. Only an explicit Open or Mount hands a
// share to KIO Fuse. A mounted share stays available to both panes.
NetworkPage *network = nullptr;
struct SessionShare {
    QString name, path;
};
QMap<QString, SessionShare> sessionShares;
QSet<QString> mounting;
bool showingNetwork() const {
    return remote == Network::location;
}
bool specialView() const {
    return showingRecent() || showingNetwork();
}
QString mountPath(const QString &url) const {
    if (QDir::isAbsolutePath(url))
        return url;
    return (owner ? owner : this)->sessionShares.value(url).path;
}
bool mountableShare(const QString &url) const {
    return !Network::server(url) && !KdePlaces::address(url).isEmpty() && mountPath(url).isEmpty();
}
void mountShare(const QString &url, const QString &name) {
    auto host = owner ? owner : this;
    const auto key = KdePlaces::address(url);
    if (!mountableShare(key) || host->mounting.contains(key))
        return;
    host->mounting.insert(key);
    if (showingNetwork())
        networkSelection();
    say("Mounting share…");
    auto finish = [host, key, name](QString path, QString error) {
        host->mounting.remove(key);
        if (path.isEmpty()) {
            for (auto pane : {host, host->other})
                if (pane && pane->showingNetwork()) {
                    pane->networkSelection();
                    pane->say("Mount failed");
                }
            return host->problem(error);
        }
        host->sessionShares.insert(key, {name, path});
        host->sidebar();
        host->sidebarTarget()->say("Mounted at " + path);
    };
    host->mountLocation(key, [host, finish](QString path, QString error, bool) {
        if (path.isEmpty())
            return finish({}, error);
        // KIO Fuse can return a directory before the backend has connected.
        // Confirm that opening it works without blocking the GUI on a server.
        auto check = new QFutureWatcher<bool>(host);
        connect(check, &QFutureWatcherBase::finished, host, [check, path, finish] {
            check->deleteLater();
            if (check->result())
                finish(path, {});
            else
                finish({}, "The mounted share could not be opened. Check the connection and your access.");
        });
        check->setFuture(QtConcurrent::run([path] {
            int fd = ::open(QFile::encodeName(path).constData(), O_DIRECTORY | O_RDONLY | O_CLOEXEC);
            if (fd < 0)
                return false;
            ::close(fd);
            return true;
        }));
    });
}
void shareMountAction(QMenu &menu, const QString &url, const QString &name) {
    if (mountableShare(url)) {
        menu.addAction(icon("drive"), "Mount", this, [this, url, name] { mountShare(url, name); })
            ->setEnabled(!(owner ? owner : this)->mounting.contains(url));
    } else if (const auto local = mountPath(url); !local.isEmpty()) {
        menu.addAction(icon("copy"), "Copy Mount Path", this,
                       [local] { QApplication::clipboard()->setText(local); });
    }
}
void networkMenu(QMenu &menu) {
    const auto url = network->selected();
    if (!url.isEmpty()) {
        menu.addAction(icon("folder"), "Open\tEnter", this, [this, url] { navigate(url); });
        menu.addAction(icon("plus"), "Open in New Tab", this, [this, url] { addTab(url); });
        menu.addAction("Open in New Window", this, [this, url] { launch(bin, {url}, home()); });
        shareMountAction(menu, url, network->tree->currentItem()->text(0));
        menu.addSeparator();
        menu.addAction(icon("link"), "Copy Location", this, [this, url] { copyLocation({url}); });
        menu.addAction(icon("pin"), pinned().contains(url) ? "Unpin" : "Pin to Sidebar", this,
                       [this, url] { favorite(url); });
        menu.addSeparator();
    }
    menu.addAction(icon("cloud"), "Connect to Server…", this, [this] { connectToServer(); });
    menu.addAction("KDE Locations", this, [this] { navigate("remote:/"); });
    menu.addAction(icon("refresh"), "Refresh\tF5", this, [this] { load(true); });
}
void networkSelection() {
    const auto url = network->selected();
    network->open->setEnabled(!url.isEmpty());
    const bool login = network->discovery && network->discovery->protectedServers.contains(url);
    network->open->setText(login ? "Sign In…" : "Open");
    network->open->setAccessibleName(login ? "Sign in with KDE" : "Open selected location");
    network->open->setToolTip(network->open->accessibleName());
    auto host = owner ? owner : this;
    const bool mounted = !mountPath(url).isEmpty();
    network->mount->setText(mounted ? "Copy Path" : "Mount");
    network->mount->setAccessibleName(mounted ? "Copy Mount Path" : "Mount selected share");
    network->mount->setIcon(icon(mounted ? "copy" : "drive"));
    network->mount->setToolTip(mounted ? "Copy local mount path" : "Mount with KIO Fuse for this session");
    network->mount->setEnabled(mounted || (mountableShare(url) && !host->mounting.contains(url)));
    inspect();
}
void presentNetwork(int scroll = -1) {
    if (!showingNetwork())
        return;
    auto host = owner ? owner : this;
    QList<Network::Item> mounted, saved;
    for (const auto &entry : host->drives())
        if (entry.section == "Remote")
            mounted.append({entry.name, entry.folder, Network::type(entry.fs)});
    for (auto it = host->sessionShares.cbegin(); it != host->sessionShares.cend(); ++it)
        mounted.append({it->name, it.key(), "KIO Fuse"});
    auto add = [&](const QString &name, const QString &url) {
        if (!KdePlaces::address(url).isEmpty())
            saved.append({name, url, Network::type(QUrl(url).scheme())});
    };
    for (const auto &share : std::as_const(host->networkPlaces))
        add(share.name, share.url);
    for (const auto &url : pinned())
        add(labelOf(url), url);
    network->populate(mounted, saved, filter->text(),
                      scroll < 0 ? active()->verticalScrollBar()->value() : scroll);
    networkSelection();
    counts();
}
void loadNetwork(int scroll) {
    network->stop();
    auto discovery = new Network::Discovery(network);
    network->discovery = discovery;
    discovery->changed = [this, scroll] {
        const bool busy = network->discovery->busy();
        presentNetwork(busy ? -1 : scroll);
        if (busy)
            say("Looking for network shares…");
        else if (!network->discovery->offline.isEmpty())
            say("Some servers are unreachable. Open a server to retry.");
        else if (!network->discovery->protectedServers.isEmpty())
            say("Select a protected server to sign in.");
        else if (!network->discovery->failed.isEmpty())
            say("Could not list all shares. Open a server to retry.");
        else if (network->discovery->items.isEmpty())
            say("No advertised shares found. Try Connect to Server.");
        else
            say("");
    };
    discovery->start(kioClient());
}
void setupNetwork() {
    network = new NetworkPage;
    views->addWidget(network);
    auto tree = network->tree;
    setupTree(tree);
    connect(network->manual, &QPushButton::clicked, this, [this] { connectToServer(); });
    connect(network->kde, &QPushButton::clicked, this, [this] { navigate("remote:/"); });
    connect(network->open, &QPushButton::clicked, this, [this] {
        const auto url = network->selected();
        if (!url.isEmpty())
            navigate(url);
    });
    connect(network->mount, &QPushButton::clicked, this, [this] {
        const auto url = network->selected();
        if (url.isEmpty())
            return;
        if (const auto local = mountPath(url); !local.isEmpty())
            QApplication::clipboard()->setText(local);
        else
            mountShare(url, network->tree->currentItem()->text(0));
    });
    connect(tree, &QTreeWidget::itemSelectionChanged, this, [this] {
        if (showingNetwork())
            networkSelection();
    });
}
