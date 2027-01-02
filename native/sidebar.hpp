using Place = Sidebar::Place;
QStringList pinned() {
    return prefs.value("pinned").toStringList();
}
void favorite(QString folder = {}) {
    if (folder.isEmpty())
        folder = currentFolder();
    else
        folder = publicLocation(folder);
    if (owner) {
        owner->favorite(folder);
        return;
    }
    auto items = pinned();
    Place entry("Pinned", {}, "pin", folder);
    if (items.removeAll(folder))
        prefs.remove("sidebar/entries/" + entry.id);
    else {
        items << folder;
        prefs.remove("sidebar/sections/Pinned");
    }
    prefs.setValue("pinned", items);
    sidebar();
}

static QList<Place> driveEntries(const QByteArray &snapshot, const Devices::Snapshot &info = {}) {
    return Sidebar::driveEntries(snapshot, labelOf, info);
}
QList<Place> drives() const {
    QFile file("/proc/self/mountinfo");
    return driveEntries(file.open(QFile::ReadOnly) ? file.readAll() : QByteArray{}, detection);
}

Devices::Snapshot detection = owner ? Devices::Snapshot{} : Devices::localLabels();
QFileSystemWatcher *labelWatcher = nullptr;
KdePlaces::Shares networkPlaces;
KdePlaces::Watcher *placesWatcher = nullptr;
QTimer driveRefresh;
int driveRequest = 0;
QStringList knownMounts;
void refreshDrives(bool explicitRequest = false) {
    if (explicitRequest && placesWatcher)
        placesWatcher->refresh(networkPlaces);
    Devices::discover(
        this, [this, request = ++driveRequest, explicitRequest](Devices::Snapshot next, QString error) {
            if (request != driveRequest)
                return;
            if (!error.isEmpty()) {
                if (explicitRequest)
                    say("UDisks2 is unavailable. " + error);
                if (!labelWatcher) {
                    labelWatcher = new QFileSystemWatcher(this);
                    connect(labelWatcher, &QFileSystemWatcher::directoryChanged, this,
                            [this] { driveRefresh.start(); });
                }
                // The by-label directory disappears when the last label is removed.
                for (const auto &dir : {QString("/dev/disk"), Devices::labelDirectory})
                    if (!labelWatcher->directories().contains(dir))
                        labelWatcher->addPath(dir);
                next = Devices::localLabels();
            } else if (labelWatcher) {
                labelWatcher->deleteLater();
                labelWatcher = nullptr;
            }
            QStringList ids;
            for (const auto &drive : drives())
                ids << drive.mountId << drive.otherFolders;
            if (explicitRequest || knownMounts != ids || next != detection) {
                detection = std::move(next);
                sidebar();
            }
        });
}
void watchDrives() {
    driveRefresh.setSingleShot(true);
    driveRefresh.setInterval(200);
    connect(&driveRefresh, &QTimer::timeout, this, [this] { refreshDrives(); });
    // Linux signals POLLPRI for changes to the mount table, including FUSE
    // and CIFS mounts created by tools outside UDisks.
    auto events = new QFile("/proc/self/mountinfo", this);
    if (events->open(QIODevice::ReadOnly)) {
        auto notifier = new QSocketNotifier(events->handle(), QSocketNotifier::Exception, events);
        connect(notifier, &QSocketNotifier::activated, this, [this] { driveRefresh.start(); });
    }
    auto updatePlaces = [this] {
        if (placesWatcher->refresh(networkPlaces))
            sidebar();
    };
    placesWatcher = new KdePlaces::Watcher(this, updatePlaces);
    updatePlaces();
    auto bus = QDBusConnection::systemBus();
    for (auto signal : {"InterfacesAdded", "InterfacesRemoved"})
        bus.connect(Devices::service, Devices::objectRoot, Devices::manager, signal, &driveRefresh,
                    SLOT(start()));
    for (const auto &interface : {Devices::filesystem, Devices::blockDevice})
        bus.connect(Devices::service, {}, "org.freedesktop.DBus.Properties", "PropertiesChanged",
                    QStringList{interface}, {}, &driveRefresh, SLOT(start()));
    refreshDrives();
}
enum class MountAction { Only, Open, Tab, Split };
void mountDrive(const Place &item, MountAction action) {
    if (!item.offline || mutation || (other && other->mutation))
        return say("Wait for the current operation to finish");
    QPointer<Window> target = sidebarTarget();
    mutation = true;
    say("Mounting " + item.name + "…");
    Devices::mount(this, *item.offline,
                   [this, action, target, gen = target->generation](QString folder, QString error) {
                       mutation = false;
                       refreshDrives();
                       if (folder.isEmpty()) {
                           say("Drive not mounted");
                           return problem(error);
                       }
                       say("Mounted at " + folder);
                       if (!target || target->generation != gen)
                           return;
                       if (action == MountAction::Open)
                           target->navigate(folder);
                       else if (action == MountAction::Tab)
                           target->addTab(folder);
                       else if (action == MountAction::Split)
                           openSplit(folder, target);
                   });
}

