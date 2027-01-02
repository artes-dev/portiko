static void testTrashWindow(Window &w, const QString &base) {
    // Override the test profile's Trash and pass no mount points to the destructive test.
    QTemporaryDir fixture(base + "/bin-XXXXXX");
    expect(fixture.isValid(), "Missing isolated Trash");
    const auto old = qgetenv("XDG_DATA_HOME");
    const auto reset = qScopeGuard([&] { qputenv("XDG_DATA_HOME", old); });
    qputenv("XDG_DATA_HOME", fixture.path().toUtf8());
    expect(QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation) == fixture.path(),
           "Unexpected Trash test location");
    auto move = [&](QString name) {
        auto path = fixture.filePath(name);
        QFile f(path);
        expect(f.open(QFile::WriteOnly), "Could not create Trash item");
        f.write("contents");
        f.close();
        expect(QFile::moveToTrash(path), "Could not trash fixture");
    };
    move("first.pdf");
    move("second.md");
    TrashDialog dialog(&w, {});
    dialog.show();
    auto ready = [&] {
        expect(QTest::qWaitFor([&] { return !dialog.busy; }, 3000), "Trash took too long");
    };
    ready();
    expect(dialog.model.rowCount() == 2 && dialog.empty->isEnabled(), "Incorrect Trash list");
    dialog.filter->setText("SECOND");
    expect(dialog.proxy.rowCount() == 1, "Trash filter did not match");
    dialog.view->selectAll();
    expect(dialog.restore->isEnabled(), "Restore unavailable");
    dialog.restore->click();
    ready();
    expect(dialog.model.rowCount() == 1 && QFileInfo(fixture.filePath("second.md")).size() == 8,
           "Restoring a filtered item failed");
    move("third.txt");
    dialog.refresh->click();
    ready();
    dialog.filter->setText("first");
    auto confirm = [](bool accept) {
        QTimer::singleShot(0, [accept] {
            auto box = qobject_cast<QMessageBox *>(QApplication::activeModalWidget());
            expect(box && box->defaultButton() == box->button(QMessageBox::Cancel) &&
                       box->text().contains("2 items") && box->informativeText().contains("filter"),
                   "Missing full Trash confirmation");
            if (!accept)
                return box->reject();
            for (auto b : box->buttons())
                if (box->buttonRole(b) == QMessageBox::DestructiveRole)
                    return b->click();
            qFatal("Missing Empty Trash action");
        });
    };
    confirm(false);
    dialog.empty->click();
    expect(!dialog.busy && Trash::scan().items.size() == 2, "Cancelling emptied Trash");
    confirm(true);
    dialog.empty->click();
    ready();
    expect(!dialog.model.rowCount() && !dialog.empty->isEnabled() && !dialog.restore->isEnabled() &&
               dialog.placeholder->text() == "Trash is empty" &&
               QFileInfo::exists(fixture.filePath("second.md")),
           "Incorrect state after emptying");
    dialog.close();
    const auto share = fixture.filePath("share");
    const auto bin = share + "/.Trash-" + QString::number(geteuid());
    expect(QDir().mkpath(bin + "/files/nested") && QDir().mkpath(bin + "/info"),
           "Cannot create remote Trash fixture");
    QFile meta(bin + "/info/nested.trashinfo");
    expect(meta.open(QFile::WriteOnly), "Missing metadata");
    meta.write("[Trash Info]\nPath=deleted%20folder\nDeletionDate=2026-01-01T00:00:00\n");
    meta.close();
    expect(QFile(bin + "/files/nested/note.txt").open(QFile::WriteOnly) &&
               QFile::link(share, bin + "/files/nested/link"),
           "Missing remote folder contents");
    move("local.txt");
    TrashDialog remote(&w, {}, false, {{"Shared drive", share}}, share);
    remote.show();
    auto wait = [&] {
        expect(QTest::qWaitFor([&] { return !remote.busy; }, 1500), "Remote Trash timed out");
    };
    wait();
    remote.view->selectAll();
    expect(remote.remote() && remote.model.rowCount() == 1 && !remote.empty->isEnabled() &&
               !remote.restore->isEnabled() && remote.model.items.first().name() == "deleted folder",
           "Remote and local Trash mixed or remote writes enabled");
    remote.view->activated(remote.proxy.index(0, 0));
    wait();
    expect(remote.model.rowCount() == 2 && remote.up->isVisible(), "Could not browse remote subfolder");
    for (const auto &item : remote.model.items) {
        expect(!Trash::apply(item, Trash::Operation::Empty) &&
                   !Trash::apply(item, Trash::Operation::Restore),
               "Remote Trash accepted a mutation");
        if (item.kind == 2)
            expect(Trash::children(item).items.isEmpty(), "Followed a link in remote Trash");
    }
    remote.up->click();
    wait();
    remote.source->setCurrentIndex(0);
    wait();
    expect(!remote.remote() && remote.model.rowCount() == 1 && remote.empty->isEnabled() &&
               remote.model.items.first().name() == "local.txt",
           "Did not return to local Trash");
    remote.close();
    puts("Trash listing, filtering, restoring, refresh, cancellation and empty state passed");
}

