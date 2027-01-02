void shortcuts() {
    auto bind = [&](QString key, Fn fn) {
        auto sc = new QShortcut(QKeySequence(key), surface);
        sc->setContext(Qt::WidgetWithChildrenShortcut);
        connect(sc, &QShortcut::activated, this, fn);
    };
    if (!owner) {
        auto global = [this](QString key, Fn action) {
            connect(new QShortcut(QKeySequence(key), this), &QShortcut::activated, this, action);
        };
        global("Ctrl+,", [this] { settings(); });
        global("Ctrl+M", [this] { toggleMenuBar(); });
        global("Ctrl+Shift+E", [this] { sidebarTarget()->plugins(); });
        global("Ctrl+Shift+P", [this] { sidebarTarget()->showActions(); });
        global("F3", [this] { toggleSplit(); });
        global("F9", [this] { togglePlaces(); });
        global("Ctrl+Q", [this] { close(); });
    }
    bind("Shift+F10", [this] {
        auto v = active();
        auto idx = v->currentIndex();
        auto pt = idx.isValid() ? v->visualRect(idx).center() : v->viewport()->rect().center();
        menu(v->viewport()->mapToGlobal(pt));
    });
    bind("Ctrl+T", [this] { addTab(currentFolder()); });
    bind("Ctrl+W", [this] { closeTab(tabs->currentIndex()); });
    bind("Ctrl+Tab", [this] { tabs->setCurrentIndex((tabs->currentIndex() + 1) % tabs->count()); });
    auto previous = [this] {
        tabs->setCurrentIndex((tabs->currentIndex() + tabs->count() - 1) % tabs->count());
    };
    bind("Ctrl+Shift+Tab", previous);
    bind("Ctrl+PgUp", previous);
    bind("Ctrl+PgDown", [this] { tabs->setCurrentIndex((tabs->currentIndex() + 1) % tabs->count()); });
    bind("Ctrl+L", [this] { editPath(); });
    bind("Ctrl+F", [this] {
        filter->setFocus();
        filter->selectAll();
    });
    bind("Ctrl+H", [this] { toggleHidden(); });
    bind("F5", [this] { load(true); });
    bind("Ctrl+R", [this] { load(true); });
    bind("Alt+Left", [this] { travel(-1); });
    bind("Alt+Right", [this] { travel(1); });
    bind("Alt+Up", [this] { up(); });
    bind("Alt+Home", [this] { navigate(home()); });
    bind("Ctrl+Shift+N", [this] { create("mkdir"); });
    bind("F11", [this] { togglePane(); });
    bind("F4", [this] { terminal(); });
    bind("F2", [this] { renameSelected(); });
    bind("Ctrl+1", [this] { view(false); });
    bind("Ctrl+2", [this] { view(true); });
    bind("Ctrl+Shift+G", [this] { gitMenu(); });
    bind("Ctrl+D", [this] { favorite(); });
    bind("Esc", [this] {
        if (address->currentIndex() && !prefs.value("editablePath", false).toBool())
            address->setCurrentIndex(0);
        else if (location->hasFocus())
            location->setText(currentFolder());
        else if (!filter->text().isEmpty())
            filter->clear();
        else if (showingNetwork() && network->discovery && network->discovery->busy()) {
            network->discovery->stop();
            presentNetwork();
            say("Stopped · F5 to refresh");
        } else if (connecting) {
            ++generation;
            cancel(scanner);
            connecting = false;
            say("Stopped · F5 to reconnect");
        } else if (scanner) {
            cancel(scanner);
            say("Stopped · F5 to reload");
        } else
            active()->clearSelection();
        active()->setFocus();
    });
}
void editPath() {
    location->setText(currentFolder());
    address->setCurrentIndex(1);
    location->setFocus();
    location->selectAll();
}
void openFile(const QString &file) {
    const auto request = ++openRequest;
    if (!QDesktopServices::openUrl(QUrl::fromLocalFile(file)))
        return problem("No application could open this file.");
    rememberFile(file);
    if (!qEnvironmentVariable("XDG_CURRENT_DESKTOP").split(':').contains("KDE", Qt::CaseInsensitive))
        return;

    // Let the desktop activate the handler first. Do nothing if focus, folder
    // or the requested file changed in the meantime.
    auto current = [this, request, gen = generation] {
        return request == openRequest && gen == generation && window()->isActiveWindow() &&
               !QApplication::activeModalWidget() && !QApplication::activePopupWidget();
    };
    QTimer::singleShot(300, this, [this, file, current] {
        if (!current())
            return;
        auto watcher = new QFutureWatcher<QString>(this);
        connect(watcher, &QFutureWatcherBase::finished, this, [watcher, current] {
            watcher->deleteLater();
            const auto id = watcher->result();
            if (id.isEmpty() || !current())
                return;
            auto activate = Activation::runner("Run");
            activate << id << QString();
            QDBusConnection::sessionBus().send(activate);
        });
        watcher->setFuture(QtConcurrent::run(Activation::minimizedDocument, file));
    });
}
void open(QModelIndex idx) {
    if (!idx.isValid())
        return;
    if (specialView()) {
        auto tree = showingNetwork() ? network->tree : recent;
        if (idx.model() != tree->model())
            return;
        if (!idx.parent().isValid()) {
            auto group = idx.siblingAtColumn(0);
            tree->setExpanded(group, !tree->isExpanded(group));
        } else if (showingNetwork()) {
            navigate(idx.siblingAtColumn(0).data(Qt::UserRole).toString());
        } else {
            openFile(recent->file(idx).path);
        }
        return;
    }
    auto e = files.rows.at(sorted.mapToSource(idx).row());
    if (path.isEmpty())
        return openVirtual(e.name.toString());
    auto full = QDir(path).filePath(e.name.toString());
    if (e.kind == 1 || (e.kind == 2 && QFileInfo(full).isDir()))
        navigate(full);
    else
        openFile(full);
}
bool eventFilter(QObject *obj, QEvent *ev) override {
    if (ev->type() == QEvent::MouseButtonPress && (obj == list->viewport() || obj == grid->viewport())) {
        renameDelay.stop();
        pressedName = nameAtPress(static_cast<QMouseEvent *>(ev));
        // The view updates selection before emitting clicked().
        nameWasSelected = pressedName.isValid() && active()->selectionModel()->isSelected(pressedName);
    }
    if (renameDelay.isActive() &&
        (ev->type() == QEvent::MouseButtonDblClick || ev->type() == QEvent::ShortcutOverride ||
         ev->type() == QEvent::FocusOut || ev->type() == QEvent::Wheel ||
         ev->type() == QEvent::ContextMenu))
        renameDelay.stop();
    if (ev->type() == QEvent::Resize) {
        if (obj == crumbs && !path.isEmpty()) {
            crumbRefresh.start();
        }
        if (obj == placeScroll->viewport())
            resizePlaces();
        else if (obj == views)
            updateColumns();
        else if (obj == surface)
            compactHeader();
    }
    if (obj == grid->viewport() && ev->type() == QEvent::Wheel) {
        auto wheel = static_cast<QWheelEvent *>(ev);
        if (wheel->modifiers() & Qt::ControlModifier) {
            wheelDelta += wheel->angleDelta().y();
            if (int steps = wheelDelta / 120) {
                zoomGrid(steps);
                wheelDelta %= 120;
            }
            return true;
        }
        wheelDelta = 0;
    }
    if ((obj == list->viewport() || obj == grid->viewport()) && ev->type() == QEvent::MouseButtonDblClick &&
        prefs.value("doubleClickUp", true).toBool()) {
        auto click = static_cast<QMouseEvent *>(ev);
        if (click->button() == Qt::LeftButton &&
            !active()->indexAt(click->position().toPoint()).isValid()) {
            up();
            return true;
        }
    }
    if (obj == crumbs && ev->type() == QEvent::MouseButtonPress) {
        editPath();
        return true;
    }
    if (ev->type() == QEvent::MouseButtonPress) {
        auto b = static_cast<QMouseEvent *>(ev)->button();
        if (b == Qt::BackButton || b == Qt::ForwardButton) {
            travel(b == Qt::BackButton ? -1 : 1);
            return true;
        }
    }
    if (obj == list->viewport() || obj == grid->viewport()) {
        if (ev->type() == QEvent::DragLeave)
            clearDropTarget();
        if (ev->type() == QEvent::DragEnter || ev->type() == QEvent::DragMove || ev->type() == QEvent::Drop) {
            auto drop = static_cast<QDropEvent *>(ev);
            fileDrop(drop);
            return true;
        }
    }
    if (ev->type() != QEvent::KeyPress || obj != active())
        return false;
    auto k = static_cast<QKeyEvent *>(ev);
    // QLineEdit leaves Return unaccepted while the delegate queues the commit.
    // Never let that same key open the file underneath the editor.
    if ((k->key() == Qt::Key_Return || k->key() == Qt::Key_Enter) &&
        active()->indexWidget(active()->currentIndex()))
        return true;
    if (obj == grid && (k->modifiers() & Qt::ControlModifier)) {
        switch (k->key()) {
        case Qt::Key_Plus:
        case Qt::Key_Equal:
            zoomGrid(1);
            return true;
        case Qt::Key_Minus:
            zoomGrid(-1);
            return true;
        case Qt::Key_0:
            setGridSize(defaultGridSize);
            return true;
        }
    }
    if (k->key() == Qt::Key_C && k->modifiers() == (Qt::ControlModifier | Qt::ShiftModifier)) {
        copyLocation(selection());
        return true;
    }
    if ((k->key() == Qt::Key_Enter || k->key() == Qt::Key_Return) && k->modifiers() == Qt::AltModifier) {
        properties(selection());
        return true;
    }
    if (k->matches(QKeySequence::Copy) || k->matches(QKeySequence::Cut)) {
        copy(k->matches(QKeySequence::Cut));
        return true;
    }
    if (k->matches(QKeySequence::Paste)) {
        paste(QApplication::clipboard()->mimeData(), pasteTarget());
        return true;
    }
    if (k->key() == Qt::Key_Backspace) {
        up();
        return true;
    }
    if (k->key() == Qt::Key_Delete) {
        trash();
        return true;
    }
    if (k->key() == Qt::Key_Return || k->key() == Qt::Key_Enter) {
        open(active()->currentIndex());
        return true;
    }
    if (k->key() == Qt::Key_Space) {
        togglePane();
        return true;
    }
    return false;
}
#include "context.hpp"
void keyboardHelp() {
    display("Shortcuts",
            "Ctrl+L   Edit path\nCtrl+T / W   New / close tab\nCtrl+Tab   Switch tab\nCtrl+D   Pin "
            "folder\nCtrl+F   Filter · Enter searches subfolders\nEsc   Clear / stop search\nAlt+Left "
            "/ Right / Up   Back / forward / parent\nAlt+Home   Home\nCtrl+1 / 2   List / grid\nCtrl++ / "
            "Ctrl+- / Ctrl+wheel   Resize grid thumbnails\nCtrl+0   Reset grid size\nCtrl+H "
            "  Hidden files\nCtrl+,   Settings\nF3   Toggle split view\nF9   Places\nShift+F10   Context "
            "menu\nCtrl+Shift+P   Actions\nCtrl+Shift+E   Extensions\nCtrl+M   Menu bar\nCtrl+Shift+G   Git\nCtrl+Shift+N   "
            "New folder\nCtrl+C / X / V   Copy / cut / paste\nCtrl+Shift+C   Copy location\nAlt+Enter   "
            "Properties\nDel   Trash\nSpace / F11   Inspector\nF2   Rename one item\nF4   Terminal\nF5   Refresh");
}
void fillNewMenu(QMenu &m, const ExtensionContext &ctx) {
    m.addAction(QIcon::fromTheme("folder-new", icon("folder")), "Folder…\tCtrl+Shift+N", this, [this] { create("mkdir"); });
    m.addAction(QIcon::fromTheme("document-new", icon("file")), "File…", this, [this] { create("create"); });
    addExtensionActions(m, "new", ctx);
}
void perform(QString verb, QStringList names, QString name = {}, QString dest = {}) {
    if (mutation)
        return say("Wait for the current file operation to finish");
    if (!requireFolder())
        return;
    if (dest.isEmpty())
        dest = path;
    runOperation(verb, names, name, dest);
}
void runOperation(QString verb, QStringList names, QString name, QString dest) {
    mutation = true;
    const bool transfer = verb == "copy" || verb == "move";
    const bool portable = verb == "copy" && Mounts::lookup(dest).portableCopy;
    say(transfer ? (verb == "move" ? "Moving…" : "Copying…") : "Working…");
    job(
        {"--op", dest},
        json({{"verb", verb}, {"files", array(names)}, {"name", name}, {"portable", portable}}),
        [=, this](auto) {
            mutation = false;
            if (transfer)
                return transferDone(names, dest, verb == "move");
            if (path == dest && !name.isEmpty())
                selectedAfter = {name};
            load(true);
            say("Done");
        },
        [this](QString msg) {
            mutation = false;
            load(true);
            problem(msg);
        });
}
void transferDone(const QStringList &names, const QString &dest, bool move) {
    QStringList added;
    for (const auto &name : names)
        added << QFileInfo(name).fileName();
    auto host = owner ? owner : this;
    for (auto pane : {host, host->other}) {
        if (!pane)
            continue;
        if (pane->path == dest || (Locations::isUrl(dest) && KdePlaces::address(pane->remote) == dest)) {
            if (pane->search.isEmpty())
                pane->selectedAfter = added;
            pane->load(true);
        } else if (move && !pane->path.isEmpty()) {
            pane->load(true);
        }
    }
    say((move ? QString("Moved %1") : QString("Copied %1"))
            .arg(added.size() == 1 ? added.first() : QString("%1 items").arg(added.size())));
}
QModelIndex nameAtPress(QMouseEvent *event) {
    if (event->button() != Qt::LeftButton || event->modifiers() != Qt::NoModifier || !search.isEmpty() ||
        mutation)
        return {};
    auto view = active();
    const auto point = event->position().toPoint();
    const auto idx = view->indexAt(point);
    if (!idx.isValid() || idx.column())
        return {};
    const auto caption = static_cast<NameDelegate *>(view->itemDelegate())->nameRect(view->visualRect(idx));
    const auto alignment = view == grid ? Qt::AlignCenter : Qt::AlignVCenter | Qt::AlignLeft;
    const auto text =
        view->fontMetrics().boundingRect(caption, alignment | Qt::TextSingleLine, idx.data().toString());
    return caption.intersected(text.adjusted(-2, -2, 2, 2)).contains(point) ? idx : QModelIndex{};
}
void setupRename() {
    // A second, deliberate click edits the name. A double-click still opens the item.
    renameDelay.setSingleShot(true);
    renameDelay.setTimerType(Qt::PreciseTimer);
    connect(&renameDelay, &QTimer::timeout, this, [this] {
        auto view = active();
        if (pressedName.isValid() && view->hasFocus() && view->currentIndex() == pressedName &&
            view->selectionModel()->isSelected(pressedName))
            renameSelected();
    });
    files.renameRequested = [this](const Entry &entry, QString name) {
        // Finish closing Qt's editor before showing a possible extension warning.
        const auto before = entry.name.toString();
        const auto suffix = entry.renameSuffix();
        QTimer::singleShot(0, this, [this, before, suffix, name, folder = path, gen = generation] {
            if (gen != generation || !search.isEmpty() || mutation)
                return;
            if (!suffix.isEmpty() && (name.size() <= suffix.size() || !name.endsWith(suffix)) &&
                prefs.value("confirmExtension", true).toBool() &&
                QMessageBox::question(
                    this, "Change file extension",
                    "Changing the file extension may affect which application opens this file. Continue?",
                    QMessageBox::Yes | QMessageBox::Cancel, QMessageBox::Cancel) != QMessageBox::Yes)
                return;
            perform("rename", {before}, name, folder);
        });
    };
}
void renameSelected() {
    if (!requireFolder())
        return;
    renameDelay.stop();
    auto view = active();
    const auto selected = view->selectionModel()->selectedRows();
    if (selected.size() != 1 || !search.isEmpty()) {
        say("Select one item in the current folder");
        return;
    }
    if (mutation || scanner) {
        say("Wait for the current operation to finish");
        return;
    }
    const auto index = selected.first();
    if (view->indexWidget(index))
        return;
    view->setFocus();
    view->setCurrentIndex(index);
    view->scrollTo(index);
    view->edit(index);
    if (auto edit = qobject_cast<QLineEdit *>(view->indexWidget(index))) {
        const auto &entry = files.rows.at(sorted.mapToSource(index).row());
        if (view == grid)
            edit->setAlignment(Qt::AlignCenter);
        edit->setSelection(0, entry.name.size() - entry.renameSuffix().size());
    }
}
void create(QString verb) {
    if (!requireFolder())
        return;
    auto names = selection();
    bool fromSelection = verb == "duplicate" || verb == "symlink";
    if (fromSelection && (names.size() != 1 || !search.isEmpty())) {
        say("Select one item in the current folder");
        return;
    }
    QString suggested;
    if (fromSelection) {
        suggested = names.first();
        auto row = list->selectionModel()->selectedRows().first();
        const auto suffix = files.rows.at(sorted.mapToSource(row).row()).renameSuffix();
        suggested.insert(suggested.size() - suffix.size(), verb == "duplicate" ? " (copy)" : " (link)");
    }
    auto title = verb == "mkdir"       ? "New folder"
                 : verb == "create"    ? "New file"
                 : verb == "duplicate" ? "Duplicate"
                                       : "Create symbolic link";
    bool ok = false;
    auto folder = path;
    auto name = QInputDialog::getText(this, title, "Name", QLineEdit::Normal, suggested, &ok);
    if (!ok || name.isEmpty())
        return;
    perform(verb, names, name, folder);
}
void trash() {
    if (!requireFolder())
        return;
    auto names = selection();
    if (names.isEmpty() || !search.isEmpty())
        return;
    if (!prefs.value("confirmTrash", true).toBool() ||
        QMessageBox::question(
            this, "Trash", QString("Move %1 selected item(s) to Trash?").arg(names.size()),
            QMessageBox::Yes | QMessageBox::Cancel, QMessageBox::Cancel) == QMessageBox::Yes)
        perform("trash", names);
}
void copy(bool cut) {
    if (readOnlyLocation() && cut)
        return;
    if (path.isEmpty() && !showingRecent())
        return copyLocation(selection());
    auto names = selection();
    if (names.isEmpty())
        return;
    auto d = new QMimeData;
    QList<QUrl> urls;
    for (auto n : names)
        urls << QUrl::fromLocalFile(QDir(path).filePath(n));
    d->setUrls(urls);
    d->setData("application/x-kde-cutselection", cut ? "1" : "0");
    QApplication::clipboard()->setMimeData(d);
    say(QString("%1 items on clipboard").arg(names.size()));
}
static QStringList localFiles(const QMimeData *data) {
    QStringList names;
    for (const auto &url : data->urls()) {
        if (!url.isLocalFile() || !QDir::isAbsolutePath(url.toLocalFile()))
            return {};
        names << url.toLocalFile();
    }
    return names;
}
QString pasteTarget() const {
    if (Network::server(remote))
        return {};
    // KIO can still accept a transfer while a share connects or when only
    // kioclient is installed. Trash and virtual archives remain read-only.
    return readOnlyLocation() ? KdePlaces::address(remote) : path;
}
void paste(const QMimeData *data, QString dest) {
    if (dest.isEmpty())
        return say("This location is read-only");
    if (!data || !data->hasUrls())
        return say("Copy files or folders first");
    const auto names = localFiles(data);
    if (names.isEmpty())
        return say("Paste requires files with local or mounted paths");
    transferFiles(names, dest, data->data("application/x-kde-cutselection") == "1");
}
void transferFiles(const QStringList &names, const QString &dest, bool move) {
    if (names.isEmpty())
        return;
    if (move && prefs.value("confirmMove", true).toBool() &&
        QMessageBox::question(
            this, "Move files",
            QString("<p>Move %1 selected item(s) to %2?</p>").arg(names.size()).arg(dest.toHtmlEscaped()),
            QMessageBox::Yes | QMessageBox::Cancel, QMessageBox::Cancel) != QMessageBox::Yes)
        return;
    if (Locations::isUrl(dest))
        return transferToShare(names, dest, move);
    perform(move ? "move" : "copy", names, {}, dest);
}
void switchBranch() {
    if (mutation)
        return;
    auto repo = path;
    job({"--git", repo}, json({{"verb", "branches"}}), [=, this](QByteArray out) {
        if (path != repo || mutation)
            return;
        auto names = QString::fromUtf8(out).split('\n', Qt::SkipEmptyParts);
        names.removeAll(branchName);
        if (names.isEmpty()) {
            say("No other local branches");
            return;
        }
        bool ok = false;
        auto name = QInputDialog::getItem(this, "Switch Git branch",
                                          "Choose a local branch (requires a clean worktree)", names, 0,
                                          false, &ok);
        if (!ok || name.isEmpty())
            return;
        mutation = true;
        job(
            {"--git", repo}, json({{"verb", "switch"}, {"name", name}}),
            [this](auto) {
                mutation = false;
                load(true);
            },
            [this](auto msg) {
                mutation = false;
                problem(msg);
            });
    });
}
void gitMenu() {
    if (branchName.isEmpty() || !search.isEmpty()) {
        say("Open a Git working tree first");
        return;
    }
    QMenu m(this);
    fillGitMenu(m);
    m.exec(branch->mapToGlobal(QPoint(0, branch->height())));
}
void fillGitMenu(QMenu &m) {
    const auto names = selection();
    auto item = [&](QString text, QString verb) {
        bool write = verb == "stage" || verb == "unstage";
        m.addAction(text, this, [=, this] {
             if (write &&
                 QMessageBox::question(
                     this, "Git",
                     QString("%1 (%2 items, including folder contents)?").arg(text).arg(names.size())) !=
                     QMessageBox::Yes)
                 return;
             if (write && mutation)
                 return;
             if (write)
                 mutation = true;
             job(
                 {"--git", path}, json({{"verb", verb}, {"files", array(names)}}),
                 [=, this](auto out) {
                     if (write) {
                         mutation = false;
                         refreshGit();
                         say("Index updated");
                     } else
                         display(text, QString::fromUtf8(out));
                 },
                 [=, this](QString msg) {
                     if (write)
                         mutation = false;
                     problem(msg);
                 });
         })->setEnabled(!write || !names.isEmpty());
    };
    m.addAction("Switch local branch…", this, [this] { switchBranch(); });
    item("Recent commits", "log");
    item("Working changes", "diff");
    item("Staged changes", "staged");
    m.addSeparator();
    item("Stage selected", "stage");
    item("Unstage selected", "unstage");
    m.addSeparator();
    m.addAction("Refresh Git", this, [this] { refreshGit(); });
}