void openTrash(bool empty = false, QString initial = {}) {
    auto host = owner ? owner : this;
    host->highlight("trash:/");
    QStringList volumes;
    TrashDialog::Sources shares;
    for (const auto &drive : host->drives()) {
        if (drive.symbol == "drive" && drive.device.startsWith("/dev/"))
            volumes << drive.folder << drive.otherFolders;
        else if (drive.symbol == "cloud")
            shares.append({drive.folder, drive.folder});
    }
    auto target = host->sidebarTarget();
    if (!target->remote.isEmpty() && !target->readOnlyLocation())
        shares.append({target->remote, target->path});
    if (!initial.isEmpty() && std::none_of(shares.begin(), shares.end(),
                                           [&](const auto &share) { return share.second == initial; })) {
        host->highlight();
        return say("This share is no longer mounted");
    }
    TrashDialog dialog(this, volumes, empty, shares, initial);
    dialog.exec();
    host->highlight();
}

void releaseDrive(const Place &item, bool eject) {
    if (!item.canUnmount || mutation || (other && other->mutation)) {
        say("Drive is in use");
        return;
    }
    auto verb = eject ? QString("Eject") : QString("Unmount");
    QMessageBox question(QMessageBox::Question, verb, "", QMessageBox::Yes | QMessageBox::Cancel, this);
    question.setTextFormat(Qt::PlainText);
    question.setText(verb + " " + item.folder + "?\n\nClose any files using this drive first.");
    question.setDefaultButton(QMessageBox::Cancel);
    if (question.exec() != QMessageBox::Yes)
        return;
    const auto now = drives();
    if (std::none_of(now.begin(), now.end(), [&](const Place &p) {
            return p.canUnmount && p.folder == item.folder && p.device == item.device &&
                   p.mountId == item.mountId;
        })) {
        sidebar();
        problem("This drive has changed. Choose it again in the sidebar.");
        return;
    }
    QString program;
    QStringList args;
    if (eject) {
        program = "gio";
        args = {"mount", "--eject", QUrl::fromLocalFile(item.folder).toString(QUrl::FullyEncoded)};
    } else if (item.fs.startsWith("fuse.") && !QStandardPaths::findExecutable("fusermount3").isEmpty()) {
        program = "fusermount3";
        args = {"-u", "--", item.folder};
    } else if (item.device.startsWith("/dev/") && !QStandardPaths::findExecutable("udisksctl").isEmpty()) {
        program = "udisksctl";
        args = {"unmount", "--block-device", item.device};
    } else {
        program = "umount";
        args = {"--", item.folder};
    }
    mutation = true;
    say(verb + "…");
    job(
        args, {},
        [this, folder = item.folder](QByteArray) {
            mutation = false;
            for (auto browser : {this, other}) {
                if (browser && (browser->path == folder || browser->path.startsWith(folder + "/")))
                    browser->navigate(home());
            }
            sidebar();
            refreshDrives();
            say("Drive disconnected");
        },
        [this](QString message) {
            mutation = false;
            say("Drive still mounted");
            problem(message);
        },
        program);
}