static void testLocalDrives() {
    QTemporaryDir labels;
    expect(labels.isValid() && QFile::link("/dev/null", labels.filePath("My\\x20Disk%201")) &&
               Devices::localLabels(QDir(labels.path())).labels.value("/dev/null") == "My Disk%201",
           "Incorrect fallback label without UDisks");
    // A single Btrfs volume can expose several subvolumes without ever
    // mounting its top-level tree. The useful one need not be under /mnt.
    const QByteArray system = "43 1 0:37 /@ / rw - btrfs /dev/nvme1n1p2 rw\n"
                              "60 43 0:37 /@home /home rw - btrfs /dev/nvme1n1p2 rw\n"
                              "61 43 259:2 / /boot rw - vfat /dev/nvme1n1p1 rw\n"
                              "62 43 0:37 / /mnt/src-top rw - btrfs /dev/nvme1n1p2 rw\n";
    const QByteArray services = "213 43 0:55 /@cache /mnt/cache rw - btrfs /dev/nvme0n1p1 rw\n"
                                "211 43 0:55 /@docker /mnt/docker rw - btrfs /dev/nvme0n1p1 rw\n"
                                "74 43 0:55 /@log /mnt/log rw - btrfs /dev/nvme0n1p1 rw\n";
    const QByteArray scratch = "168 43 0:55 /@scratch /scratch rw - btrfs /dev/nvme0n1p1 rw\n";
    const QDBusObjectPath drive("/org/freedesktop/UDisks2/drives/kingston");
    Devices::Objects objects;
    objects[drive][Devices::service + ".Drive"]["Model"] = "KINGSTON";
    auto &volume = objects[QDBusObjectPath("/org/freedesktop/UDisks2/block_devices/nvme0n1p1")];
    volume[Devices::blockDevice] = {{"Device", QByteArray("/dev/nvme0n1p1")},
                                    {"Drive", QVariant::fromValue(drive)},
                                    {"IdUsage", "filesystem"},
                                    {"HintSystem", true}};
    volume[Devices::filesystem]["MountPoints"] =
        QVariant::fromValue(QList<QByteArray>{"/mnt/cache", "/mnt/docker", "/mnt/log", "/scratch"});
    const auto unlabeled = Devices::parse(objects);
    expect(unlabeled.labels.value("/dev/nvme0n1p1") == "KINGSTON" && unlabeled.mountable.isEmpty(),
           "Mounted internal disk missing its model fallback or incorrectly offered for mounting");
    volume[Devices::blockDevice]["IdLabel"] = "AUXSSD";
    auto info = Devices::parse(objects);
    for (const auto &layout : {system + services + scratch, system + scratch + services}) {
        const auto mounts = Window::driveEntries(layout, info);
        expect(mounts.size() == 2 && mounts[0].folder == "/" && !mounts[0].canUnmount,
               "System subvolumes appeared as extra disks");
        const auto &aux = mounts[1];
        expect(aux.name == "AUXSSD" && aux.folder == "/scratch" && aux.device == "/dev/nvme0n1p1" &&
                   !aux.canUnmount && !aux.offline,
               "Secondary disk lost its label, primary mount or unmount protection");
        auto extra = aux.otherFolders;
        extra.sort();
        expect(extra == QStringList{"/mnt/cache", "/mnt/docker", "/mnt/log"},
               "Grouped drive lost a subvolume or repeated its primary path");
    }
    // Identical labels are not identities. This also checks a standalone
    // filesystem mounted entirely outside the usual removable-drive roots.
    info.labels.insert("/dev/nvme0n1p2", "AUXSSD");
    const auto separate = Window::driveEntries(
        system + scratch + "109 43 259:3 / /media/Archive\\040Files rw - ext4 /dev/nvme0n1p2 rw\n", info);
    expect(separate.size() == 3 && separate[1].name == "AUXSSD" && separate[2].name == "AUXSSD" &&
               separate[1].id != separate[2].id,
           "Distinct volumes with the same label merged or lost their names");
    for (const auto &item : separate)
        if (item.folder == "/scratch")
            expect(!item.canUnmount, "Non-removable system mount can be unmounted");
}

