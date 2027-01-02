// Window methods. Each navigation owns a generation so stale jobs cannot
// overwrite the active tab, including when a network directory is slow.
QAbstractItemView *active() {
    if (network && views->currentWidget() == network)
        return network->tree;
    return static_cast<QAbstractItemView *>(views->currentWidget());
}
void setupTree(QTreeWidget *tree) {
    tree->installEventFilter(this);
    tree->viewport()->installEventFilter(this);
    connect(tree, &QTreeWidget::clicked, this, [this](const QModelIndex &idx) {
        if (idx.parent().isValid() && singleClick && QApplication::keyboardModifiers() == Qt::NoModifier)
            open(idx);
    });
    connect(tree, &QTreeWidget::doubleClicked, this, [this](const QModelIndex &idx) {
        if (idx.parent().isValid() && !singleClick)
            open(idx);
    });
    connect(tree, &QWidget::customContextMenuRequested, this, [this, tree](QPoint point) {
        const auto index = tree->indexAt(point);
        if (!index.parent().isValid())
            tree->clearSelection();
        else if (!tree->selectionModel()->isSelected(index))
            tree->selectionModel()->setCurrentIndex(index, QItemSelectionModel::ClearAndSelect |
                                                              QItemSelectionModel::Rows);
        menu(tree->viewport()->mapToGlobal(point));
    });
}
bool returnToGrid = false;
void switchView() {
    auto previous = views->currentWidget();
    const bool normal = previous == grid || previous == list;
    if ((normal && !specialView()) || (showingRecent() && previous == recent) ||
        (showingNetwork() && previous == network))
        return;
    if (previous == network) {
        network->stop();
        network->tree->clear();
    } else if (previous == recent) {
        recent->clear();
        recent->entries.clear();
        recent->visibleFiles = 0;
    } else {
        returnToGrid = previous == grid;
    }
    for (auto b : {gridBtn, listBtn, hiddenBtn, upButton, terminalButton})
        b->setEnabled(!specialView());
    if (!specialView())
        return view(returnToGrid);
    if (showingRecent() && !recent)
        setupRecent();
    if (showingNetwork() && !network)
        setupNetwork();
    views->setCurrentWidget(showingNetwork() ? static_cast<QWidget *>(network) : recent);
    gridBtn->setChecked(false);
    listBtn->setChecked(true);
    zoomBar->hide();
}
void view(bool icons) {
    if (specialView())
        return;
    if (!icons && active() == grid)
        thumbnails->reset();
    gridSurface(icons);
    views->setCurrentIndex(icons);
    gridBtn->setChecked(icons);
    zoomBar->setVisible(icons);
    wheelDelta = 0;
    listBtn->setChecked(!icons);
    if (!path.isEmpty())
        rememberView("grid", icons);
    active()->setFocus();
}
// Qt may defer the table layout until after the toolbar and status bar
// have painted. Finish it before restoring scroll or selection so those
// changes and the new rows can share one backing-store update.
void layoutDetails() {
    if (active() == list && list->isVisible()) {
        list->doItemsLayout();
        list->viewport()->update();
    }
}
void refilter(const QString &text) {
    if (showingNetwork())
        return presentNetwork(0);
    if (showingRecent())
        return presentRecent(recent->entries, 0);
    ++previewId;
    auto selection = list->selectionModel();
    const auto current = sorted.mapToSource(selection->currentIndex());
    auto selected = selection->selectedRows();
    for (auto &row : selected)
        row = sorted.mapToSource(row);
    sorted.filter(text, hidden);
    layoutDetails();
    QItemSelection remaining;
    for (auto row : selected) {
        if (const auto idx = sorted.mapFromSource(row); idx.isValid())
            remaining.select(idx, idx.siblingAtColumn(sorted.columnCount() - 1));
    }
    if (!remaining.isEmpty())
        selection->select(remaining, QItemSelectionModel::ClearAndSelect);
    if (current.isValid())
        selection->setCurrentIndex(sorted.mapFromSource(current), QItemSelectionModel::NoUpdate);
    counts();
    previewDelay.start();
}
void updateHidden() {
    if (!search.isEmpty() || scanner || reload.isActive() || !watcher.directories().contains(path)) {
        load(true);
        return;
    }
    const int scroll = active()->verticalScrollBar()->value();
    ++generation;
    if (sorted.toggleDotfiles(hidden)) {
        ++previewId;
        if (files.rows.hasHidden())
            layoutDetails();
        counts();
        previewDelay.start();
    } else {
        refilter(filter->text());
    }
    active()->verticalScrollBar()->setValue(scroll);
    if (notice->text() == "No items here" || notice->text().isEmpty())
        say(sorted.rowCount() ? "" : "No items here");
}
void toggleHidden() {
    if (specialView())
        return;
    hidden = !hidden;
    hiddenBtn->setChecked(hidden);
    rememberView("hidden", hidden);
    updateHidden();
}
void togglePane() {
    showInspector(pane->isHidden());
    if (!owner && !other)
        prefs.setValue("pane", !pane->isHidden());
    inspect();
}
void say(QString text) {
    notice->setText(fontMetrics().elidedText(text.simplified(), Qt::ElideRight, qMax(270, width() / 3)));
    notice->setToolTip(text.toHtmlEscaped());
}
void problem(QString text) {
    QMessageBox box(QMessageBox::Warning, "Portiko", "", QMessageBox::Ok, this);
    box.setTextFormat(Qt::PlainText);
    box.setText(text.left(2000));
    box.exec();
}
void display(QString title, QString content) {
    QDialog dlg(this);
    dlg.setWindowTitle(title);
    dlg.resize(780, 520);
    auto v = column(&dlg, 16);
    auto t = new QPlainTextEdit;
    t->setReadOnly(true);
    t->setFont(QFontDatabase::systemFont(QFontDatabase::FixedFont));
    t->setPlainText(content.isEmpty() ? "No output" : content);
    v->addWidget(t);
    auto r = row();
    v->addLayout(r);
    r->addStretch();
    r->addWidget(
        button("", "Copy", "Copy output", [=] { QApplication::clipboard()->setText(content); }, "outline"));
    r->addWidget(button("", "Done", "Close", [&] { dlg.accept(); }, "primary"));
    dlg.exec();
}
void clearLayout(QLayout *h) {
    while (auto item = h->takeAt(0)) {
        if (auto w = item->widget()) {
            w->hide();
            w->deleteLater();
        }
        delete item;
    }
}
#include "kio.hpp"
void crumbsForPath() {
    auto h = static_cast<QHBoxLayout *>(crumbs->layout());
    if (compact || !remote.isEmpty()) {
        crumbButtons.clear();
        clearLayout(h);
        const auto folder = currentFolder();
        if (!compact) {
            QStringList parents;
            auto url = remote;
            while (parents.size() < 2) {
                auto up = Locations::parent(url);
                if (up == url)
                    break;
                parents.prepend(up);
                url = up;
            }
            for (const auto &parent : parents) {
                h->addWidget(button(
                    "", fontMetrics().elidedText(labelOf(parent), Qt::ElideMiddle, 88), parent,
                    [this, parent] { navigate(parent); }, "crumb"));
                h->addWidget(label("/", "meta"));
            }
        }
        auto current = button(showingRecent() ? "recent" : showingNetwork() ? "network" : remote.isEmpty() ? "" : "cloud",
                              fontMetrics().elidedText(labelOf(folder), Qt::ElideMiddle, 118), folder,
                              [this] { editPath(); });
        current->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
        h->addWidget(current);
        return;
    }
    const bool underHome = path == home() || path.startsWith(home() + "/");
    const auto parts = path.mid(underHome ? home().size() : 0).split('/', Qt::SkipEmptyParts);
    const int keep = crumbs->width() < 235 ? 1 : crumbs->width() < 350 ? 2 : 3;
    const int count = 1 + qMin<int>(parts.size(), keep + 1);

    // Once the breadcrumb strip is full, most moves only change labels and
    // targets. Keep the buttons, focus state and polished style in place.
    if (count != crumbButtons.size()) {
        crumbButtons.clear();
        clearLayout(h);
        for (int i = 0; i < count; ++i) {
            if (i > 0)
                h->addWidget(label("/", "meta"));
            auto b = button(i ? "" : "home", "", "", {});
            connect(b, &QPushButton::clicked, this, [this, b] {
                const auto dest = b->property("destination").toString();
                if (dest == path)
                    editPath();
                else
                    navigate(dest);
            });
            b->setObjectName(i == count - 1 ? "currentCrumb" : "crumb");
            b->setSizePolicy(QSizePolicy::Maximum, QSizePolicy::Preferred);
            b->setStyleSheet("QPushButton {padding: 1px 3px;}");
            if (i == count - 1) {
                auto f = b->font();
                f.setBold(true);
                b->setFont(f);
            }
            crumbButtons.append(b);
            h->addWidget(b);
        }
        h->addStretch();
    }
    int index = 0;
    auto set = [&](QString name, const QString &dest) {
        auto b = crumbButtons.at(index++);
        if (b->property("destination") != dest) {
            b->setProperty("destination", dest);
            b->setToolTip(dest.toHtmlEscaped());
            b->setAccessibleName(dest);
        }
        int budget = qBound(30, crumbs->width() / 5, 126);
        if (index == count) {
            int room = crumbs->width() - 46;
            for (int i = 0; i < h->count() - 2; ++i)
                room -= h->itemAt(i)->sizeHint().width() + 1;
            budget = qMax(38, room);
        }
        b->setText(fontMetrics().elidedText(name, Qt::ElideMiddle, budget).replace("&", "&&"));
    };
    auto root = crumbButtons.first();
    const auto symbol = underHome ? "home" : "drive";
    if (root->property("bfSymbol").toString() != symbol) {
        root->setIcon(icon(symbol));
        root->setProperty("bfSymbol", symbol);
    }
    set(underHome && crumbs->width() > 260 ? "Home" : "", underHome ? home() : "/");
    QString current = underHome ? home() : QString();
    for (int i = 0; i < parts.size(); ++i) {
        current += "/" + parts[i];
        if (i < parts.size() - keep) {
            if (i == parts.size() - keep - 1)
                set("…", current);
            continue;
        }
        set(parts[i], current);
    }
}
Tab &tab() {
    return pages[tabs->currentIndex()];
}
void addTab(QString p) {
    p = Locations::normalize(publicLocation(p));
    const bool invalid = p.isEmpty();
    if (invalid)
        p = home();
    Tab t;
    t.pos = 0;
    t.history.append({p, 0});
    pages.append(t);
    int idx = tabs->addTab(icon("folder", accent), labelOf(p));
    tabs->setCurrentIndex(idx);
    tabStrip->setVisible(tabs->count() > 1);
    if (invalid)
        say("Invalid location. Use a URL without a password.");
}
void closeTab(int i) {
    if (pages.size() == 1) {
        if (owner)
            owner->closeSplit();
        else if (other)
            closeSplit(true);
        else
            close();
        return;
    }
    QSignalBlocker b(tabs);
    pages.removeAt(i);
    tabs->removeTab(i);
    tabStrip->setVisible(tabs->count() > 1);
    activate();
}
void navigate(QString dest) {
    if (dest == "~")
        dest = home();
    else if (dest.startsWith("~/"))
        dest = home() + dest.mid(1);
    if (Locations::isUrl(dest)) {
        dest = Locations::normalize(dest);
        if (dest.isEmpty()) {
            location->setText(currentFolder());
            say("Invalid location. Use a URL without a password.");
            return;
        }
    } else if (!remote.isEmpty() && QDir::isRelativePath(dest)) {
        dest = Locations::child(remote, dest);
    } else {
        dest = publicLocation(QDir::cleanPath(QDir(path).absoluteFilePath(dest)));
    }
    Tab &t = tab();
    t.history[t.pos].scroll = active()->verticalScrollBar()->value();
    if (dest != currentFolder()) {
        t.history.resize(++t.pos);
        t.history.append({dest, 0});
    }
    activate();
}
void travel(int n) {
    auto &t = tab();
    if (t.pos + n < 0 || t.pos + n >= t.history.size())
        return;
    t.history[t.pos].scroll = active()->verticalScrollBar()->value();
    auto opposite = n < 0 ? forward : back;
    const bool wasDisabled = !opposite->isEnabled();
    t.pos += n;
    activate();
    // Resolve the newly enabled history icon while the local worker is
    // scanning. The first paint can then use the desktop theme's cache.
    if (scanner && wasDisabled && opposite->isEnabled() && opposite->isVisible())
        opposite->icon().pixmap(opposite->iconSize(), opposite->devicePixelRatioF());
    // Allow a fast scan one millisecond to avoid painting an empty view.
    // Slower folders finish asynchronously as usual.
    if (scanner)
        scanner->waitForFinished(1);
}
void up() {
    if (specialView())
        return;
    navigate(remote.isEmpty() ? QDir::cleanPath(path + "/..") : Locations::parent(remote));
}
void activate() {
    auto &t = tab();
    const auto folder = t.history[t.pos].path;
    remote = Locations::isUrl(folder) ? folder : QString();
    path = remote.isEmpty() ? folder : QString();
    auto snapshot = !startupScan && !path.isEmpty() ? folderCache().lookup(path) : std::nullopt;
    if (!startupScan && !snapshot && !path.isEmpty() && QDir::isAbsolutePath(path))
        startupScan = startListing(path, this);
    if (tabs->count() > 1) {
        for (int i = 0; i < tabs->count(); ++i) {
            const auto &url = pages[i].history[pages[i].pos].path;
            const auto symbol = url == RecentTree::location ? "recent" : url == Network::location ? "network" : "folder";
            tabs->setTabIcon(i, icon(symbol, i == tabs->currentIndex() ? accent : iconInk));
        }
    }
    tabs->setTabText(tabs->currentIndex(), labelOf(folder).replace("&", "&&"));
    tabs->setTabToolTip(tabs->currentIndex(), folder.toHtmlEscaped());
    back->setEnabled(t.pos > 0);
    forward->setEnabled(t.pos + 1 < t.history.size());
    search.clear();
    {
        QSignalBlocker block(filter);
        filter->clear();
    }
    selectedAfter.clear();
    load(false, t.history[t.pos].scroll, snapshot);
    updateAddress();
    highlight();
    clearFilter->setVisible(false);
    active()->setFocus();
}
QStringList selection() {
    if (showingNetwork()) {
        const auto url = network->selected();
        return url.isEmpty() ? QStringList{} : QStringList{url};
    }
    if (showingRecent())
        return recent->paths();
    QStringList names;
    for (auto i : list->selectionModel()->selectedRows())
        names << i.data().toString();
    return names;
}
bool selectNames(const QStringList &names, bool reveal = false, bool requireAll = false) {
    if (names.isEmpty())
        return false;
    QSet<QString> keys(names.begin(), names.end());
    QItemSelection matches;
    for (int i = 0; i < sorted.rowCount(); ++i) {
        auto idx = sorted.index(i, 0);
        if (keys.contains(idx.data().toString()))
            matches.select(idx, idx.siblingAtColumn(sorted.columnCount() - 1));
    }
    if (requireAll && matches.size() != keys.size())
        return false;
    list->selectionModel()->select(matches, QItemSelectionModel::ClearAndSelect);
    if (reveal && !matches.empty())
        active()->scrollTo(matches.first().topLeft());
    return !matches.empty();
}
void counts() {
    if (showingNetwork()) {
        info->setText(QString("%1 network location%2").arg(network->visibleCount)
                          .arg(network->visibleCount == 1 ? "" : "s"));
        info->setToolTip(info->text());
        return;
    }
    if (showingRecent()) {
        auto text = QString("%1 recent file%2").arg(recent->visibleFiles).arg(recent->visibleFiles == 1 ? "" : "s");
        const int selected = recent->selectedItems().size();
        if (selected)
            text += QString("   ·   %1 selected").arg(selected);
        info->setText(text);
        info->setToolTip(text);
        return;
    }
    const auto indexes = list->selectionModel()->selectedRows();
    QStringList stats{QLocale().toString(sorted.rowCount()) +
                      (search.isEmpty() ? sorted.rowCount() == 1 ? " item" : " items" : " matches")};
    if (!indexes.isEmpty()) {
        stats << QString("%1 selected").arg(indexes.size());
        quint64 size = 0;
        bool regular = false;
        for (const auto &index : indexes) {
            const auto &entry = files.rows.at(sorted.mapToSource(index).row());
            if (entry.kind == 0) {
                size += entry.size;
                regular = true;
            }
        }
        if (regular)
            stats << bytes(size);
    }
    if (hidden)
        stats << "Hidden on";
    info->setText(stats.join("   ·   "));
    info->setToolTip(info->text());
}
QProcess *job(QStringList args, QByteArray data, Reply success, std::function<void(QString)> failure = {},
              QString program = {}, int searchWatch = -1) {
    const bool started = startupScan && program.isEmpty() && startupScan->arguments() == args &&
                         startupScan->state() != QProcess::NotRunning;
    auto p = started ? std::exchange(startupScan, nullptr) : new QProcess(this);
    if (!started) {
        p->setProgram(program.isEmpty() ? bin : program);
        p->setArguments(args);
        if (searchWatch >= 0)
            p->setChildProcessModifier([searchWatch] { ::dup2(searchWatch, STDIN_FILENO); });
    }
    auto finish = [=, this](bool ok) {
        if (p->property("done").toBool())
            return;
        p->setProperty("done", true);
        auto msg = QString::fromUtf8(p->readAllStandardError()).trimmed();
        auto out = p->readAllStandardOutput();
        p->deleteLater();
        if (p->property("cancelled").toBool())
            return;
        if (ok) {
            if (!msg.isEmpty())
                say(msg);
            success(std::move(out));
        } else {
            if (msg.isEmpty())
                msg = p->errorString();
            if (failure)
                failure(msg);
            else
                problem(msg);
        }
    };
    connect(p, &QProcess::finished, this,
            [=](int code, QProcess::ExitStatus st) { finish(!code && st == QProcess::NormalExit); });
    connect(p, &QProcess::errorOccurred, this, [=](auto e) {
        if (e == QProcess::FailedToStart)
            finish(false);
    });
    if (started)
        return p;
    p->start();
    if (!data.isEmpty())
        p->write(data);
    p->closeWriteChannel();
    return p;
}
void cancel(QProcess *&p) {
    if (p) {
        p->setProperty("cancelled", true);
        p->kill();
        p = nullptr;
    }
}
void load(bool keep = false, int scroll = 0, const std::optional<FolderCache::Snapshot> &snapshot = {}) {
    ++generation;
    connecting = false;
    reload.stop();
    gitDelay.stop();
    cancel(scanner);
    cancelSearch();
    cancel(gitStatus);
    auto gen = generation;
    if (keep || (searchIndex && (searchIndex->root != path || !remote.isEmpty())))
        searchIndex.reset();
    if (keep)
        scroll = active()->verticalScrollBar()->value();
    switchView();
    if (!keep) {
        ++previewId;
        if (!files.rows.isEmpty())
            files.replace({});
        inspect();
        files.git({});
        branch->hide();
        list->setColumnHidden(1, true);
        branchName.clear();
    }
    if (!watcher.directories().isEmpty())
        watcher.removePaths(watcher.directories());
    files.base = path;
    thumbnails->network = !remote.isEmpty() || Mounts::slow(path);
    newButton->setEnabled(!readOnlyLocation());
    if (keep || !remote.isEmpty())
        say("Reading…");
    else if (!notice->text().isEmpty())
        say("");
    if (showingRecent())
        return loadRecent(scroll);
    if (showingNetwork())
        return loadNetwork(scroll);
    // A plain listing includes dotfiles so changing visibility is a local projection.
    // Recursive search still prunes hidden subtrees in the worker.
    const QString query = search.isEmpty() ? filter->text() : QString();
    if (keep && hidden != sorted.showHidden)
        refilter(query);
    else
        sorted.filter(query, hidden);
    if (snapshot) {
        snapshot->restore(sorted);
        publishListing(snapshot->rows, scroll);
        gitDelay.start();
        return;
    }
    if (!remote.isEmpty() && path.isEmpty()) {
        connecting = true;
        counts();
        say("Connecting…");
        // A server root lists shares. Mounting that root can return a FUSE
        // path that cannot be opened even when KIO can enumerate the server.
        if (virtualArchive() || (Network::server(remote) && !kioClient().isEmpty())) {
            listVirtual(scroll);
            return;
        }
        mountLocation(
            remote,
            [this, gen, keep, scroll](QString mounted, QString error, bool unavailable) {
                if (gen != generation)
                    return;
                connecting = false;
                if (mounted.isEmpty()) {
                    if (!kioClient().isEmpty() && (unavailable || QUrl(remote).host().isEmpty())) {
                        listVirtual(scroll);
                        return;
                    }
                    info->setText("Unable to connect");
                    say(error);
                    return;
                }
                path = files.base = mounted;
                newButton->setEnabled(!readOnlyLocation());
                say("Reading…");
                scanFolder(keep, scroll, gen);
            }, true);
        return;
    }
    scanFolder(keep, scroll, gen);
}
void revealAfterNavigation(const QString &name) {
    if (scanner || connecting || searching)
        selectedAfter = {name};
    else
        selectNames({name}, true);
}
void publishListing(DirectoryRows rows, int scroll) {
    const bool reveal = !selectedAfter.isEmpty();
    auto names = reveal ? selectedAfter : selection();
    selectedAfter.clear();
    bool restoring = !names.isEmpty();
    files.replace(std::move(rows));
    layoutDetails();
    counts();
    if (restoring)
        selectNames(names, reveal);
    if (!reveal)
        active()->verticalScrollBar()->setValue(scroll);
    previewDelay.start();
    if (notice->text() == "Reading…" || notice->text() == "Refreshing…" ||
        (notice->text().isEmpty() && (!sorted.rowCount() || !search.isEmpty())))
        say(sorted.rowCount() == 0 ? "No items here"
                                   : (search.isEmpty() ? "" : "Esc   Exit recursive search"));
    if (!thumbnails->network)
        watcher.addPath(path);
}
void showRemotePreview(const QString &key, int scroll) {
    if (auto snapshot = folderCache().preview(key)) {
        snapshot->restore(sorted);
        files.replace(snapshot->rows);
        layoutDetails();
        counts();
        active()->verticalScrollBar()->setValue(scroll);
        say("Refreshing…");
    }
}
void scanFolder(bool keep, int scroll, int gen) {
    const bool network = thumbnails->network;
    const auto key = currentFolder();
    if (network && !keep && search.isEmpty())
        showRemotePreview(key, scroll);
    const quint64 ticket = !search.isEmpty() || network ? 0 :
        startupScan ? startupScan->property("watchTicket").toULongLong() : folderCache().begin(path);
    QString flags = search.isEmpty() ? (network ? "hn" : "h") : hidden ? "hr" : "r";
    std::shared_ptr<SearchIndex> building;
    if (!search.isEmpty() && !network) {
        if (!keep && tryIndex(gen, scroll))
            return;
        searchIndex.reset();
        building = std::make_shared<SearchIndex>(path, hidden);
        if (building->fd >= 0)
            flags += 'i';
        else
            building.reset();
        if (!keep)
            previewSearch(gen);
    }
    scanner = job(
        {"--scan", path, flags, search}, {},
        [=, this](QByteArray data) {
            scanner = nullptr;
            if (building && building->splitReply(data)) {
                searchIndex = building;
                QTimer::singleShot(120000, this, [this, weak = std::weak_ptr<SearchIndex>(building)] {
                    if (searchIndex == weak.lock())
                        searchIndex.reset();
                });
            }
            publishListing(unpack(data), scroll);
            folderCache().publish(ticket, sorted);
            if (network && search.isEmpty())
                folderCache().rememberPreview(key, sorted);
            // Keep remote Git metadata traffic out of the critical path.
            if (network && remote.isEmpty())
                gitDelay.start();
        },
        [this, gen, network, key, scroll](QString msg) {
            scanner = nullptr;
            if (network) {
                folderCache().forgetPreview(key);
                files.replace({});
            }
            if (!remote.isEmpty()) {
                auto failed = path;
                msg.replace(path, remote);
                path.clear();
                files.base.clear();
                files.replace({});
                newButton->setEnabled(false);
                // Some FUSE workers defer access checks until opendir.
                if (search.isEmpty() && QUrl(remote).scheme() == "smb" &&
                    (msg.endsWith("(errno 13)") || msg.endsWith("(errno 1)")) &&
                    !kioClient().isEmpty())
                    return listVirtual(scroll, true);
                // A URL can name a document. Reveal it without auto-launching a downloaded file.
                if (Locations::parent(remote) != remote && search.isEmpty()) {
                    auto check = new QFutureWatcher<bool>(this);
                    connect(check, &QFutureWatcherBase::finished, this, [this, check, failed, gen] {
                        check->deleteLater();
                        if (gen != generation || !check->result())
                            return;
                        tab().history[tab().pos].path = Locations::parent(remote);
                        activate();
                        selectedAfter = {QFileInfo(failed).fileName()};
                    });
                    check->setFuture(QtConcurrent::run([failed] { return QFileInfo(failed).isFile(); }));
                }
            }
            say(msg);
            if (files.rows.isEmpty())
                info->setText("Unable to load");
        }, {}, building ? building->fd : -1);
    if (!keep) {
        // A quick local read should publish one sorted model. For slower
        // scans, retain the incremental preview even if the pipe goes quiet.
        QTimer::singleShot(32, scanner, [this, p = scanner, gen] {
            if (gen != generation || p != scanner)
                return;
            if (notice->text().isEmpty())
                say("Reading…");
            auto preview = [this, p, gen] {
                if (gen == generation && p == scanner && files.rows.isEmpty() && p->bytesAvailable() > (thumbnails->network ? 25 : 6500)) {
                    files.replace(unpack(p->peek(16384)));
                    counts();
                }
            };
            connect(p, &QProcess::readyReadStandardOutput, this, preview);
            preview();
        });
    }
    // Prioritize listing the new directory and coalesce rapid navigation.
    // An explicit refresh still runs immediately.
    if (!network && !path.isEmpty())
        gitDelay.start();
}
void refreshGit() {
    gitDelay.stop();
    cancel(gitStatus);
    if (!remote.isEmpty() || path.isEmpty())
        return;
    gitStatus = job(
        {"--git", path}, json({{"verb", "status"}}),
        [this](QByteArray data) {
            gitStatus = nullptr;
            auto obj = QJsonDocument::fromJson(data).object();
            const bool hadBranch = !branchName.isEmpty();
            branchName = obj["branch"].toString();
            files.git(obj["changes"].toObject());
            bool on = !branchName.isEmpty() && search.isEmpty();
            if (hadBranch || on)
                updateColumns();
            branch->setVisible(on);
            branch->setToolTip(obj["summary"].toString().toHtmlEscaped());
            branch->setText("  " +
                            fontMetrics().elidedText(branchName, Qt::ElideMiddle, 165).replace("&", "&&") +
                            (files.changes.isEmpty() ? "" : QString("  · %1").arg(files.changes.size())));
        },
        [this](QString) {
            gitStatus = nullptr;
            branchName.clear();
            branch->hide();
            files.git({});
            updateColumns();
        });
}
void stopPaneWork() {
    // A closed window can outlive its last visible frame. A directory
    // change must not restart the scanner after we cancel it.
    ++generation;
    ++previewId;
    reload.stop();
    gitDelay.stop();
    previewDelay.stop();
    if (!watcher.directories().isEmpty())
        watcher.removePaths(watcher.directories());
    searchIndex.reset();
    stopPlayback();
    cancel(photoWorker);
    cancel(pdfWorker);
    cancel(scanner);
    cancelSearch();
    cancel(gitStatus);
}
void closeEvent(QCloseEvent *event) override {
    if (mutation || (other && other->mutation)) {
        say("Wait for the file operation to finish");
        event->ignore();
        return;
    }
    const int count = pages.size() + (other ? other->pages.size() : 0);
    if (count > 1 && prefs.value("confirmClose", false).toBool() &&
        QMessageBox::question(this, "Close window", QString("Close all %1 tabs?").arg(count),
                              QMessageBox::Yes | QMessageBox::Cancel,
                              QMessageBox::Cancel) != QMessageBox::Yes) {
        event->ignore();
        return;
    }
    if (prefs.value("startup").toString() == "restore") {
        QStringList folders;
        for (const auto &page : pages)
            folders << page.history[page.pos].path;
        if (other)
            for (const auto &page : other->pages)
                folders << page.history[page.pos].path;
        prefs.setValue("session/folders", folders);
        prefs.setValue("session/active", tabs->currentIndex());
    }
    if (other)
        other->stopPaneWork();
    flushView();
    stopPaneWork();
    prefs.setValue("geometry", saveGeometry());
    event->accept();
}