void editPlace(Place item) {
    const bool adding = item.folder.isEmpty();
    QDialog dlg(this);
    dlg.setWindowTitle(adding ? "Add Entry" : "Edit Places Entry");
    dlg.resize(470, 230);
    auto form = new QFormLayout(&dlg);
    form->setContentsMargins(20, 20, 20, 20);
    form->setSpacing(12);
    auto name = new QLineEdit(item.name);
    name->setObjectName("placeLabel");
    name->setPlaceholderText("Use folder name");
    form->addRow("Label", name);
    auto folder = new QLineEdit(adding ? sidebarTarget()->currentFolder() : item.folder);
    folder->setObjectName("placeLocation");
    auto line = row();
    line->addWidget(folder);
    line->addWidget(button("folder", "", "Choose folder", [&] {
        auto chosen = QFileDialog::getExistingDirectory(&dlg, "Choose folder", folder->text());
        if (!chosen.isEmpty())
            folder->setText(chosen);
    }));
    form->addRow("Location", line);
    auto symbol = new QComboBox;
    const QList<QPair<QString, QString>> icons{{"pin", "Pin"},
                                               {"folder", "Folder"},
                                               {"home", "Home"},
                                               {"monitor", "Desktop"},
                                               {"download", "Downloads"},
                                               {"file", "Documents"},
                                               {"image", "Pictures"},
                                               {"music", "Music"},
                                               {"video", "Videos"},
                                               {"code", "Code"},
                                               {"git", "Git"},
                                               {"cloud", "Cloud"},
                                               {"drive", "Drive"}};
    for (const auto &[key, text] : icons)
        symbol->addItem(icon(key), text, key);
    symbol->setCurrentIndex(qMax(0, symbol->findData(item.symbol)));
    form->addRow("Icon", symbol);
    auto error = label("", "small");
    error->hide();
    form->addRow(error);
    auto buttons = new QDialogButtonBox(QDialogButtonBox::Save | QDialogButtonBox::Cancel);
    buttons->button(QDialogButtonBox::Save)->setObjectName("primary");
    form->addRow(buttons);
    connect(buttons, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);
    connect(buttons, &QDialogButtonBox::accepted, &dlg, [&] {
        auto dest = folder->text();
        if (dest == "~" || dest.startsWith("~/"))
            dest.replace(0, 1, home());
        dest = Locations::isUrl(dest) ? Locations::normalize(dest) : QDir::cleanPath(dest);
        auto entries = pinned();
        if (!Locations::isUrl(dest) && (!QDir::isAbsolutePath(dest) || !QFileInfo(dest).isDir())) {
            error->setText("Choose an existing folder or a KIO URL without a password.");
            error->show();
            return;
        }
        if ((adding || item.bookmark()) && item.folder != dest && entries.contains(dest)) {
            error->setText("This folder is already pinned.");
            error->show();
            return;
        }
        if (adding || item.bookmark()) {
            const auto pos = entries.indexOf(item.folder);
            if (pos < 0)
                entries << dest;
            else
                entries[pos] = dest;
            const bool hiddenEntry = !adding && item.hidden(prefs);
            if (!adding && dest != item.folder)
                prefs.remove("sidebar/entries/" + item.id);
            item = Place("Pinned", {}, "pin", dest);
            prefs.setValue("pinned", entries);
            prefs.setValue(item.key() + "hidden", hiddenEntry);
            if (adding)
                prefs.remove("sidebar/sections/Pinned");
        } else {
            prefs.setValue(item.key() + "folder", dest);
        }
        prefs.setValue(item.key() + "name",
                       name->text().trimmed().isEmpty() ? labelOf(dest) : name->text().trimmed());
        prefs.setValue(item.key() + "symbol", symbol->currentData());
        dlg.accept();
    });
    if (dlg.exec() == QDialog::Accepted)
        sidebar();
}

