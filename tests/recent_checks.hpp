#pragma once

static void testRecentFiles(const QString &base) {
    QSettings prefs;
    prefs.clear();
    prefs.setValue("grid", true);
    prefs.setValue("pane", true);
    QTemporaryDir temp(base + "/recent-ui-XXXXXX");
    expect(temp.isValid(), "Missing temporary folder for Recent Files");
    const QDir dir(temp.path());
    expect(dir.mkpath("sub"), "Missing recent subfolder");
    auto write = [&](QString name) {
        QFile file(dir.filePath(name));
        expect(file.open(QFile::WriteOnly) && file.write("hello") == 5, "Missing recent text file");
        return file.fileName();
    };
    const auto first = write("example.txt"), second = write("sub/example.txt"), third = write("old.txt");
    const auto today = QDate::currentDate();
    const auto noon = QDateTime(today, QTime(12, 0));
    RecentTree tree;
    tree.showEntries({{first, noon}, {second, noon.addDays(-1)}, {third, noon.addDays(-6)}}, {}, true);
    expect(tree.topLevelItemCount() == 3 && tree.topLevelItem(0)->text(0) == "Today" &&
               tree.topLevelItem(1)->text(0) == "Yesterday" &&
               tree.topLevelItem(2)->text(0) == QLocale().toString(today.addDays(-6), QLocale::LongFormat) &&
               tree.topLevelItem(0)->isExpanded() && tree.topLevelItem(0)->child(0)->text(1) == dir.path(),
           "Recent date groups, initial expansion or paths are wrong");
    tree.showEntries(tree.entries, "OLD.TXT", true);
    expect(tree.visibleFiles == 1 && tree.topLevelItemCount() == 1 &&
               tree.topLevelItem(0)->child(0)->text(0) == "old.txt",
           "Filtering left an empty date group");

    Window w(dir.path());
    w.show();
    loaded(w);
    expect(w.active() == w.grid && !w.recent, "Recent view was created during normal startup");
    w.rememberFile(first);
    w.rememberFile(second);
    auto findPlace = [&]() -> QPushButton * {
        for (auto b : w.findChildren<QPushButton *>())
            if (b->property("placeId") == "Places/recent" && b->isVisible())
                return b;
        return nullptr;
    };
    expect(findPlace(), "Missing Recent Files in Places");
    findPlace()->click();
    auto waitForFiles = [&](int count) {
        expect(QTest::qWaitFor([&] {
            return w.showingRecent() && w.recent && w.recent->visibleFiles == count &&
                   w.notice->text() != "Reading…";
        }), "Unexpected recent files in the active tab");
    };
    waitForFiles(2);
    expect(!w.scanner && !w.connecting && w.active() == w.recent && !w.newButton->isEnabled() &&
               w.recent->entries.first().path == second && w.recent->topLevelItem(0)->childCount() == 2,
           "Recent Files did not open as a read-only view, newest first");
    w.recent->setCurrentItem(w.recent->topLevelItem(0));
    QTest::keyClick(w.recent, Qt::Key_Return);
    expect(!w.recent->topLevelItem(0)->isExpanded(), "Enter did not collapse the date");
    w.load(true);
    waitForFiles(2);
    expect(!w.recent->topLevelItem(0)->isExpanded(), "Refresh expanded a collapsed date");
    w.filter->setText("/sub/");
    waitForFiles(1);
    expect(w.recent->topLevelItem(0)->isExpanded(), "Filter match hidden by collapsed group");
    w.recent->setCurrentItem(w.recent->topLevelItem(0)->child(0));
    expect(QTest::qWaitFor([&] { return w.inspectedFile == second; }) &&
               w.selection() == QStringList{second} && w.fileName->text() == "example.txt",
           "Recent inspector lost the file's original folder");
    w.copy(false);
    expect(QApplication::clipboard()->mimeData()->urls() == QList<QUrl>{QUrl::fromLocalFile(second)},
           "Copy used a virtual location");
    w.filter->clear();
    waitForFiles(2);
    expect(w.selection() == QStringList{second} && w.recent->currentIndex().parent().isValid() &&
               w.recent->file(w.recent->currentIndex()).path == second,
           "Filter change discarded the current item or selection");
    auto trigger = [&](QString name) {
        QMenu menu;
        w.recentMenu(menu);
        for (auto action : menu.actions())
            if (action->text() == name) {
                action->trigger();
                return;
            }
        qFatal("Missing recent file action");
    };
    trigger("Open Containing Folder");
    loaded(w);
    expect(w.path == dir.filePath("sub") && w.active() == w.grid &&
               w.selection() == QStringList{"example.txt"} && w.gridBtn->isEnabled(),
           "Reveal did not restore view and select the original file");
    w.travel(-1);
    waitForFiles(2);
    w.recent->setCurrentItem(w.recent->topLevelItem(0)->child(0));
    trigger("Remove from Recent Files");
    waitForFiles(1);
    expect(QFile::exists(second) && w.recent->entries.first().path == first, "Removed the wrong file");
    w.prefs.setValue("recentFiles", false);
    w.applyPreferences();
    waitForFiles(0);
    expect(w.recent->topLevelItem(0)->text(0).contains("turned off"), "Disabled history is unclear");
    w.rememberFile(second);
    w.prefs.setValue("recentFiles", true);
    w.applyPreferences();
    waitForFiles(1);
    QTimer::singleShot(0, [] {
        auto box = qobject_cast<QMessageBox *>(QApplication::activeModalWidget());
        expect(box && box->defaultButton() == box->button(QMessageBox::Cancel), "Missing clear confirmation");
        box->button(QMessageBox::Yes)->click();
    });
    w.changeRecent();
    waitForFiles(0);
    expect(QFile::exists(first) && QFile::exists(second), "Clearing recents removed real files");
    w.close();
    prefs.clear();
    puts("Recent Files date groups, filtering, inspector, copy, navigation and privacy passed");
}