static StorageMeter *meterAfter(Window &w, QWidget *row) {
    const auto index = row ? w.places->indexOf(row) : -1;
    if (index < 0 || index + 1 >= w.places->count())
        return nullptr;
    return dynamic_cast<StorageMeter *>(w.places->itemAt(index + 1)->widget());
}

static void testDriveSpace(Window &w, const QString &dir) {
    StorageMeter sample;
    sample.setSpace(1, 4, 1024 * 1024);
    expect(sample.used == .75 && sample.summary.contains("MiB") &&
               sample.accessibleName() == sample.summary && sample.toolTip() == sample.summary,
           "Bar doesn't show the used fraction or describe a small volume");
    sample.setSpace(0, 4, 4096);
    expect(sample.used == 1, "Full drive displayed as empty");
    sample.setSpace(0, 0, 4096);
    expect(sample.used == 0 && sample.summary == "Space unavailable", "Invented usage for zero capacity");

    Window::Place aux("Devices", "AUXSSD", "drive", dir);
    aux.otherFolders = {dir + "/missing"};
    QScopedPointer local(w.driveMeter(aux));
    QScopedPointer missing(w.driveMeter({"Devices", "Detached", "drive", dir + "/missing"}));
    QScopedPointer share(w.driveMeter({"Remote", "Share", "cloud", dir}));
    expect(local && missing && share && !w.driveMeter({"Places", "Home", "home", dir}) &&
               !w.driveMeter({"Remote", "Network", "network", Network::location}) &&
               !w.driveMeter({"Remote", "Bookmark", "cloud", "smb://example.invalid/share"}),
           "Wrong sidebar entries were probed for capacity");
    expect(QTest::qWaitFor([&] {
        return local->summary.contains(" free of ") && share->summary.contains(" free of ") &&
               missing->summary == "Space unavailable";
    }, 3000), "Mounted drives did not report space, or a missing path reported its parent's free space");
    puts("Local, grouped, remote and unavailable drive capacity checks passed");
}