bool sectionHidden(const QString &section) const {
    const bool legacy = (section == "Devices" || section == "Remote") &&
                        prefs.value("sidebar/sections/Drives").toBool();
    return prefs.value("sidebar/sections/" + section, legacy).toBool();
}
void sidebarMenu(QPoint global, Place item) {
    QMenu menu(this);
    auto target = sidebarTarget();
    auto folder = item.folder;
    auto check = [&](QString text, bool value, std::function<void(bool)> change) {
        auto action = menu.addAction(text);
        action->setCheckable(true);
        action->setChecked(value);
        connect(action, &QAction::triggered, this, change);
    };
    if (item.id == "Places/recent") {
        menu.addAction(icon("recent"), "Open Recent Files", target, [target, folder] { target->navigate(folder); });
        menu.addAction(icon("plus"), "Open in New Tab", target, [target, folder] { target->addTab(folder); });
        menu.addAction("Open in New Window", this, [this, folder] { launch(bin, {folder}, home()); });
        menu.addAction(icon("panel"), "Open in Split View", this, [this, folder, target] { openSplit(folder, target); });
        menu.addSeparator();
        menu.addAction("Clear Recent Files…", target, [target] { target->changeRecent(); });
        menu.addSeparator();
    } else if (item.trash()) {
        menu.addAction(icon("trash"), "Open Trash", this, [this] { openTrash(); });
        menu.addAction(icon("cloud"), "Browse KDE Trash", target,
                       [target] { target->navigate("trash:/"); });
        menu.addAction("Empty Trash…", this, [this] { openTrash(true); });
        menu.addSeparator();
    } else if (item.offline) {
        menu.addAction(icon("drive"), "Mount", this, [this, item] { mountDrive(item, MountAction::Only); });
        menu.addAction("Mount and Open", this, [this, item] { mountDrive(item, MountAction::Open); });
        menu.addAction(icon("plus"), "Open in New Tab", this,
                       [this, item] { mountDrive(item, MountAction::Tab); });
        menu.addAction(icon("panel"), "Open in Split View", this,
                       [this, item] { mountDrive(item, MountAction::Split); });
        menu.addSeparator();
    } else if (!folder.isEmpty()) {
        if (folder == Network::location)
            menu.addAction(icon("cloud"), "Connect to Server…", target, [target] { target->connectToServer(); });
        else if (Locations::isUrl(folder))
            target->shareMountAction(menu, folder, item.name);
        if (item.drive() && !Locations::isUrl(folder)) {
            if (!item.otherFolders.isEmpty()) {
                auto points = menu.addMenu(icon("drive"), "Mount Points");
                auto paths = item.otherFolders;
                paths.prepend(folder);
                for (const auto &path : std::as_const(paths)) {
                    auto action = points->addAction(QString(path).replace("&", "&&"), target,
                                                    [target, path] { target->navigate(path); });
                    action->setEnabled(::access(QFile::encodeName(path).constData(), R_OK | X_OK) == 0);
                }
            }
            if (item.symbol == "cloud")
                menu.addAction(icon("trash"), "Browse Remote Trash…", this,
                               [this, folder] { openTrash(false, folder); });
            // Managed mounts must check the VFS upload queue before unmounting.
            if (item.fs == "fuse.rclone" &&
                item.device.contains(QRegularExpression("^portiko-[a-f0-9]{32}$"))) {
                menu.addAction("Manage in Cloud Drives…", this, [this, item] {
                    for (const auto &e : Extension::actions(pluginPath, prefs)) {
                        if (e.bundled && e.enabled(prefs) &&
                            QFileInfo(e.program).fileName() == "cloud-drives.py" && !e.commands.isEmpty()) {
                            launchSidebarCommand(e, e.commands.first(), item.device.mid(8));
                            return;
                        }
                    }
                    problem("Enable Cloud Drives in Extensions to manage this drive.");
                });
            } else {
                auto unmount = menu.addAction("Unmount", this, [this, item] { releaseDrive(item, false); });
                unmount->setEnabled(item.canUnmount);
            }
            if (item.canUnmount && (item.fs == "iso9660" || item.fs == "udf"))
                menu.addAction("Eject", this, [this, item] { releaseDrive(item, true); });
            auto manager = QStandardPaths::findExecutable("partitionmanager");
            if (item.device.startsWith("/dev/") && !manager.isEmpty())
                menu.addAction("Open in Partition Manager…", this,
                               [=, this] { launch(manager, {"--device", item.device}, home()); });
            menu.addSeparator();
        }
        menu.addAction(icon("plus"), "Open in New Tab", this, [=] { target->addTab(folder); });
        menu.addAction("Open in New Window", this, [=, this] { launch(bin, {folder}, home()); });
        menu.addAction(icon("panel"), "Open in Split View", this, [=, this] { openSplit(folder, target); });
        if (!Locations::isUrl(folder)) {
            menu.addAction(icon("terminal"), "Open Terminal Here", this, [=, this] { terminal(folder); });
            menu.addAction("Properties", this, [=, this] { properties({folder}); });
        }
        menu.addSeparator();
        menu.addAction(icon("link"), "Copy Location", this, [=, this] { copyLocation({folder}); });
        if (!Locations::isUrl(folder) || !KdePlaces::address(folder).isEmpty())
            target->pasteAction(menu, folder, "Paste into Folder");
        menu.addSeparator();
        if (!item.drive())
            menu.addAction("Edit…", this, [=, this] { editPlace(item); });
        if (item.bookmark())
            menu.addAction("Remove from Places", this, [=, this] { favorite(folder); });
        else
            menu.addAction(icon("pin"), pinned().contains(folder) ? "Unpin Folder" : "Pin to Sidebar", this,
                           [=, this] { favorite(folder); });
    }
    if (!folder.isEmpty()) {
        check("Hide", item.hidden(prefs), [=, this](bool hide) {
            prefs.setValue(item.key() + "hidden", hide);
            sidebar();
        });
    } else {
        menu.addAction(icon("plus"), "Add Entry…", this, [this] { editPlace({}); });
        menu.addAction(icon("cloud"), "Connect to Server…", target,
                       [target] { target->connectToServer(); });
    }
    if (!item.section.isEmpty()) {
        auto key = "sidebar/sections/" + item.section;
        check("Hide Section '" + item.section + "'", sectionHidden(item.section), [=, this](bool hide) {
            prefs.setValue(key, hide);
            sidebar();
        });
    }
    menu.addSeparator();
    check("Show All Entries", showAllPlaces, [this](bool all) {
        showAllPlaces = all;
        sidebar();
    });
    if (folder.isEmpty()) {
        auto sizes = menu.addMenu("Icon Size");
        const int current = prefs.value("sidebar/iconSize", 0).toInt();
        for (auto size : {0, 16, 22, 32, 48}) {
            auto action =
                sizes->addAction(size ? QString::number(size) + " px" : "Auto Resize", this, [this, size] {
                    prefs.setValue("sidebar/iconSize", size);
                    resizePlaces();
                });
            action->setCheckable(true);
            action->setChecked(size == current);
        }
        if (item.section == "Remote")
            menu.addAction("Refresh Remote", this, [this, target] {
                refreshDrives(true);
                if (target->showingNetwork())
                    target->load(true);
            });
        else
            menu.addAction("Refresh Devices", this, [this] { refreshDrives(true); });
        const bool locked = prefs.value("sidebar/locked", true).toBool();
        menu.addAction(locked ? "Unlock Panels" : "Lock Panels", this, [this, locked] {
            prefs.setValue("sidebar/locked", !locked);
            lockSidebar(!locked);
        });
    }
    menu.exec(global);
}

