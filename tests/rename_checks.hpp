static void testRename(const QString &base) {
    QSettings().clear();
    QSettings().setValue("hidden", true);
    QDir dir(base + "/Rename");
    expect(dir.mkpath("Kit.v2"), "Cannot create rename folder");
    for (auto name : {"photo.raw.jpg", "other.jpg", ".env"})
        expect(QFile(dir.filePath(name)).open(QFile::WriteOnly), "Cannot create rename fixture");
    Window w(dir.path());
    w.show();
    w.activateWindow();
    loaded(w);
    const int delay = QApplication::doubleClickInterval();
    QApplication::setDoubleClickInterval(65);
    auto index = [&](QString name) {
        for (int row = 0; row < w.sorted.rowCount(); ++row) {
            const auto idx = w.sorted.index(row, 0);
            if (idx.data() == name)
                return idx;
        }
        qFatal("Missing item: %s", qPrintable(name));
    };
    auto caption = [&](QString name) {
        const auto rect = w.active()->visualRect(index(name));
        return w.active() == w.grid ? QPoint(rect.center().x(), rect.bottom() - 18)
                                    : QPoint(rect.left() + 49, rect.center().y());
    };
    auto click = [&](QPoint pt, Qt::KeyboardModifiers mods = Qt::NoModifier) {
        QTest::mouseClick(w.active()->viewport(), Qt::LeftButton, mods, pt);
    };
    auto selectByName = [&](QString name) {
        click(caption(name));
        QTest::qWait(QApplication::doubleClickInterval() + 40);
        expect(w.path == dir.path() && w.selection() == QStringList{name} &&
                   !w.renameDelay.isActive() && !w.active()->indexWidget(index(name)),
               "First filename click should only select the item");
    };
    auto editor = [&](QString name, QString stem) {
        auto idx = index(name);
        auto view = w.active();
        expect(QTest::qWaitFor([&] { return view->indexWidget(idx) != nullptr; }, 800),
               "Inline editor did not appear");
        auto edit = qobject_cast<QLineEdit *>(view->indexWidget(idx));
        expect(edit && edit->width() >= view->fontMetrics().horizontalAdvance(name),
               "Inline editor clipped the filename");
        expect(edit && edit->hasFocus() && edit->text() == name && edit->selectedText() == stem &&
                   edit->geometry().contains(caption(name)),
               "Wrong name, selection or editor geometry");
        return edit;
    };
    auto renamed = [&](QString oldName, QString newName) {
        expect(QTest::qWaitFor(
                   [&] {
                       return !w.mutation && !w.scanner && !dir.exists(oldName) && dir.exists(newName) &&
                              w.selection() == QStringList{newName};
                   },
                   2000),
               "Rename or selection restoration failed");
        loaded(w);
    };

    // Rename requires exactly one selected item.
    w.list->setFocus();
    expect(w.selectNames({"photo.raw.jpg", "other.jpg", "Kit.v2"}), "Cannot select several items");
    const auto selected = w.selection();
    QMenu menu;
    w.populateMenuBar(menu, "edit");
    for (auto action : menu.actions())
        expect(!action->text().contains("Rename", Qt::CaseInsensitive), "Unexpected group rename action");
    for (auto shortcut : w.findChildren<QShortcut *>())
        expect(shortcut->key() != QKeySequence("Ctrl+Shift+R"), "Removed rename shortcut still registered");
    QTest::keyClick(w.list, Qt::Key_F2);
    expect(w.selection() == selected && !w.mutation && !w.renameDelay.isActive(),
           "F2 changed a multi-selection");
    for (const auto &name : selected)
        expect(!w.list->indexWidget(index(name)) && dir.exists(name), "F2 edited a multi-selected item");

    w.list->clearSelection();
    selectByName("other.jpg");
    selectByName("photo.raw.jpg");
    click(caption("photo.raw.jpg"));
    auto edit = editor("photo.raw.jpg", "photo.raw");
    QTest::keyClicks(edit, "Sunset");
    QTest::keyClick(edit, Qt::Key_Return);
    renamed("photo.raw.jpg", "Sunset.jpg");

    // Escape belongs to the editor, not the global action that clears the filter.
    w.filter->setText("Sun");
    QTest::keyClick(w.list, Qt::Key_F2);
    edit = editor("Sunset.jpg", "Sunset");
    QTest::keyClicks(edit, "cancel");
    QTest::keyClick(edit, Qt::Key_Escape);
    QTest::qWait(30);
    expect(!w.list->indexWidget(index("Sunset.jpg")) && dir.exists("Sunset.jpg") &&
               !dir.exists("cancel.jpg") && w.filter->text() == "Sun",
           "Escape committed or cleared the filter");
    w.filter->clear();
    w.list->clearSelection();
    click(caption(".env"), Qt::ControlModifier);
    QTest::qWait(100);
    expect(!w.list->indexWidget(index(".env")), "Ctrl-click started editing");
    QTest::keyClick(w.list, Qt::Key_F2);
    edit = editor(".env", ".env");
    QTest::keyClick(edit, Qt::Key_Escape);

    w.view(true);
    QTest::qWait(30);
    click(w.grid->visualRect(index("Kit.v2")).center());
    QTest::qWait(100);
    expect(!w.grid->indexWidget(index("Kit.v2")), "Icon click began a rename");
    selectByName("other.jpg");
    selectByName("Kit.v2");
    click(caption("Kit.v2"));
    edit = editor("Kit.v2", "Kit.v2");
    QTest::keyClicks(edit, "Library");
    w.filter->setFocus();
    renamed("Kit.v2", "Library");

    w.view(false);
    w.singleClick = true;
    w.list->clearSelection();
    selectByName("Library");
    click(caption("Library"));
    edit = editor("Library", "Library");
    QTest::keyClick(edit, Qt::Key_Escape);
    w.singleClick = false;
    auto point = caption("Library");
    click(point);
    QTest::mouseDClick(w.list->viewport(), Qt::LeftButton, Qt::NoModifier, point);
    loaded(w);
    QTest::qWait(100);
    expect(w.path == dir.filePath("Library") && !w.renameDelay.isActive(),
           "Double-click did not open the directory");
    w.up();
    loaded(w);

    w.selectNames({"Sunset.jpg"});
    QMenu context;
    w.fileContext(context, w.selection());
    for (auto action : context.actions())
        if (action->text().startsWith("Rename"))
            action->trigger();
    edit = editor("Sunset.jpg", "Sunset");
    auto dismiss = [&](QString to, QString message) {
        bool seen = false;
        QTimer poll;
        QObject::connect(&poll, &QTimer::timeout, [&] {
            if (auto box = qobject_cast<QMessageBox *>(QApplication::activeModalWidget())) {
                seen = box->text().contains(message);
                box->reject();
            }
        });
        poll.start(10);
        edit->setText(to);
        QTest::keyClick(edit, Qt::Key_Return);
        expect(QTest::qWaitFor([&] { return seen; }, 2000), "Missing rename warning");
        loaded(w);
    };
    dismiss("Sunset.txt", "extension");
    expect(dir.exists("Sunset.jpg") && !dir.exists("Sunset.txt"), "Extension warning ignored");
    w.activateWindow();
    expect(QTest::qWaitFor([&] { return w.isActiveWindow(); }), "Window did not regain focus");
    w.renameSelected();
    edit = editor("Sunset.jpg", "Sunset");
    dismiss("other.jpg", "Rename refused");
    expect(dir.exists("Sunset.jpg") && dir.exists("other.jpg"), "Conflict overwrote a file");
    QApplication::setDoubleClickInterval(delay);
    w.close();
    puts("Inline rename, file suffixes, cancellation, activation and conflict handling passed");
}
