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

    // Multi-selection F2 opens the native form. Preview only the selected
    // regular files and leave all names untouched when the review is cancelled.
    expect(w.selectNames({"photo.raw.jpg", "other.jpg", "Kit.v2"}), "Cannot select batch files");
    QTimer::singleShot(0, &w, [&] {
        auto dialog = qobject_cast<QDialog *>(QApplication::activeModalWidget());
        expect(dialog && dialog->windowTitle() == "Batch Rename", "F2 did not open batch rename");
        auto operation = dialog->findChild<QComboBox *>();
        operation->setCurrentIndex(operation->findData("replace"));
        auto submit = dialog->findChild<QDialogButtonBox *>()->button(QDialogButtonBox::Ok);
        auto fields = dialog->findChildren<QLineEdit *>();
        expect(fields.size() == 2 && fields[1]->isVisible() && !submit->isEnabled(),
               "Missing or invalid replacement fields");
        fields[0]->setText(".jpg");
        fields[1]->setText(".jpeg");
        submit->click();
    });
    QTest::keyClick(w.list, Qt::Key_F2);
    bool reviewed = false;
    QTimer review;
    QObject::connect(&review, &QTimer::timeout, &w, [&] {
        auto dialog = qobject_cast<QDialog *>(QApplication::activeModalWidget());
        if (!dialog)
            return;
        auto table = dialog->findChild<QTableView *>();
        expect(table && table->model()->rowCount() == 2 &&
                   table->model()->index(0, 0).data() == "other.jpg" &&
                   table->model()->index(1, 1).data() == "photo.raw.jpeg",
               "Batch preview included an unrelated item or lost a name");
        reviewed = true;
        dialog->reject();
    });
    review.start(10);
    expect(QTest::qWaitFor([&] { return reviewed; }, 3000), "Missing batch review dialog");
    review.stop();
    expect(dir.exists("other.jpg") && dir.exists("photo.raw.jpg") && w.undo.isEmpty(),
           "Cancelled batch changed files or undo history");
    w.activateWindow();
    w.list->setFocus();
    expect(QTest::qWaitFor([&] { return w.isActiveWindow(); }), "Window did not regain focus");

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