void lockSidebar(bool locked) {
    if (locked) {
        side->setFixedWidth(qBound(180, prefs.value("sidebar/width", 198).toInt(), 380));
    } else {
        side->setMinimumWidth(180);
        side->setMaximumWidth(380);
    }
    panels->handle(1)->setEnabled(!locked);
}

void resizePlaces() {
    const int configured = prefs.value("sidebar/iconSize", 0).toInt();
    int count = 0, overhead = 0;
    for (int i = 0; i < places->count(); ++i) {
        auto item = places->itemAt(i);
        if (item->widget() && item->widget()->property("placeName").isValid())
            ++count;
        else
            overhead += item->minimumSize().height();
    }
    if (!count)
        return;
    const auto available =
        placeScroll->viewport()->height() - overhead - places->spacing() * (places->count() - 1);
    const int size = configured ? qBound(16, configured, 48) : qBound(16, available / count - 10, 22);
    for (int i = 0; i < places->count(); ++i) {
        auto b = qobject_cast<QPushButton *>(places->itemAt(i)->widget());
        if (!b || !b->property("placeName").isValid())
            continue;
        b->setFixedHeight(qMax(fontMetrics().height(), size) + 10);
        b->setIconSize({size, size});
        auto text = fontMetrics().elidedText(b->property("placeName").toString(), Qt::ElideMiddle,
                                             qMax(40, placeScroll->viewport()->width() - size - 36));
        b->setText("  " + text.replace("&", "&&"));
    }
}

