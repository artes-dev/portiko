// Sidebar identities are scoped by section. Hiding a mount must not hide a
// bookmark for the same path, and editing a default place keeps its identity.
struct Place {
    QString section, name, symbol, folder, id;
    QString mountId, fs, device;
    std::optional<Devices::Volume> offline;
    bool canUnmount = false;
    Place(QString section = {}, QString name = {}, QString symbol = {}, QString folder = {})
        : section(section), name(name), symbol(symbol), folder(folder) {
        if (!folder.isEmpty())
            id = section + "/" +
                 (section == "Places" ? symbol : QString::fromLatin1(QUrl::toPercentEncoding(folder)));
    }
    QString key() const { return "sidebar/entries/" + id + "/"; }
    bool drive() const { return section == "Drives"; }
    bool bookmark() const { return section == "Pinned"; }
    bool trash() const { return id == "Places/trash"; }
};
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

// Read the kernel snapshot without probing free space on remote filesystems.
static QList<Place> driveEntries(const QByteArray &snapshot) {
    QList<Place> local, remote;
    Place root("Drives", "File System", "drive", "/");
    QHash<QString, int> users;
    auto decode = [](QByteArray field) {
        return QString::fromUtf8(field.replace("\\040", " ")
                                     .replace("\\011", "\t")
                                     .replace("\\012", "\n")
                                     .replace("\\134", "\\"));
    };
    for (auto line : snapshot.split('\n')) {
        auto fields = line.split(' ');
        int sep = fields.indexOf("-");
        if (sep < 6 || sep + 2 >= fields.size())
            continue;
        auto fs = fields[sep + 1];
        auto device = decode(fields[sep + 2]);
        bool block = device.startsWith("/dev/");
        if (block)
            ++users[device];
        bool net = fs == "fuse.rclone" || fs == "fuse.sshfs" || fs.startsWith("nfs") || fs == "cifs" ||
                   fs == "smb3" || fs == "davfs" || fs == "fuse.davfs" || fs == "fuse.s3fs";
        auto folder = decode(fields[4]);
        bool volume = block && (folder.startsWith("/mnt/") || folder.startsWith("/media/") ||
                                folder.startsWith("/run/media/"));
        if (folder != "/" && !volume && !net)
            continue;
        Place item("Drives", labelOf(folder), net ? "cloud" : "drive", folder);
        item.mountId = QString::fromLatin1(fields[0]);
        item.fs = QString::fromLatin1(fs);
        item.device = device;
        if (folder == "/") {
            root.device = device;
            root.mountId = item.mountId;
        } else if (net) {
            item.canUnmount = true;
            remote << item;
        } else {
            local << item;
        }
    }
    for (auto &item : local)
        item.canUnmount = users.value(item.device) == 1 && item.device != root.device;
    remote.prepend(root);
    return remote + local;
}
static QList<Place> drives() {
    QFile file("/proc/self/mountinfo");
    return driveEntries(file.open(QFile::ReadOnly) ? file.readAll() : QByteArray{});
}

