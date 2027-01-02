// The recent list is a virtual, read-only location in ordinary tab history.
RecentTree *recent = nullptr;
bool returnToGrid = false;
bool showingRecent() const { return remote == RecentTree::location; }

// Keep reads behind any pending record/forget so a quick trip back to
// Recent Files shows the latest change. Ordinary browsing starts no worker.
static QThreadPool *recentJobs() {
    struct Queue : QThreadPool {
        Queue() { setMaxThreadCount(1); }
    };
    static Queue pool;
    return &pool;
}
void rememberFile(const QString &file) {
    if (!prefs.value("recentFiles", true).toBool())
        return;
    recentJobs()->start([file] { Recent::record(file); });
    refreshRecent();
}
void refreshRecent() {
    auto host = owner ? owner : this;
    for (auto pane : {host, host->other})
        if (pane && pane->showingRecent())
            pane->load(true);
}
void changeRecent(QStringList remove = {}) {
    if (remove.isEmpty() &&
        QMessageBox::question(this, "Clear Recent Files",
                              "Clear the list in Portiko? This leaves files and other applications’ "
                              "history untouched.",
                              QMessageBox::Yes | QMessageBox::Cancel, QMessageBox::Cancel) != QMessageBox::Yes)
        return;
    auto job = new QFutureWatcher<bool>(this);
    connect(job, &QFutureWatcherBase::finished, this, [this, job] {
        job->deleteLater();
        if (!job->result())
            return problem("Could not update the recent files list.");
        refreshRecent();
    });
    job->setFuture(QtConcurrent::run(recentJobs(), [remove] {
        return remove.isEmpty() ? Recent::clear() : Recent::forget(remove);
    }));
}
void recentMenu(QMenu &menu) {
    const auto paths = recent->paths();
    if (paths.size() == 1) {
        const auto file = paths.first();
        menu.addAction(QIcon::fromTheme("document-open"), "Open\tEnter", this, [this, file] { openFile(file); });
        menu.addAction("Open With…", this, [this, file] { openWith(file); });
        menu.addAction(icon("folder"), "Open Containing Folder", this, [this, file] {
            const QFileInfo info(file);
            navigate(info.absolutePath());
            revealAfterNavigation(info.fileName());
        });
        menu.addSeparator();
    }
    if (!paths.isEmpty()) {
        menu.addAction(icon("copy"), "Copy\tCtrl+C", this, [this] { copy(false); });
        menu.addAction(icon("link"), "Copy Location\tCtrl+Shift+C", this, [this, paths] { copyLocation(paths); });
        menu.addAction("Properties\tAlt+Enter", this, [this, paths] { properties(paths); });
        menu.addSeparator();
        menu.addAction("Remove from Recent Files", this, [this, paths] { changeRecent(paths); });
    } else {
        menu.addAction(icon("refresh"), "Refresh\tF5", this, [this] { load(true); });
        menu.addAction("Clear Recent Files…", this, [this] { changeRecent(); })
            ->setEnabled(!recent->entries.isEmpty());
    }
}
void recentMode(bool show) {
    if (show == (recent && active() == recent))
        return;
    for (auto b : {gridBtn, listBtn, hiddenBtn, upButton, terminalButton})
        b->setEnabled(!show);
    if (!show) {
        view(returnToGrid);
        recent->clear();
        recent->entries.clear();
        recent->visibleFiles = 0;
        return;
    }
    if (!recent) {
        recent = new RecentTree;
        views->addWidget(recent);
        recent->installEventFilter(this);
        recent->viewport()->installEventFilter(this);
        connect(recent, &QTreeWidget::itemSelectionChanged, this, [this] {
            if (!showingRecent())
                return;
            ++previewId;
            if (playback && !inspectedIndex().isValid())
                stopPlayback();
            counts();
            previewDelay.start();
        });
        connect(recent, &QTreeWidget::clicked, this, [this](const QModelIndex &idx) {
            if (idx.parent().isValid() && singleClick && QApplication::keyboardModifiers() == Qt::NoModifier)
                open(idx);
        });
        connect(recent, &QTreeWidget::doubleClicked, this, [this](const QModelIndex &idx) {
            if (idx.parent().isValid() && !singleClick)
                open(idx);
        });
        connect(recent, &QWidget::customContextMenuRequested, this, [this](QPoint pt) {
            const auto idx = recent->indexAt(pt);
            if (!idx.parent().isValid())
                recent->clearSelection();
            else if (!recent->selectionModel()->isSelected(idx))
                recent->selectionModel()->setCurrentIndex(idx, QItemSelectionModel::ClearAndSelect |
                                                                 QItemSelectionModel::Rows);
            menu(recent->viewport()->mapToGlobal(pt));
        });
    }
    returnToGrid = active() == grid;
    views->setCurrentWidget(recent);
    gridBtn->setChecked(false);
    listBtn->setChecked(true);
    zoomBar->hide();
}
void presentRecent(QList<Recent::Item> items, int scroll) {
    recent->showEntries(std::move(items), filter->text(), prefs.value("recentFiles", true).toBool());
    recent->verticalScrollBar()->setValue(scroll);
    counts();
    inspect();
}
void loadRecent(int scroll) {
    if (!prefs.value("recentFiles", true).toBool()) {
        say("");
        return presentRecent({}, 0);
    }
    auto job = new QFutureWatcher<QList<Recent::Item>>(this);
    connect(job, &QFutureWatcherBase::finished, this, [this, job, scroll, gen = generation] {
        job->deleteLater();
        if (gen != generation || !showingRecent())
            return;
        say("");
        presentRecent(job->result(), scroll);
    });
    job->setFuture(QtConcurrent::run(recentJobs(), [] { return Recent::load(); }));
}