StorageMeter *driveMeter(const Place &item) {
    if (!item.drive())
        return nullptr;
    if (item.offline) {
        auto meter = new StorageMeter;
        const auto size = item.offline->size;
        meter->setSummary(size ? QLocale().formattedDataSize(size, 1) + " · Unmounted" : "Unmounted");
        return meter;
    }
    const auto folder = mountPath(item.folder);
    if (folder.isEmpty())
        return nullptr; // Network and saved URLs have no mounted filesystem.
    auto meter = new StorageMeter;
    if (item.section == "Remote" || Mounts::slow(folder)) {
        // A disconnected share can block statvfs indefinitely. Let the sidebar
        // settle, then isolate each remote query from Qt's file worker pool.
        QTimer::singleShot(500, meter, [this, folder, meter] {
            auto done = [target = QPointer(meter)](QByteArray output) {
                if (!target)
                    return;
                const auto fields = output.trimmed().split(' ');
                if (fields.size() != 3)
                    return target->setSummary("Space unavailable");
                target->setSpace(fields[0].toULongLong(), fields[1].toULongLong(), fields[2].toULongLong());
            };
            auto probe = job({"-f", "-c", "%a %b %S", "--", folder}, {}, done,
                             [done](QString) { done({}); }, "stat");
            connect(meter, &QObject::destroyed, probe, &QProcess::kill);
            QTimer::singleShot(5000, probe, &QProcess::kill);
        });
    } else {
        auto probe = new QFutureWatcher<struct statvfs>(meter);
        connect(probe, &QFutureWatcherBase::finished, meter, [meter, probe] {
            auto space = probe->result();
            probe->deleteLater();
            meter->setSpace(space.f_bavail, space.f_blocks, space.f_frsize);
        });
        probe->setFuture(QtConcurrent::run([path = QFile::encodeName(folder)] {
            struct statvfs space{};
            if (::statvfs(path.constData(), &space) != 0)
                space = {};
            return space;
        }));
    }
    return meter;
}