Devices::Volumes mountable;
QTimer driveRefresh;
int driveRequest = 0;
QStringList knownMounts;
void refreshDrives(bool explicitRequest = false) {
    Devices::discover(
        this, [this, request = ++driveRequest, explicitRequest](Devices::Volumes next, QString error) {
            if (request != driveRequest)
                return;
            if (explicitRequest && !error.isEmpty())
                say("UDisks2 is unavailable. " + error);
            QStringList ids;
            for (const auto &drive : drives())
                ids << drive.mountId;
            if (explicitRequest || knownMounts != ids || next != mountable) {
                knownMounts = ids;
                mountable = std::move(next);
                sidebar();
            }
        });
}
void watchDrives() {
    driveRefresh.setSingleShot(true);
    driveRefresh.setInterval(200);
    connect(&driveRefresh, &QTimer::timeout, this, [this] { refreshDrives(); });
    for (const auto &drive : drives())
        knownMounts << drive.mountId;
    auto bus = QDBusConnection::systemBus();
    for (auto signal : {"InterfacesAdded", "InterfacesRemoved"})
        bus.connect(Devices::service, Devices::objectRoot, Devices::manager, signal, &driveRefresh,
                    SLOT(start()));
    bus.connect(Devices::service, {}, "org.freedesktop.DBus.Properties", "PropertiesChanged",
                QStringList{Devices::filesystem}, {}, &driveRefresh, SLOT(start()));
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
    for (const auto &drive : drives()) {
        if (drive.symbol == "drive" && drive.device.startsWith("/dev/"))
            volumes << drive.folder;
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
            const bool hiddenEntry = !adding && prefs.value(item.key() + "hidden").toBool();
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
    if (item.trash()) {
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
        if (item.drive()) {
            if (item.symbol == "cloud")
                menu.addAction(icon("trash"), "Browse Remote Trash…", this,
                               [this, folder] { openTrash(false, folder); });
            auto unmount = menu.addAction("Unmount", this, [this, item] { releaseDrive(item, false); });
            unmount->setEnabled(item.canUnmount);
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
        if (!Locations::isUrl(folder))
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
        check("Hide", prefs.value(item.key() + "hidden").toBool(), [=, this](bool hide) {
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
        check("Hide Section '" + item.section + "'", prefs.value(key).toBool(), [=, this](bool hide) {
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
        menu.addAction("Refresh Drives", this, [this] { refreshDrives(true); });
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
        if (item->widget() && item->widget()->property("folder").isValid())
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
        if (!b || !b->property("folder").isValid())
            continue;
        b->setFixedHeight(qMax(fontMetrics().height(), size) + 10);
        b->setIconSize({size, size});
        auto text = fontMetrics().elidedText(b->property("placeName").toString(), Qt::ElideMiddle,
                                             qMax(40, placeScroll->viewport()->width() - size - 36));
        b->setText("  " + text.replace("&", "&&"));
    }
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
        const bool hiddenGroup = prefs.value("sidebar/sections/" + section).toBool();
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
            bool hiddenItem = prefs.value(prefix + "hidden").toBool();
            if (!showAllPlaces && hiddenItem)
                continue;
            if (!item.drive() && !item.trash()) {
                item.name = prefs.value(prefix + "name", item.name).toString();
                item.symbol = prefs.value(prefix + "symbol", item.symbol).toString();
                if (!item.bookmark())
                    item.folder = prefs.value(prefix + "folder", item.folder).toString();
            }
            auto b = button(
                item.symbol, item.name,
                item.offline   ? "Mount and open " + item.device
                : item.trash() ? "View and empty Trash"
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
            b->setProperty("folder", item.folder);
            b->setProperty("placeName", item.name);
            b->setProperty("placeId", item.id);
            b->setCheckable(true);
            b->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
            if (hiddenItem || hiddenGroup)
                dim(b);
            bind(b, item);
            places->addWidget(b);
            // Avoid probing free space on network mounts while building the sidebar.
            if (item.drive() && item.folder == "/") {
                QStorageInfo disk("/");
                if (disk.isReady() && disk.bytesTotal() > 0 && disk.bytesAvailable() >= 0) {
                    auto meter = new StorageMeter(disk.bytesAvailable(), disk.bytesTotal());
                    if (hiddenItem || hiddenGroup)
                        dim(meter);
                    places->addWidget(meter);
                }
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
    defaults << Place("Places", "Network", "cloud", "remote:/");
    defaults << Place("Places", "Trash", "trash", "trash:/");
    group("Places", defaults);
    QList<Place> bookmarks;
    for (const auto &folder : pinned())
        bookmarks << Place("Pinned", labelOf(folder), "pin", folder);
    group("Pinned", bookmarks);
    auto devices = drives();
    for (const auto &volume : mountable) {
        if (std::any_of(devices.cbegin(), devices.cend(),
                        [&](const Place &p) { return p.device == volume.device; }))
            continue;
        Place item("Drives", volume.label + " · Mount", "drive",
                   "udisks:" + (volume.uuid.isEmpty() ? volume.object : volume.uuid));
        item.device = volume.device;
        item.offline = volume;
        devices << item;
    }
    group("Drives", devices);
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
            b->setChecked(b->property("folder").toString() == selected);
    }
}
