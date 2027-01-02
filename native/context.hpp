// Window methods. Menus target the selected rows or the current directory.
// Application and archive launchers receive absolute paths as separate arguments.
QStringList absoluteNames(const QStringList &names) const {
    QStringList result;
    result.reserve(names.size());
    QDir folder(path);
    for (const auto &name : names)
        result.append(folder.filePath(name));
    return result;
}
void copyLocation(const QStringList &names) {
    QStringList locations;
    for (const auto &name : names) {
        if (Locations::isUrl(name))
            locations << name;
        else if (QDir::isAbsolutePath(name))
            locations << publicLocation(name);
        else if (!remote.isEmpty())
            locations << Locations::child(remote, name);
        else
            locations << QDir(path).filePath(name);
    }
    QApplication::clipboard()->setText(names.empty() ? currentFolder() : locations.join('\n'));
    say("Location copied");
}
void launch(const QString &program, const QStringList &args, const QString &cwd) {
    if (!QProcess::startDetached(program, args, cwd))
        problem("Cannot start " + program);
}
void terminal(QString folder = {}) {
    if (folder.isEmpty() && !requireFolder())
        return;
    if (folder.isEmpty())
        folder = path;
    auto configured = prefs.value("terminal").toString();
    if (!configured.isEmpty()) {
        if (!QFileInfo(configured).isAbsolute())
            problem("Choose a terminal executable in Settings.");
        else
            launch(configured, {}, folder);
        return;
    }
    for (auto name : {"xdg-terminal-exec", "konsole", "kitty", "gnome-terminal", "xfce4-terminal",
                      "alacritty", "x-terminal-emulator", "xterm"}) {
        auto exe = QStandardPaths::findExecutable(name);
        if (!exe.isEmpty() && QProcess::startDetached(exe, {}, folder))
            return;
    }
    problem("No terminal available. Choose a terminal executable in Settings.");
}
void openWith(const QString &file) {
    QString parent;
    if (QGuiApplication::platformName() == "xcb")
        parent = QStringLiteral("x11:%1").arg(window()->winId(), 0, 16);

    // Both portal activation and path resolution on a remote mount can take time.
    auto watcher = new QFutureWatcher<QString>(this);
    connect(watcher, &QFutureWatcherBase::finished, this, [this, watcher] {
        watcher->deleteLater();
        const auto error = watcher->result();
        if (!error.isEmpty())
            problem(error);
    });
    watcher->setFuture(QtConcurrent::run([file, parent]() -> QString {
        const QString service = "org.freedesktop.portal.Desktop";
        const QString object = "/org/freedesktop/portal/desktop";
        const QString api = "org.freedesktop.portal.OpenURI";
        auto bus = QDBusConnection::sessionBus();

        // Earlier portals can ignore "ask" and silently open the default app.
        auto version =
            QDBusMessage::createMethodCall(service, object, "org.freedesktop.DBus.Properties", "Get");
        version << api << QStringLiteral("version");
        QDBusReply<QDBusVariant> reply = bus.call(version);
        if (!reply.isValid() || reply.value().variant().toUInt() < 3)
            return "The desktop application chooser is unavailable. Check xdg-desktop-portal and your "
                   "desktop backend (xdg-desktop-portal-kde on Plasma).";

        // Pass the actual file, including names with URL metacharacters. O_PATH
        // avoids reading the contents or blocking on a named pipe.
        QDBusUnixFileDescriptor fd;
        fd.giveFileDescriptor(::open(QFile::encodeName(file).constData(), O_PATH | O_CLOEXEC));
        if (!fd.isValid())
            return "Cannot access " + file;
        auto request = QDBusMessage::createMethodCall(service, object, api, "OpenFile");
        request << parent << QVariant::fromValue(fd) << QVariantMap{{"ask", true}};
        QDBusReply<QDBusObjectPath> handle = bus.call(request);
        if (!handle.isValid())
            return "Cannot open the desktop application chooser. " + handle.error().message();
        // The desktop owns the chooser, including cancellation and launching.
        return {};
    }));
}
void properties(const QStringList &names) {
    if (showingNetwork()) {
        if (!names.isEmpty() && !kioClient().isEmpty())
            launch(kioClient(), {"openProperties", names.first()}, home());
        return;
    }
    if (showingRecent() && names.isEmpty())
        return;
    if (path.isEmpty() && !showingRecent()) {
        if (!kioClient().isEmpty() && names.size() <= 1)
            launch(kioClient(),
                   {"openProperties", names.isEmpty() ? remote : Locations::child(remote, names.first())},
                   home());
        return;
    }
    auto paths = absoluteNames(names);
    if (paths.isEmpty())
        paths << path;
    auto kio = QStandardPaths::findExecutable("kioclient");
    if (paths.size() == 1 && !kio.isEmpty() &&
        qEnvironmentVariable("XDG_CURRENT_DESKTOP").contains("KDE", Qt::CaseInsensitive)) {
        launch(kio, {"openProperties", QUrl::fromLocalFile(paths.first()).toString(QUrl::FullyEncoded)},
               path);
        return;
    }
    auto watcher = new QFutureWatcher<QString>(this);
    connect(watcher, &QFutureWatcherBase::finished, this, [this, watcher] {
        watcher->deleteLater();
        display("Properties", watcher->result());
    });
    watcher->setFuture(QtConcurrent::run([paths] {
        if (paths.size() > 1) {
            int dirs = 0, links = 0;
            qint64 size = 0;
            for (const auto &p : paths) {
                QFileInfo info(p);
                if (info.isSymLink())
                    ++links;
                else if (info.isDir())
                    ++dirs;
                else if (info.isFile())
                    size += info.size();
            }
            return QString("%1 items  ·  %2 folders  ·  %3 links\n%4 in direct files\n\n%5")
                .arg(paths.size())
                .arg(dirs)
                .arg(links)
                .arg(bytes(size), paths.join('\n'));
        }
        QFileInfo info(paths.first());
        auto date = [](QDateTime t) {
            return t.isValid() ? t.toString(Qt::ISODate) : QString("Unavailable");
        };
        QStringList lines{info.fileName(), info.absoluteFilePath(), ""};
        if (info.isSymLink())
            lines << "Link to    " + info.symLinkTarget();
        lines << "Type       " +
                     (info.isDir()
                          ? QString("Folder")
                          : QMimeDatabase().mimeTypeForFile(info, QMimeDatabase::MatchExtension).name());
        if (info.isFile())
            lines << "Size       " + bytes(info.size());
        auto digit = [&](QFile::Permission r, QFile::Permission w, QFile::Permission x) {
            return QString::number((info.permission(r) ? 4 : 0) + (info.permission(w) ? 2 : 0) +
                                   (info.permission(x) ? 1 : 0));
        };
        const auto mode = digit(QFile::ReadOwner, QFile::WriteOwner, QFile::ExeOwner) +
                          digit(QFile::ReadGroup, QFile::WriteGroup, QFile::ExeGroup) +
                          digit(QFile::ReadOther, QFile::WriteOther, QFile::ExeOther);
        lines << "Owner      " + info.owner() << "Group      " + info.group() << "Mode       " + mode
              << "Created    " + date(info.birthTime()) << "Modified   " + date(info.lastModified())
              << "Accessed   " + date(info.lastRead());
        return lines.join('\n');
    }));
}
void fillViewMenu(QMenu &menu) {
    auto check = [&](QString text, bool checked, Fn fn) {
        auto action = menu.addAction(text, this, fn);
        action->setCheckable(true);
        action->setChecked(checked);
    };
    check("Details\tCtrl+1", active() == list, [this] { view(false); });
    check("Grid\tCtrl+2", active() == grid, [this] { view(true); });
    menu.addSeparator();
    check("Show Hidden Files\tCtrl+H", hidden, [this] { toggleHidden(); });
    check("Places\tF9", !(owner ? owner : this)->side->isHidden(), [this] { togglePlaces(); });
    check("Split View\tF3", owner || other, [this] { toggleSplit(); });
    check("Inspector\tF11", !pane->isHidden(), [this] { togglePane(); });
}
void fillSortMenu(QMenu &menu) {
    const auto *header = list->horizontalHeader();
    auto order = header->sortIndicatorOrder();
    int column = header->sortIndicatorSection();
    for (int c = 0; c < sorted.columnCount(); ++c) {
        if (list->isColumnHidden(c))
            continue;
        auto action = menu.addAction(sorted.headerData(c, Qt::Horizontal, Qt::DisplayRole).toString(), this,
                                     [this, c, order] { list->sortByColumn(c, order); });
        action->setCheckable(true);
        action->setChecked(column == c);
    }
    menu.addSeparator();
    for (auto direction : {Qt::AscendingOrder, Qt::DescendingOrder}) {
        auto action = menu.addAction(direction == Qt::AscendingOrder ? "Ascending" : "Descending", this,
                                     [this, column, direction] { list->sortByColumn(column, direction); });
        action->setCheckable(true);
        action->setChecked(order == direction);
    }
}
void archiveActions(QMenu &m, const QStringList &paths, bool archive) {
    auto ark = QStandardPaths::findExecutable("ark");
    if (ark.isEmpty())
        return;
    auto folder = path;
    if (archive)
        m.addAction(icon("box"), "Extract to…", this, [=, this] {
            launch(ark, QStringList{"--batch", "--dialog", "--destination", folder} + paths, folder);
        });
    m.addAction(icon("box"), "Compress…", this, [=, this] {
        launch(ark, QStringList{"--add", "--dialog", "--changetofirstpath"} + paths, folder);
    });
}
void fileContext(QMenu &m, const QStringList &names) {
    const bool one = names.size() == 1, direct = search.isEmpty();
    auto paths = absoluteNames(names);
    auto first = paths.first();
    bool folder = false;
    QString extension;
    if (one) {
        auto idx = list->selectionModel()->selectedRows().first();
        const auto &entry = files.rows.at(sorted.mapToSource(idx).row());
        folder = entry.kind == 1 || (entry.kind == 2 && QFileInfo(first).isDir());
        extension = entry.ext();
        m.addAction(icon(folder ? "folder" : "file"), "Open\tEnter", this, [this, first, folder] {
            if (folder)
                navigate(first);
            else
                openFile(first);
        });
        if (folder) {
            if (Network::server(remote))
                shareMountAction(m, publicLocation(first), names.first());
            m.addAction("Open in New Tab", this, [this, first] { addTab(first); });
            m.addAction("Open in New Window", this,
                        [this, first] { launch(bin, {publicLocation(first)}, home()); });
            m.addAction(icon("terminal"), "Open Terminal Here", this, [this, first] { terminal(first); });
            m.addAction(icon("pin"),
                        pinned().contains(publicLocation(first)) ? "Unpin folder" : "Pin to Places", this,
                        [this, first] { favorite(first); });
        } else {
            m.addAction(QIcon::fromTheme("document-open"), "Open With…", this,
                        [this, first] { openWith(first); });
            m.addAction(icon("panel"), pane->isHidden() ? "Show Inspector\tSpace" : "Hide Inspector\tSpace",
                        this, [this] { togglePane(); });
        }
        if (!direct)
            m.addAction("Open Containing Folder", this, [this, first] {
                navigate(QFileInfo(first).absolutePath());
                revealAfterNavigation(QFileInfo(first).fileName());
            });
        if (entry.kind == 2)
            m.addAction("Show Link Target", this, [this, first] {
                const auto target = QFileInfo(first).symLinkTarget();
                if (target.isEmpty() || !QFileInfo::exists(target)) {
                    problem("The link target is unavailable.");
                    return;
                }
                QFileInfo info(target);
                navigate(info.absolutePath());
                revealAfterNavigation(info.fileName());
            });
    }
    m.addSeparator();
    m.addAction(QIcon::fromTheme("edit-cut"), "Cut\tCtrl+X", this, [this] { copy(true); });
    m.addAction(icon("copy"), "Copy\tCtrl+C", this, [this] { copy(false); });
    if (folder)
        pasteAction(m, first, "Paste into folder");
    else
        pasteAction(m, pasteTarget(), "Paste Here\tCtrl+V");
    m.addAction(icon("link"), "Copy Location\tCtrl+Shift+C", this, [this, names] { copyLocation(names); });
    auto transfer = m.addMenu("Copy or move");
    for (bool move : {false, true}) {
        transfer->addAction(move ? "Move to…" : "Copy to…", this, [this, move, paths] {
            auto dest = QFileDialog::getExistingDirectory(this, move ? "Move to" : "Copy to", path);
            if (!dest.isEmpty())
                transferFiles(paths, dest, move);
        });
    }
    if (one && direct) {
        transfer->addAction("Duplicate…", this, [this] { create("duplicate"); });
        transfer->addAction("Create Symbolic Link…", this, [this] { create("symlink"); });
    }
    if (direct) {
        if (one)
            m.addAction("Rename\tF2", this, [this] { renameSelected(); });
        m.addAction(QIcon::fromTheme("edit-delete", icon("trash")), "Move to Trash\tDel", this, [this] { trash(); });
        archiveActions(
            m, paths,
            one && !folder &&
                QStringList{"zip", "7z", "tar", "tgz", "gz", "xz", "bz2", "zst", "rar", "tbz2", "txz"}
                    .contains(extension));
    }
}
void pasteAction(QMenu &menu, QString target, QString title) {
    auto data = QApplication::clipboard()->mimeData();
    menu.addAction(QIcon::fromTheme("edit-paste"), title, this,
                   [this, target] { paste(QApplication::clipboard()->mimeData(), target); })
        ->setEnabled(!target.isEmpty() && (!readOnlyLocation() || Locations::isUrl(target)) &&
                     data && data->hasUrls());
}
void menu(QPoint point) {
    QMenu m(this);
    if (specialView()) {
        if (showingNetwork())
            networkMenu(m);
        else
            recentMenu(m);
        m.exec(point);
        return;
    }
    const auto ctx = extensionContext();
    const auto &names = ctx.names;
    if (readOnlyLocation()) {
        if (names.size() == 1)
            m.addAction("Open", this, [this] { open(active()->currentIndex()); });
        if (names.size() == 1 && Network::server(remote))
            shareMountAction(m, Locations::child(remote, names.first()), names.first());
        if (!pasteTarget().isEmpty())
            pasteAction(m, pasteTarget(), "Paste\tCtrl+V");
        m.addAction(icon("link"), "Copy Location", this, [this, names] { copyLocation(names); });
        m.addAction(icon("refresh"), "Refresh", this, [this] { load(true); });
        m.addAction(icon("pin"), pinned().contains(currentFolder()) ? "Unpin" : "Pin to Places", this,
                    [this] { favorite(); });
        m.addAction(icon("cloud"), "Connect to Server…", this, [this] { connectToServer(); });
        fillViewMenu(*m.addMenu("View"));
        m.exec(point);
        return;
    }
    const bool background = names.isEmpty();
    if (!background)
        fileContext(m, names);
    if (background) {
        fillNewMenu(*m.addMenu(icon("plus"), "Create New"), ctx);
        pasteAction(m, pasteTarget(), "Paste\tCtrl+V");
        if (background)
            m.addAction(icon("link"), "Copy Location\tCtrl+Shift+C", this, [this] { copyLocation({}); });
        m.addAction(icon("terminal"), "Open Terminal Here\tF4", this, [this] { terminal(); });
        m.addAction(icon("pin"),
                    pinned().contains(currentFolder()) ? "Unpin This Folder\tCtrl+D"
                                                       : "Pin This Folder\tCtrl+D",
                    this, [this] { favorite(); });
        m.addSeparator();
        fillViewMenu(*m.addMenu(icon("list"), "View"));
        fillSortMenu(*m.addMenu("Sort By"));
        m.addAction("Select All\tCtrl+A", this, [this] { active()->selectAll(); });
        m.addAction(icon("refresh"), "Refresh\tF5", this, [this] { load(true); });
    }
    addExtensionActions(m, "context", ctx);
    m.addSeparator();
    if (search.isEmpty() && !branchName.isEmpty())
        fillGitMenu(*m.addMenu(icon("git"), "Git"));
    if (background) {
        m.addAction(icon("plugin"), "Extensions\tCtrl+Shift+E", this, [this] { plugins(); });
        m.addAction("Keyboard Shortcuts", this, [this] { keyboardHelp(); });
    }
    m.addSeparator();
    m.addAction("Properties\tAlt+Enter", this, [this, names] { properties(names); });
    if (auto screen = QGuiApplication::screenAt(point)) {
        const auto bounds = screen->availableGeometry().adjusted(4, 4, -4, -4);
        const auto size = m.sizeHint().boundedTo(bounds.size());
        point.setX(qBound(bounds.left(), point.x(), bounds.right() + 1 - size.width()));
        point.setY(qBound(bounds.top(), point.y(), bounds.bottom() + 1 - size.height()));
    }
    m.exec(point);
}
