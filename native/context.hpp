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
    const auto gio = QStandardPaths::findExecutable("gio");
    const auto choose = [this, file, gio](QByteArray associations) {
        QStringList labels;
        QStringList apps;
        // Use registered desktop IDs, never an Exec string from a file in the viewed folder.
        for (const auto &line : associations.split('\n')) {
            auto id = QString::fromUtf8(line.trimmed());
            if (!id.endsWith(".desktop") || id.contains('/') || id.contains(':'))
                continue;
            auto entry = QStandardPaths::locate(QStandardPaths::ApplicationsLocation, id);
            if (entry.isEmpty() || apps.contains(entry))
                continue;
            QSettings info(entry, QSettings::IniFormat);
            if (info.value("Desktop Entry/Hidden", false).toBool())
                continue;
            auto name = info.value("Desktop Entry/Name", id).toString();
            apps << entry;
            labels << (labels.contains(name) ? name + " (" + id + ")" : name);
        }
        if (!apps.isEmpty()) {
            labels << "Choose executable…";
            bool ok = false;
            auto picked = QInputDialog::getItem(this, "Open With", "Application", labels, 0, false, &ok);
            if (!ok)
                return;
            auto idx = labels.indexOf(picked);
            if (idx >= 0 && idx < apps.size()) {
                job({"launch", apps[idx], file}, {}, [](auto) {}, {}, gio);
                return;
            }
        }
        auto exe = QFileDialog::getOpenFileName(this, "Choose an application executable", "/usr/bin");
        if (exe.isEmpty())
            return;
        if (!QFileInfo(exe).isFile() || !QFileInfo(exe).isExecutable())
            problem("Choose an executable file.");
        else
            launch(exe, {file}, QFileInfo(file).absolutePath());
    };
    if (gio.isEmpty()) {
        choose({});
        return;
    }
    auto mime = QMimeDatabase().mimeTypeForFile(file, QMimeDatabase::MatchExtension);
    // Query on demand. Opening the context menu itself never waits on MIME discovery.
    job({"mime", mime.name()}, {}, choose, [choose](QString) { choose({}); }, gio);
}
void properties(const QStringList &names) {
    if (path.isEmpty()) {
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
    check("Show hidden files\tCtrl+H", hidden, [this] { toggleHidden(); });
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
            else if (!QDesktopServices::openUrl(QUrl::fromLocalFile(first)))
                problem("Cannot open file.");
        });
        if (folder) {
            m.addAction("Open in new tab", this, [this, first] { addTab(first); });
            m.addAction("Open in new window", this,
                        [this, first] { launch(bin, {publicLocation(first)}, home()); });
            m.addAction(icon("terminal"), "Open terminal here", this, [this, first] { terminal(first); });
            m.addAction(icon("pin"),
                        pinned().contains(publicLocation(first)) ? "Unpin folder" : "Pin to sidebar", this,
                        [this, first] { favorite(first); });
        } else {
            m.addAction("Open with…", this, [this, first] { openWith(first); });
            m.addAction(icon("panel"), pane->isHidden() ? "Show inspector\tSpace" : "Hide inspector\tSpace",
                        this, [this] { togglePane(); });
        }
        if (!direct)
            m.addAction("Open containing folder", this, [this, first] {
                navigate(QFileInfo(first).absolutePath());
                selectedAfter = {QFileInfo(first).fileName()};
            });
        if (entry.kind == 2)
            m.addAction("Show link target", this, [this, first] {
                const auto target = QFileInfo(first).symLinkTarget();
                if (target.isEmpty() || !QFileInfo::exists(target)) {
                    problem("The link target is unavailable.");
                    return;
                }
                QFileInfo info(target);
                navigate(info.absolutePath());
                selectedAfter = {info.fileName()};
            });
    }
    m.addSeparator();
    m.addAction("Cut\tCtrl+X", this, [this] { copy(true); });
    m.addAction("Copy\tCtrl+C", this, [this] { copy(false); });
    if (folder)
        pasteAction(m, first, "Paste into folder");
    m.addAction(icon("link"), "Copy location\tCtrl+Shift+C", this, [this, names] { copyLocation(names); });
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
        transfer->addAction("Create symbolic link…", this, [this] { create("symlink"); });
    }
    if (direct) {
        if (one)
            m.addAction("Rename\tF2", this, [this] { renameSelected(); });
        else
            m.addAction("Batch rename…", this, [this] {
                if (prompt->text().isEmpty())
                    prompt->setText("Number files by creation date");
                prompt->setFocus();
                prompt->selectAll();
            });
        m.addAction(icon("trash"), "Move to Trash\tDel", this, [this] { trash(); });
        archiveActions(
            m, paths,
            one && !folder &&
                QStringList{"zip", "7z", "tar", "tgz", "gz", "xz", "bz2", "zst", "rar", "tbz2", "txz"}
                    .contains(extension));
    }
}
void pasteAction(QMenu &menu, QString target, QString title) {
    auto data = QApplication::clipboard()->mimeData();
    menu.addAction(title, this,
                   [this, target] { paste(QApplication::clipboard()->mimeData(), target, true); })
        ->setEnabled(!readOnlyLocation() && data && data->hasUrls());
}
void menu(QPoint point, bool generalActions = false) {
    QMenu m(this);
    const auto ctx = extensionContext();
    const auto &names = ctx.names;
    if (readOnlyLocation()) {
        if (names.size() == 1)
            m.addAction("Open", this, [this] { open(active()->currentIndex()); });
        m.addAction(icon("link"), "Copy location", this, [this, names] { copyLocation(names); });
        m.addAction(icon("refresh"), "Refresh", this, [this] { load(true); });
        m.addAction(icon("pin"), pinned().contains(currentFolder()) ? "Unpin" : "Pin to sidebar", this,
                    [this] { favorite(); });
        m.addAction(icon("cloud"), "Connect to Server…", this, [this] { connectToServer(); });
        fillViewMenu(*m.addMenu("View"));
        m.exec(point);
        return;
    }
    const bool background = names.isEmpty();
    if (!background)
        fileContext(generalActions ? *m.addMenu("Selection") : m, names);
    if (background || generalActions) {
        if (!background)
            m.addSeparator();
        fillNewMenu(*m.addMenu(icon("plus"), "Create new"), ctx);
        pasteAction(m, path, "Paste\tCtrl+V");
        if (background)
            m.addAction(icon("link"), "Copy location\tCtrl+Shift+C", this, [this] { copyLocation({}); });
        m.addAction(icon("terminal"), "Open terminal here\tF4", this, [this] { terminal(); });
        m.addAction(icon("pin"),
                    pinned().contains(currentFolder()) ? "Unpin this folder\tCtrl+D"
                                                       : "Pin this folder\tCtrl+D",
                    this, [this] { favorite(); });
        m.addSeparator();
        fillViewMenu(*m.addMenu(icon("list"), "View"));
        fillSortMenu(*m.addMenu("Sort by"));
        m.addAction("Select all\tCtrl+A", this, [this] { active()->selectAll(); });
        m.addAction(icon("refresh"), "Refresh\tF5", this, [this] { load(true); });
        if (generalActions) {
            m.addAction(icon("cloud"), "Connect to Server…", this, [this] { connectToServer(); });
            menuBarToggle(m);
        }
    }
    addExtensionActions(m, generalActions ? "actions" : "context", ctx);
    m.addSeparator();
    if (search.isEmpty()) {
        m.addAction(icon("spark"), "Ask Portiko\tCtrl+K", this, [this] { prompt->setFocus(); });
        if (!branchName.isEmpty())
            fillGitMenu(*m.addMenu(icon("git"), "Git"));
    }
    if (!undo.isEmpty())
        m.addAction("Undo batch rename\tCtrl+Z", this, [this] { undoBatch(); });
    m.addAction(icon("plugin"), "Extensions\tCtrl+Shift+E", this, [this] { plugins(); });
    if (background || generalActions) {
        m.addAction("Keyboard shortcuts", this, [this] { keyboardHelp(); });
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