static void testSidebar(const QString &base) {
    testLocalDrives();
    QSettings().clear();
    const auto dir = base + "/Folder with spaces & text";
    expect(QDir().mkpath(dir), "Could not create sidebar test folder");
    Window w(dir);
    w.show();
    loaded(w);
    auto find = [](Window &browser, QString id) -> QWidget * {
        for (int i = 0; i < browser.places->count(); ++i) {
            auto widget = browser.places->itemAt(i)->widget();
            if (widget && widget->property("placeId").toString() == id)
                return widget;
        }
        return nullptr;
    };
    const auto homeId = QString("Places/home");
    const auto driveId = Window::Place("Devices", {}, "drive", "/").id;
    auto homeRow = [&] { return find(w, homeId); };
    auto drive = [&] { return find(w, driveId); };
    testDriveSpace(w, dir);
    expect(meterAfter(w, drive()) && meterAfter(w, drive())->summary.contains(" free of "),
           "File System lost its disk space bar");
    auto blank = w.placeScroll->widget();
    auto choose = [&](QWidget *row, QString label, Fn next = {}) {
        expect(row, "Missing sidebar row");
        QTimer::singleShot(0, [&] {
            auto menu = qobject_cast<QMenu *>(QApplication::activePopupWidget());
            expect(menu, "Missing sidebar menu");
            auto actions = menu->actions();
            for (auto action : menu->actions())
                if (action->menu())
                    actions.append(action->menu()->actions());
            for (auto action : actions) {
                if (action->text() == label) {
                    expect(action->isEnabled(), "Disabled sidebar command");
                    if (next)
                        QTimer::singleShot(0, next);
                    menu->close();
                    action->trigger();
                    return;
                }
            }
            qFatal("Missing sidebar action %s", qPrintable(label));
        });
        auto point = row->rect().center();
        QContextMenuEvent event(QContextMenuEvent::Mouse, point, row->mapToGlobal(point));
        QApplication::sendEvent(row, &event);
        QApplication::processEvents();
    };
    auto trash = qobject_cast<QPushButton *>(find(w, "Places/trash"));
    expect(trash && !trash->icon().isNull(), "Missing Trash icon");
    auto inspectTrash = [] {
        auto dialog = dynamic_cast<TrashDialog *>(QApplication::activeModalWidget());
        expect(dialog && dialog->isVisible(), "Sidebar did not open Trash");
        expect(QTest::qWaitFor([&] { return !dialog->busy; }, 3000), "Trash did not load");
        dialog->reject();
    };
    QTimer::singleShot(0, inspectTrash);
    trash->click();
    choose(trash, "Open Trash", inspectTrash);
    expect(w.path == dir && !trash->isChecked(), "Trash replaced the active directory");
    testTrashWindow(w, base);
    choose(homeRow(), "Copy Location");
    expect(QApplication::clipboard()->text() == home() && w.path == dir,
           "Menu navigated or copied wrong path");
    choose(drive(), "Copy Location");
    expect(QApplication::clipboard()->text() == "/", "Drive path not absolute");
    choose(homeRow(), "Open in New Tab");
    loaded(w);
    expect(w.tabs->count() == 2 && w.path == home(), "Sidebar tab opened wrong directory");
    w.closeTab(1);
    loaded(w);
    choose(homeRow(), "Open in Split View");
    expect(w.other, "Split pane missing");
    loaded(*w.other);
    expect(w.path == dir && w.other->path == home() && w.other->list->columnWidth(0) > 150,
           "Split view replaced active folder or lost filenames");
    w.activateWindow();
    w.other->list->setFocus();
    expect(QTest::qWaitFor([&] { return w.other->list->hasFocus(); }, 1500), "Cannot focus right pane");
    QTest::keyClick(w.other->list, Qt::Key_T, Qt::ControlModifier);
    expect(w.other->tabs->count() == 2 && w.tabs->count() == 1, "Shortcut affected the wrong pane");
    QTest::keyClick(w.other->list, Qt::Key_W, Qt::ControlModifier);
    QTest::keyClick(w.other->list, Qt::Key_F3);
    expect(!w.other && w.path == dir, "F3 did not restore the original pane");
    choose(homeRow(), "Hide");
    expect(!homeRow() && drive(), "Hide did not isolate the clicked place");
    choose(drive(), "Hide Section 'Devices'");
    expect(!drive() && find(w, Window::Place("Remote", {}, "cloud", Network::location).id),
           "Hiding Devices also hid Network or failed to hide the drive");
    Window reopened(dir);
    reopened.show();
    loaded(reopened);
    expect(!find(reopened, homeId) && !find(reopened, driveId), "Hidden items were not remembered");
    reopened.close();
    choose(blank, "Show All Entries");
    expect(homeRow() && drive() && homeRow()->graphicsEffect() && drive()->graphicsEffect() &&
               meterAfter(w, drive()) && meterAfter(w, drive())->graphicsEffect(),
           "Show All did not reveal hidden items");
    choose(homeRow(), "Hide");
    choose(drive(), "Hide Section 'Devices'");
    choose(blank, "Show All Entries");
    expect(homeRow() && drive() && !drive()->graphicsEffect(), "Could not restore hidden places");
    choose(blank, "32 px");
    expect(qobject_cast<QPushButton *>(homeRow())->iconSize().width() == 32, "Icon size ignored");
    choose(blank, "Unlock Panels");
    expect(w.side->maximumWidth() > w.side->minimumWidth(), "Sidebar not unlocked");
    choose(blank, "Lock Panels");
    expect(w.side->maximumWidth() == w.side->minimumWidth(), "Sidebar not locked");

    auto fillForm = [&](QString label) {
        auto form = QApplication::activeModalWidget();
        expect(form, "No entry editor");
        form->findChild<QLineEdit *>("placeLocation")->setText(dir);
        form->findChild<QLineEdit *>("placeLabel")->setText(label);
        form->findChild<QDialogButtonBox *>()->button(QDialogButtonBox::Save)->click();
    };
    choose(blank, "Add Entry…", [&] { fillForm("First"); });
    auto bookmark = [&] { return find(w, Window::Place("Pinned", {}, "pin", dir).id); };
    expect(bookmark() && bookmark()->property("placeName") == "First", "Could not add custom place");
    choose(bookmark(), "Edit…", [&] { fillForm("Renamed"); });
    expect(bookmark()->property("placeName") == "Renamed", "Could not edit custom place");
    choose(bookmark(), "Remove from Places");
    expect(!bookmark() && QFileInfo(dir).isDir(), "Bookmark removal touched the folder");

    const auto mounts = Window::driveEntries("10 1 0:1 / / rw - btrfs /dev/system rw\n"
                                             "11 1 0:2 / /mnt/root-copy rw - btrfs /dev/system rw\n"
                                             "12 1 0:3 / /media/Music\\040disk rw - vfat /dev/sdb1 rw\n"
                                             "13 1 0:4 / /mnt/Network rw - fuse.rclone remote rw\n");
    expect(mounts.size() == 3 && mounts[0].section == "Devices" && mounts[1].section == "Remote" &&
               mounts[2].section == "Devices" && !mounts[0].canUnmount && mounts[1].canUnmount &&
               mounts[1].folder == "/mnt/Network" && mounts[2].canUnmount &&
               mounts[2].folder == "/media/Music disk",
           "Wrong drive capabilities");
    const auto legacyKey = "sidebar/entries/Drives/%2Fmnt%2FNetwork/hidden";
    w.prefs.setValue(legacyKey, true);
    expect(mounts[1].hidden(w.prefs), "Splitting the Drives section revived a hidden share");
    w.prefs.setValue(mounts[1].key() + "hidden", false);
    expect(!mounts[1].hidden(w.prefs), "The new Remote setting could not override an old hide preference");
    w.prefs.remove(legacyKey);
    QTimer::singleShot(0, [] {
        auto msg = qobject_cast<QMessageBox *>(QApplication::activeModalWidget());
        expect(msg && msg->defaultButton() == msg->button(QMessageBox::Cancel),
               "Unmount needs confirmation");
        msg->reject();
    });
    w.releaseDrive(mounts[1], false);
    expect(w.path == dir, "Unmount cancellation changed folders");
    Window::Place grouped("Devices", "AUXSSD", "drive", dir);
    const auto alternate = dir + "/another volume";
    expect(QDir().mkpath(alternate), "Cannot create an alternate mount fixture");
    grouped.otherFolders = {alternate, dir + "/missing"};
    QTimer::singleShot(0, [&] {
        auto menu = qobject_cast<QMenu *>(QApplication::activePopupWidget());
        expect(menu, "No drive menu");
        QMenu *points = nullptr;
        for (auto action : menu->actions()) {
            if (action->text() == "Mount Points")
                points = action->menu();
            if (action->text() == "Unmount")
                expect(!action->isEnabled(), "Grouped volume offered an unsafe unmount");
        }
        expect(points && points->actions().size() == 3 && points->actions()[1]->isEnabled() &&
                   !points->actions()[2]->isEnabled(),
               "Missing alternate mounts or unavailable directory was enabled");
        menu->close();
        points->actions()[1]->trigger();
    });
    w.sidebarMenu(blank->mapToGlobal(blank->rect().center()), grouped);
    loaded(w);
    expect(w.path == alternate, "Mount Points opened the wrong directory");
    w.close();
    puts("Sidebar actions, split view, hidden entries, bookmarks and mount checks passed");
}
