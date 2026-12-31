static void testSidebar(const QString &base) {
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
    const auto driveId = Window::Place("Drives", {}, "drive", "/").id;
    auto homeRow = [&] { return find(w, homeId); };
    auto drive = [&] { return find(w, driveId); };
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
    choose(drive(), "Hide Section 'Drives'");
    expect(!drive(), "Drive section still visible");
    Window reopened(dir);
    reopened.show();
    loaded(reopened);
    expect(!find(reopened, homeId) && !find(reopened, driveId), "Hidden items were not remembered");
    reopened.close();
    choose(blank, "Show All Entries");
    expect(homeRow() && drive() && homeRow()->graphicsEffect() && drive()->graphicsEffect(),
           "Show All did not reveal hidden items");
    choose(homeRow(), "Hide");
    choose(drive(), "Hide Section 'Drives'");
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
    expect(mounts.size() == 4 && !mounts[0].canUnmount && mounts[1].canUnmount && !mounts[2].canUnmount &&
               mounts[3].canUnmount && mounts[3].folder == "/media/Music disk",
           "Wrong drive capabilities");
    QTimer::singleShot(0, [] {
        auto msg = qobject_cast<QMessageBox *>(QApplication::activeModalWidget());
        expect(msg && msg->defaultButton() == msg->button(QMessageBox::Cancel),
               "Unmount needs confirmation");
        msg->reject();
    });
    w.releaseDrive(mounts[1], false);
    expect(w.path == dir, "Unmount cancellation changed folders");
    w.close();
    puts("Sidebar actions, split view, hidden entries, bookmarks and mount checks passed");
}
