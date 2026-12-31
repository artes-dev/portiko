// Window methods. Each navigation owns a generation so stale jobs cannot
// overwrite the active tab, including when a network directory is slow.
QAbstractItemView *active() {
    return static_cast<QAbstractItemView *>(views->currentWidget());
}
void view(bool icons) {
    views->setCurrentIndex(icons);
    gridBtn->setChecked(icons);
    zoomBar->setVisible(icons);
    wheelDelta = 0;
    listBtn->setChecked(!icons);
    prefs.setValue("grid", icons);
    active()->setFocus();
}
void toggleHidden() {
    hidden = !hidden;
    hiddenBtn->setChecked(hidden);
    prefs.setValue("hidden", hidden);
    load(true);
}
void togglePane() {
    pane->setVisible(pane->isHidden());
    peek->setChecked(!pane->isHidden());
    prefs.setValue("pane", !pane->isHidden());
    inspect();
}
void say(QString text) {
    notice->setText(fontMetrics().elidedText(text.simplified(), Qt::ElideRight, qMax(270, width() / 3)));
    notice->setToolTip(text.toHtmlEscaped());
}
void problem(QString text) {
    QMessageBox box(QMessageBox::Warning, "Bloodfile", "", QMessageBox::Ok, this);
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
    t->setStyleSheet("font-family:monospace;font-size:13px;");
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
QStringList pinned() {
    return prefs.value("pinned").toStringList();
}
void favorite(QString folder = {}) {
    if (folder.isEmpty())
        folder = path;
    auto a = pinned();
    if (!a.removeAll(folder))
        a << folder;
    prefs.setValue("pinned", a);
    sidebar();
    highlight();
}
void sidebar() {
    clearLayout(places);
    auto group = [&](QString title) {
        auto l = label("  " + title, "section");
        l->setFixedHeight(27);
        places->addWidget(l);
    };
    auto place = [&](QString sym, QString name, QString folder) {
        auto b = button(
            sym, fontMetrics().elidedText(name, Qt::ElideMiddle, 124), folder,
            [=, this] { navigate(folder); }, "sideBtn");
        b->setProperty("folder", folder);
        b->setCheckable(true);
        b->setFixedHeight(35);
        places->addWidget(b);
    };
    group("PLACES");
    place("home", "Home", home());
    using P = QStandardPaths;
    auto standard = [&](QString sym, QString title, P::StandardLocation type) {
        auto dir = P::writableLocation(type);
        if (!dir.isEmpty() && dir != home() && QDir(dir).exists())
            place(sym, title, dir);
    };
    standard("monitor", "Desktop", P::DesktopLocation);
    standard("download", "Downloads", P::DownloadLocation);
    standard("file", "Documents", P::DocumentsLocation);
    standard("image", "Pictures", P::PicturesLocation);
    standard("music", "Music", P::MusicLocation);
    standard("video", "Videos", P::MoviesLocation);
    if (!pinned().isEmpty()) {
        places->addSpacing(15);
        group("PINNED");
        for (auto item : pinned())
            place("pin", labelOf(item), item);
    }
    places->addSpacing(15);
    group("DRIVES");
    place("drive", "File System", "/");
    // Reading mountinfo avoids statvfs and probing remote devices.
    QFile mi("/proc/self/mountinfo");
    if (mi.open(QFile::ReadOnly)) {
        const auto mounts = mi.readAll().split('\n');
        for (auto l : mounts) {
            auto s = l.split(' ');
            if (s.size() < 8)
                continue;
            auto d = QString::fromUtf8(s[4]).replace("\\040", " ").replace("\\134", "\\");
            bool net = l.contains(" - fuse.rclone ") || l.contains(" - nfs") || l.contains(" - cifs ") ||
                       l.contains(" - fuse.sshfs ");
            if (net)
                place("cloud", labelOf(d), d);
        }
        for (auto l : mounts) {
            auto s = l.split(' ');
            if (s.size() < 8)
                continue;
            auto d = QString::fromUtf8(s[4]).replace("\\040", " ").replace("\\134", "\\");
            if ((d.startsWith("/mnt/") || d.startsWith("/media/") || d.startsWith("/run/media/")) &&
                l.contains(" - ") && l.contains(" /dev/"))
                place("drive", labelOf(d), d);
        }
    }
    places->addStretch();
}
void highlight() {
    pin->setChecked(pinned().contains(path));
    for (int i = 0; i < places->count(); i++) {
        if (auto b = qobject_cast<QPushButton *>(places->itemAt(i)->widget()))
            b->setChecked(b->property("folder").toString() == path);
    }
}
void crumbsForPath() {
    auto h = crumbs->layout();
    clearLayout(h);
    auto parts = path.split('/', Qt::SkipEmptyParts);
    auto add = [&](QString name, QString dest) {
        if (h->count()) {
            auto arrow = label("");
            arrow->setPixmap(icon("next", "#62748c").pixmap(13, 13));
            h->addWidget(arrow);
        }
        auto b = button(name == "/" ? "drive" : "",
                        name == "/" ? "" : fontMetrics().elidedText(name, Qt::ElideMiddle, 150), dest,
                        [=, this] { navigate(dest); });
        h->addWidget(b);
    };
    add("/", "/");
    QString current;
    for (int i = 0; i < parts.size(); ++i) {
        current += "/" + parts[i];
        if (i < parts.size() - 3) {
            if (i == parts.size() - 4)
                add("…", current);
            continue;
        }
        add(parts[i], current);
    }
    static_cast<QHBoxLayout *>(h)->addStretch();
}
Tab &tab() {
    return pages[tabs->currentIndex()];
}
void addTab(QString p) {
    Tab t;
    t.pos = 0;
    t.history.append({p, 0});
    pages.append(t);
    int idx = tabs->addTab(icon("folder", accent), labelOf(p));
    tabs->setCurrentIndex(idx);
    auto x = button("close", "", "Close tab", {});
    x->setFixedSize(23, 23);
    x->setIconSize({13, 13});
    connect(x, &QPushButton::clicked, this, [this, x] {
        for (int i = 0; i < tabs->count(); i++)
            if (tabs->tabButton(i, QTabBar::RightSide) == x) {
                closeTab(i);
                break;
            }
    });
    tabs->setTabButton(idx, QTabBar::RightSide, x);
}
void closeTab(int i) {
    if (pages.size() == 1) {
        close();
        return;
    }
    QSignalBlocker b(tabs);
    pages.removeAt(i);
    tabs->removeTab(i);
    activate();
}
void navigate(QString dest) {
    if (dest == "~")
        dest = home();
    else if (dest.startsWith("~/"))
        dest = home() + dest.mid(1);
    if (dest.startsWith("file://"))
        dest = QUrl(dest).toLocalFile();
    dest = QDir::cleanPath(QDir(path).absoluteFilePath(dest));
    Tab &t = tab();
    t.history[t.pos].scroll = active()->verticalScrollBar()->value();
    if (dest != path) {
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
    t.pos += n;
    activate();
}
void up() {
    navigate(QDir::cleanPath(path + "/.."));
}
void activate() {
    auto &t = tab();
    path = t.history[t.pos].path;
    tabs->setTabText(tabs->currentIndex(), labelOf(path).replace("&", "&&"));
    tabs->setTabToolTip(tabs->currentIndex(), path.toHtmlEscaped());
    back->setEnabled(t.pos > 0);
    forward->setEnabled(t.pos + 1 < t.history.size());
    updateAddress();
    highlight();
    search.clear();
    filter->clear();
    active()->setFocus();
    selectedAfter.clear();
    load(false, t.history[t.pos].scroll);
}
QStringList selection() {
    QStringList names;
    for (auto i : list->selectionModel()->selectedRows())
        names << i.data().toString();
    return names;
}
void selectNames(const QStringList &names, bool reveal = false) {
    if (names.isEmpty())
        return;
    QSet<QString> keys(names.begin(), names.end());
    QItemSelection matches;
    for (int i = 0; i < sorted.rowCount(); ++i) {
        auto idx = sorted.index(i, 0);
        if (keys.contains(idx.data().toString()))
            matches.select(idx, idx.siblingAtColumn(sorted.columnCount() - 1));
    }
    list->selectionModel()->select(matches, QItemSelectionModel::ClearAndSelect);
    if (reveal && !matches.empty())
        active()->scrollTo(matches.first().topLeft());
}
void counts() {
    int n = list->selectionModel()->selectedRows().size();
    info->setText(QString("%1 %2").arg(QLocale().toString(sorted.rowCount()),
                                       search.isEmpty() ? "items" : "matches") +
                  (n ? QString("    /    %1 selected").arg(n) : "") + (hidden ? "    /    Hidden on" : ""));
}
QProcess *job(QStringList args, QByteArray data, Reply success, std::function<void(QString)> failure = {},
              QString program = {}) {
    auto p = new QProcess(this);
    p->setProgram(program.isEmpty() ? bin : program);
    p->setArguments(args);
    auto env = QProcessEnvironment::systemEnvironment();
    env.remove("BLOODFILE_API_KEY");
    p->setProcessEnvironment(env);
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
            success(out);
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
void load(bool keep = false, int scroll = 0) {
    ++generation;
    reload.stop();
    cancel(scanner);
    cancel(gitStatus);
    auto gen = generation;
    if (keep)
        scroll = active()->verticalScrollBar()->value();
    if (!keep) {
        ++previewId;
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
    heading->setText(search.isEmpty() ? fontMetrics().elidedText(labelOf(path), Qt::ElideMiddle, 245)
                                      : "Search results");
    say("Reading…");
    auto flags = QString(hidden ? "h" : "") + (search.isEmpty() ? "" : "r");
    scanner = job(
        {"--scan", path, flags, search}, {},
        [=, this](QByteArray data) {
            scanner = nullptr;
            const bool reveal = !selectedAfter.isEmpty();
            auto names = reveal ? selectedAfter : selection();
            selectedAfter.clear();
            bool restoring = !names.isEmpty();
            files.replace(unpack(data));
            counts();
            if (restoring)
                selectNames(names, reveal);
            if (!reveal)
                active()->verticalScrollBar()->setValue(scroll);
            previewDelay.start();
            if (notice->text() == "Reading…")
                say(files.rows.isEmpty() ? "No items here"
                                         : (search.isEmpty() ? "Ctrl+K   Ask     ·     F4   Terminal"
                                                             : "Esc   Exit recursive search"));
            if (gen == generation)
                watcher.addPath(path);
        },
        [this](QString msg) {
            scanner = nullptr;
            say(msg);
            if (files.rows.isEmpty())
                info->setText("Unable to load");
        });
    if (!keep) {
        connect(scanner, &QProcess::readyReadStandardOutput, this, [this, p = scanner, gen] {
            if (gen == generation && files.rows.empty() && p->bytesAvailable() > 6500) {
                files.replace(unpack(p->peek(16384)));
                counts();
            }
        });
    }
    refreshGit();
}
void refreshGit() {
    cancel(gitStatus);
    gitStatus = job(
        {"--git", path}, json({{"verb", "status"}}),
        [this](QByteArray data) {
            gitStatus = nullptr;
            auto obj = QJsonDocument::fromJson(data).object();
            branchName = obj["branch"].toString();
            files.git(obj["changes"].toObject());
            bool on = !branchName.isEmpty() && search.isEmpty();
            list->setColumnHidden(1, !on || !prefs.value("gitColumn", true).toBool());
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
            list->setColumnHidden(1, true);
        });
}
void inspect() {
    int id = ++previewId;
    preview->clear();
    if (pane->isHidden())
        return;
    auto ids = list->selectionModel()->selectedRows();
    pic->clear();
    details->setToolTip({});
    pic->show();
    if (ids.size() != 1) {
        quint64 total = 0;
        for (auto i : ids) {
            auto &e = files.rows.at(sorted.mapToSource(i).row());
            if (e.kind == 0)
                total += e.size;
        }
        details->setText(ids.isEmpty()
                             ? "Select a file to inspect"
                             : QString("%1 items selected\n%2 in files").arg(ids.size()).arg(bytes(total)));
        return;
    }
    auto e = files.rows.at(sorted.mapToSource(ids.first()).row());
    pic->setPixmap(e.symbol().pixmap(68, 68));
    auto date = [](quint64 t) {
        return t ? QDateTime::fromSecsSinceEpoch(t).toString("yyyy-MM-dd HH:mm:ss")
                 : QString("Unavailable");
    };
    details->setText(e.name + "\n\n" + e.type() + (e.kind == 1 ? "" : "     " + bytes(e.size)) +
                     "\n\nModified    " + date(e.modified) + "\nCreated     " + date(e.created));
    if (e.kind != 0)
        return;
    const bool textPreview = prefs.value("textPreview", true).toBool();
    const quint64 imageLimit = prefs.value("imageLimit", 32).toUInt() * 1024ULL * 1024;
    if (!textPreview && !imageLimit)
        return;
    QString program;
    for (const auto &extension : inspectors) {
        if (extension.extensions.contains(e.ext()) && prefs.value(extension.setting, true).toBool()) {
            program = extension.program;
            break;
        }
    }
    const int limit = program.isEmpty() ? 32768 : DocumentView::MaxText;
    QString full = QDir(path).filePath(e.name);
    auto worker = new QFutureWatcher<QPair<QImage, QString>>(this);
    connect(worker, &QFutureWatcherBase::finished, this, [=, this] {
        worker->deleteLater();
        if (id != previewId)
            return;
        auto [image, text] = worker->result();
        if (!image.isNull())
            pic->setPixmap(QPixmap::fromImage(image).scaled(qMax(174, pane->width() - 35), 210,
                                                            Qt::KeepAspectRatio, Qt::SmoothTransformation));
        else if (!text.isEmpty()) {
            if (!program.isEmpty()) {
                pic->hide();
                details->setToolTip(details->text().toHtmlEscaped());
                details->setText(e.name + "   ·   " + bytes(e.size));
            }
            preview->present(text, program, e.size > quint64(limit));
        }
    });
    worker->setFuture(
        QtConcurrent::run([full, e, limit, textPreview, imageLimit]() -> QPair<QImage, QString> {
            if (e.size < imageLimit &&
                QStringList{"jpg", "jpeg", "png", "bmp", "gif", "webp"}.contains(e.ext())) {
                QImageReader r(full);
                r.setAutoTransform(true);
                auto size = r.size();
                if (size.isValid()) {
                    r.setScaledSize(size.scaled(650, 460, Qt::KeepAspectRatio));
                    return {r.read(), {}};
                }
            }
            if (!textPreview)
                return {};
            QFile f(full);
            if (!f.open(QIODevice::ReadOnly))
                return {};
            auto d = f.read(limit);
            if (d.contains('\0'))
                return {};
            return {{}, QString::fromUtf8(d)};
        }));
}
void closeEvent(QCloseEvent *event) override {
    if (mutation) {
        say("Wait for the file operation to finish");
        event->ignore();
        return;
    }
    if (pages.size() > 1 && prefs.value("confirmClose", false).toBool() &&
        QMessageBox::question(this, "Close window", QString("Close all %1 tabs?").arg(pages.size()),
                              QMessageBox::Yes | QMessageBox::Cancel,
                              QMessageBox::Cancel) != QMessageBox::Yes) {
        event->ignore();
        return;
    }
    if (prefs.value("startup").toString() == "restore") {
        QStringList folders;
        for (const auto &page : pages)
            folders << page.history[page.pos].path;
        prefs.setValue("session/folders", folders);
        prefs.setValue("session/active", tabs->currentIndex());
    }
    prefs.setValue("geometry", saveGeometry());
    cancel(scanner);
    cancel(gitStatus);
    stopLocal();
    event->accept();
}
