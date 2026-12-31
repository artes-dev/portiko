#include "../native/desktop.cpp"
#include <QTest>
#include <unistd.h>

static void expect(bool ok, const char *message) {
    if (!ok)
        qFatal("%s", message);
}

static void edit(Window &window, std::function<void(QWidget *)> change, bool save = true) {
    QTimer::singleShot(0, [&] {
        auto dialog = QApplication::activeModalWidget();
        expect(dialog && dialog->windowTitle() == "Bloodfile settings", "Settings did not open");
        change(dialog);
        auto buttons = dialog->findChild<QDialogButtonBox *>();
        buttons->button(save ? QDialogButtonBox::Save : QDialogButtonBox::Cancel)->click();
    });
    window.settings();
}

static void loaded(Window &window) {
    expect(QTest::qWaitFor([&] { return !window.scanner && !window.gitStatus; }, 5000), "Scan timed out");
}

int main(int argc, char **argv) {
    // The window launches itself with worker flags. Delegate those to the real Blood executable.
    if (argc > 1) {
        execv("build/bloodfile", argv);
        return 1;
    }
    QTemporaryDir root;
    expect(root.isValid(), "Missing temporary directory");
    for (const auto &name : {"HOME", "XDG_CONFIG_HOME", "XDG_CACHE_HOME", "XDG_DATA_HOME"})
        qputenv(name, root.path().toUtf8());
    QApplication app(argc, argv);
    app.setApplicationName("Bloodfile");
    app.setOrganizationName("Bloodfile");
    app.setStyle(new BloodfileStyle);
    app.setQuitOnLastWindowClosed(false);
    setApplicationTheme(false);
    QDir dir(root.filePath("files"));
    expect(dir.mkpath("subfolder"), "Cannot make test folder");
    for (auto name : {"file10.md", "file2.md", ".secret"}) {
        QFile f(dir.filePath(name));
        expect(f.open(QIODevice::WriteOnly), "Cannot make test files");
        f.write("# Title\n\n");
        f.write(QByteArray("A paragraph.\n\n").repeated(90));
    }
    Window w(dir.path());
    w.show();
    loaded(w);
    expect(w.sorted.rowCount() == 3 && w.list->isColumnHidden(5), "Wrong default visibility");
    edit(
        w,
        [](QWidget *dlg) {
            dlg->findChild<QComboBox *>("theme")->setCurrentIndex(1);
            dlg->findChild<QCheckBox *>("dense")->click();
        },
        false);
    expect(!lightTheme && !w.prefs.contains("theme") && !w.prefs.contains("dense"),
           "Cancel wrote settings");
    edit(w, [](QWidget *dlg) {
        for (auto id : {"fullTitle", "editablePath", "hidden", "hiddenLast", "natural", "createdColumn",
                        "pane", "dense"})
            dlg->findChild<QCheckBox *>(id)->click();
        dlg->findChild<QComboBox *>("startup")->setCurrentIndex(2);
        dlg->findChild<QComboBox *>("singleClick")->setCurrentIndex(1);
        dlg->findChild<QComboBox *>("iconSize")->setCurrentIndex(2);
    });
    loaded(w);
    expect(w.grid->iconSize().width() == 72 && w.singleClick && w.address->currentIndex() == 1 &&
               w.windowTitle().startsWith(dir.path()) && !w.list->isColumnHidden(5) &&
               w.list->verticalHeader()->defaultSectionSize() == 29,
           "Settings not applied");
    expect(w.sorted.rowCount() == 4 && w.sorted.index(1, 0).data() == "file2.md" &&
               w.sorted.index(3, 0).data() == ".secret",
           "Natural or hidden sorting failed");
    w.selectNames({"file2.md"});
    expect(QTest::qWaitFor([&] { return w.preview->rendered->isVisible() && !w.preview->worker; }, 4000),
           "Inspector did not render");
    auto scroll = w.preview->rendered->verticalScrollBar();
    scroll->setValue(35);
    edit(w, [](QWidget *dlg) { dlg->findChild<QComboBox *>("theme")->setCurrentIndex(1); });
    expect(lightTheme && w.selection() == QStringList{"file2.md"} && scroll->value() == 35 &&
               w.preview->rendered->isVisible(),
           "Theme switch reset the document or selection");
    // A real right-click should preserve a group and clear it over the background.
    w.selectNames({"file2.md", "file10.md"});
    auto menuAt = [&](QPoint pt, int count, QString action) {
        QTimer::singleShot(0, [&] {
            auto menu = qobject_cast<QMenu *>(QApplication::activePopupWidget());
            expect(menu && w.selection().size() == count, "Wrong menu target");
            bool found = false;
            for (auto entry : menu->actions())
                found |= entry->text().startsWith(action);
            expect(found, "Missing context action");
            menu->close();
        });
        QContextMenuEvent event(QContextMenuEvent::Mouse, pt, w.list->viewport()->mapToGlobal(pt));
        QApplication::sendEvent(w.list->viewport(), &event);
    };
    menuAt(w.list->visualRect(w.sorted.index(1, 0)).center(), 2, "Batch rename");
    menuAt(w.list->visualRect(w.sorted.index(0, 0)).center(), 1, "Open in new tab");
    menuAt(QPoint(5, 240), 0, "Create new");
    auto folder = w.list->visualRect(w.sorted.index(0, 0)).center();
    QTest::mouseClick(w.list->viewport(), Qt::LeftButton, Qt::ControlModifier, folder);
    expect(w.path == dir.path(), "Ctrl-click navigated");
    QTest::mouseClick(w.list->viewport(), Qt::LeftButton, Qt::NoModifier, folder);
    loaded(w);
    expect(w.path == dir.filePath("subfolder"), "Single click failed");
    w.addTab(dir.path());
    loaded(w);
    w.list->sortByColumn(5, Qt::DescendingOrder);
    if (qEnvironmentVariableIsSet("BF_TEST_SETUP")) {
        edit(w, [](QWidget *dlg) {
            dlg->findChild<QComboBox *>("provider")->setCurrentIndex(1);
            auto save = dlg->findChild<QDialogButtonBox *>()->button(QDialogButtonBox::Save);
            dlg->findChild<QPushButton *>("provision")->click();
            expect(!save->isEnabled(), "Setup must finish before saving");
            expect(QTest::qWaitFor([&] { return save->isEnabled(); }, 60000), "Setup timed out");
            expect(QFileInfo(dlg->findChild<QLineEdit *>("server")->text()).isExecutable() &&
                       QFileInfo(dlg->findChild<QLineEdit *>("gguf")->text()).isFile(),
                   "Setup failed");
        });
        expect(w.mode() == 1, "Managed model not saved");
    }
    w.close();
    Window next({});
    next.show();
    loaded(next);
    expect(next.tabs->count() == 2 && next.path == dir.path() && next.tabs->currentIndex() == 1 &&
               next.sorted.sortColumn() == 5 && next.sorted.sortOrder() == Qt::DescendingOrder,
           "Session restore failed");
    expect(next.sorted.index(0, 0).data() == "subfolder" && next.sorted.index(3, 0).data() == ".secret",
           "Descending sort reversed folder or hidden priority");
    Window explicitFolder(dir.filePath("subfolder"));
    loaded(explicitFolder);
    expect(explicitFolder.pages.size() == 1 && explicitFolder.path == dir.filePath("subfolder"),
           "Explicit path ignored");
    explicitFolder.close();
    edit(next, [&](QWidget *dlg) {
        dlg->findChild<QComboBox *>("startup")->setCurrentIndex(1);
        dlg->findChild<QLineEdit *>("startFolder")->setText(dir.path());
        dlg->findChild<QComboBox *>("theme")->setCurrentIndex(0);
    });
    next.close();
    Window custom({});
    loaded(custom);
    expect(!lightTheme && custom.path == dir.path() && !custom.prefs.contains("session/folders"),
           "Custom startup or forgetting session failed");
    custom.close();
    puts("Preferences, preview retention, context menus, single click and tab restoration passed");
}