void sidebar() {
    if (owner)
        return;
    clearLayout(places);
    auto bind = [this](QWidget *w, Place item) {
        w->setContextMenuPolicy(Qt::CustomContextMenu);
        connect(w, &QWidget::customContextMenuRequested, this,
                [this, w, item](QPoint pos) { sidebarMenu(w->mapToGlobal(pos), item); });
    };
    auto dim = [](QWidget *widget) {
        auto effect = new QGraphicsOpacityEffect(widget);
        effect->setOpacity(.52);
        widget->setGraphicsEffect(effect);
    };
    auto group = [&](QString section, const QList<Place> &entries) {
        const bool hiddenGroup = sectionHidden(section);
        if (entries.isEmpty() || (hiddenGroup && !showAllPlaces))
            return;
        if (places->count())
            places->addSpacing(8);
        auto title = label("  " + section, "section");
        title->setMinimumHeight(fontMetrics().height() + 8);
        bind(title, Place(section));
        if (hiddenGroup)
            dim(title);
        places->addWidget(title);
        for (auto item : entries) {
            const auto prefix = item.key();
            bool hiddenItem = item.hidden(prefs);
            if (!showAllPlaces && hiddenItem)
                continue;
            if (!item.drive() && !item.trash() && item.id != "Places/recent") {
                item.name = prefs.value(prefix + "name", item.name).toString();
                item.symbol = prefs.value(prefix + "symbol", item.symbol).toString();
                if (!item.bookmark())
                    item.folder = prefs.value(prefix + "folder", item.folder).toString();
            }
            auto b = button(
                item.symbol, item.name,
                item.offline   ? "Mount and open " + item.device
                : item.trash() ? "View and empty Trash"
                : item.folder == RecentTree::location ? "Browse recently opened files by date"
                               : item.folder,
                [this, item] {
                    if (item.offline) {
                        highlight();
                        return mountDrive(item, MountAction::Open);
                    }
                    if (item.trash())
                        return openTrash();
                    sidebarTarget()->navigate(item.folder);
                    highlight();
                },
                "sideBtn");
            b->setAccessibleDescription(b->accessibleName());
            b->setAccessibleName(item.name);
            b->setProperty("folder", item.folder);
            if (!item.otherFolders.isEmpty())
                b->setProperty("otherFolders", item.otherFolders);
            b->setProperty("placeName", item.name);
            b->setProperty("placeId", item.id);
            b->setCheckable(true);
            b->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
            if (hiddenItem || hiddenGroup)
                dim(b);
            bind(b, item);
            places->addWidget(b);
            if (auto meter = driveMeter(item)) {
                if (hiddenItem || hiddenGroup)
                    dim(meter);
                places->addWidget(meter);
            }
        }
    };
    QList<Place> defaults{{"Places", "Home", "home", home()}};
    using P = QStandardPaths;
    auto standard = [&](QString sym, QString title, P::StandardLocation type) {
        auto dir = P::writableLocation(type);
        if (!dir.isEmpty() && dir != home() && QDir(dir).exists())
            defaults << Place("Places", title, sym, dir);
    };
    standard("monitor", "Desktop", P::DesktopLocation);
    standard("download", "Downloads", P::DownloadLocation);
    standard("file", "Documents", P::DocumentsLocation);
    standard("image", "Pictures", P::PicturesLocation);
    standard("music", "Music", P::MusicLocation);
    standard("video", "Videos", P::MoviesLocation);
    defaults << Place("Places", "Recent Files", "recent", RecentTree::location);
    defaults << Place("Places", "Trash", "trash", "trash:/");
    group("Places", defaults);
    QList<Place> bookmarks;
    auto shares = networkPlaces;
    for (const auto &folder : pinned()) {
        auto name = labelOf(folder);
        if (Locations::isUrl(folder)) {
            const auto url = KdePlaces::address(folder);
            for (int i = 0; i < shares.size(); ++i)
                if (shares.at(i).url == url) {
                    name = shares.takeAt(i).name;
                    break;
                }
        }
        bookmarks << Place("Pinned", name, "pin", folder);
    }
    group("Pinned", bookmarks);
    QList<Place> devices, remoteEntries{{"Remote", "Network", "network", Network::location}};
    knownMounts.clear();
    for (const auto &drive : drives()) {
        knownMounts << drive.mountId << drive.otherFolders;
        (drive.section == "Remote" ? remoteEntries : devices) << drive;
    }
    for (const auto &share : std::as_const(shares))
        remoteEntries << Place("Remote", share.name, "cloud", share.url);
    for (auto it = sessionShares.cbegin(); it != sessionShares.cend(); ++it) {
        if (!pinned().contains(it.key()) &&
            std::none_of(shares.cbegin(), shares.cend(), [&](const auto &share) { return share.url == it.key(); }))
            remoteEntries << Place("Remote", it->name, "cloud", it.key());
    }
    group("Remote", remoteEntries);
    // Sidebar launchers are independent of the active folder and selection.
    if (!sectionHidden("Remote") || showAllPlaces) {
        if (!actionCache)
            actionCache = Extension::actions(pluginPath, prefs);
        for (const auto &e : *actionCache) {
            if (!e.enabled(prefs) || !e.showCommands(prefs))
                continue;
            for (const auto &cmd : e.commands) {
                if (!cmd.menus.contains("sidebar"))
                    continue;
                auto launch = button(
                    strokes.contains(cmd.icon) ? cmd.icon : "plugin", cmd.label, e.name,
                    [this, e, cmd] { launchSidebarCommand(e, cmd); }, "sideBtn");
                launch->setProperty("placeName", cmd.label);
                launch->setAccessibleName(cmd.label);
                launch->setProperty("extensionKey", e.key);
                places->addWidget(launch);
            }
        }
    }
    for (const auto &volume : detection.mountable) {
        if (std::any_of(devices.cbegin(), devices.cend(),
                        [&](const Place &p) { return p.device == volume.device; }))
            continue;
        Place item("Devices", volume.label + " · Mount", "drive",
                   "udisks:" + (volume.uuid.isEmpty() ? volume.object : volume.uuid));
        item.device = volume.device;
        item.offline = volume;
        devices << item;
    }
    group("Devices", devices);
    if (!places->count())
        places->addWidget(button(
            "eye", "Show All Entries", "Show hidden sidebar entries",
            [this] {
                showAllPlaces = true;
                sidebar();
            },
            "sideBtn"));
    places->addStretch();
    resizePlaces();
    highlight();
    for (auto pane : {this, other})
        if (pane && pane->showingNetwork() && pane->network)
            pane->presentNetwork();
}

void highlight(QString selected = {}) {
    pin->setChecked(pinned().contains(currentFolder()));
    if (owner) {
        owner->highlight();
        return;
    }
    if (other)
        other->pin->setChecked(pinned().contains(other->currentFolder()));
    if (selected.isEmpty())
        selected = sidebarTarget()->currentFolder();
    for (int i = 0; i < places->count(); i++) {
        if (auto b = qobject_cast<QPushButton *>(places->itemAt(i)->widget()))
            b->setChecked(b->property("folder").toString() == selected ||
                          b->property("otherFolders").toStringList().contains(selected));
    }
}
