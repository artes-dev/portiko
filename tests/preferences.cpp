#include "../native/desktop.cpp"
#include <QTest>
#include <QAbstractItemModelTester>
#include <unistd.h>

static void expect(bool ok, const char *message) {
    if (!ok)
        qFatal("%s", message);
}

static void edit(Window &window, std::function<void(QWidget *)> change, bool save = true) {
    QTimer::singleShot(0, [&] {
        auto dialog = QApplication::activeModalWidget();
        expect(dialog && dialog->windowTitle() == "Configure Portiko", "Settings did not open");
        change(dialog);
        auto buttons = dialog->findChild<QDialogButtonBox *>();
        buttons->button(save ? QDialogButtonBox::Save : QDialogButtonBox::Cancel)->click();
    });
    window.settings();
}

static void loaded(Window &window) {
    expect(QTest::qWaitFor([&] { return !window.scanner && !window.gitStatus; }, 5000), "Scan timed out");
}

#include "sidebar_checks.hpp"
#include "storage_checks.hpp"
#include "design_checks.hpp"
#include "extension_checks.hpp"
#include "bundled_checks.hpp"
#include "rename_checks.hpp"

static void testAnswers(const QString &base) {
    QSettings().clear();
    QDir dir(base + "/Questions");
    for (auto sub : {"Inter/static", "Empty", "Sample", "SAMPLE"})
        expect(dir.mkpath(sub), "Cannot create question fixture");
    for (auto name : {"Inter/a.ttf", "Inter/b.otf", "Inter/license.txt", "Inter/about.txt",
                      "Inter/static/nested.ttf", "unrelated.pdf"})
        expect(QFile(dir.filePath(name)).open(QFile::WriteOnly), "Cannot make a test file");
    Window w(dir.path());
    w.show();
    loaded(w);
    auto ask = [&](QString prompt) {
        w.prompt->setFocus();
        w.prompt->setText(prompt);
        QTest::keyClick(w.prompt, Qt::Key_Return);
        expect(QTest::qWaitFor([&] { return !w.thinking && w.answerBox->isVisible(); }, 5000),
               "No inline reply");
        expect(w.answerText->textFormat() == Qt::PlainText && !w.prompt->isReadOnly(), "Invalid reply UI");
        return w.answerText->text();
    };
    const QString expected = "Inter contains 2 font files, 2 text files and a subfolder.";
    w.selectNames({"unrelated.pdf"});
    expect(ask("what is in the folder Inter?") == expected && w.selection() == QStringList{"unrelated.pdf"},
           "Question ignored its target or changed the selection");
    for (auto button : w.answerBox->findChildren<QPushButton *>())
        if (button->accessibleName() == "Copy reply")
            button->click();
    expect(QApplication::clipboard()->text() == expected, "Reply was not copied");
    QTest::keyClick(w.prompt, Qt::Key_Escape);
    expect(!w.answerBox->isVisible(), "Escape did not dismiss reply");
    w.selectNames({"Inter"});
    expect(ask("What's in the selected folder?") == expected, "Wrong selection summary");
    w.filter->setText("Empty");
    expect(ask("What's inside inter?") == expected, "Quick filter changed folder scope");
    w.filter->clear();
    expect(ask("What's in sample?").contains("capitalization"), "Ambiguous target guessed");
    expect(ask("What's in Sample?") == "Sample is empty.", "Exact case did not win");
    expect(ask("What's in ../?").contains("couldn't find"), "Outside target accepted");
    w.list->clearSelection();
    expect(ask("find .jpg").contains("couldn't find"), "Empty search reply missing");
    expect(ask("find .pdf").contains("one match") && w.selection() == QStringList{"unrelated.pdf"},
           "Find reply lost the selection");
    // Even a cloud profile without credentials can answer these questions entirely locally.
    w.prefs.setValue("mode", 3);
    expect(ask("How many files are in Inter?") == "Inter contains 4 files.", "Count requested a provider");
    w.askFiles();
    w.navigate(dir.filePath("Empty"));
    loaded(w);
    expect(QTest::qWaitFor([&] { return !w.thinking; }, 5000) && !w.answerBox->isVisible(),
           "Reply leaked across folders");
    expect(ask("What's here?") == "Empty is empty.", "Empty current folder not described");
    w.close();
    puts("Folder questions, selection, copy, local routing and stale replies passed");
}

static void testGrid(const QString &base) {
    QSettings().clear();
    QDir dir(base);
    expect(dir.mkpath("album") && dir.mkpath("other"), "Cannot create albums");
    auto photo = [&](QString path, QSize size, QColor color) {
        QImage image(size, QImage::Format_RGB32);
        image.fill(color);
        expect(image.save(dir.filePath(path)), "Cannot save image");
    };
    photo("album/001.PNG", {640, 320}, Qt::red);
    photo("album/002.png", {320, 640}, Qt::green);
    photo("other/001.PNG", {450, 450}, Qt::blue);
    QFile broken(dir.filePath("album/003.png"));
    expect(broken.open(QFile::WriteOnly), "Cannot create broken image");
    broken.write("invalid");
    broken.close();
    auto original = QFile::encodeName(dir.filePath("album/001.PNG"));
    for (int i = 100; i < 600; ++i) {
        const auto file = dir.filePath(QString("album/%1.png").arg(i));
        expect(::link(original.constData(), QFile::encodeName(file).constData()) == 0,
               "Cannot create album entry");
    }
    Window w(dir.filePath("album"));
    w.show();
    loaded(w);
    auto thumbs = w.thumbnails;
    expect(!w.zoomBar->isVisible() && !thumbs->running && thumbs->cache.isEmpty(),
           "Details triggered image decodes");
    w.view(true);
    auto preview = [&](int row) -> QImage {
        auto source = w.sorted.mapToSource(w.sorted.index(row, 0));
        auto item = thumbs->cache.object(source.row());
        return item ? item->image : QImage{};
    };
    auto ready = [&](int row) {
        expect(QTest::qWaitFor(
                   [&] {
                       return !preview(row).isNull() && thumbs->running == 0 && thumbs->requested.isEmpty();
                   },
                   5000),
               "Visible image not loaded");
    };
    ready(0);
    expect(thumbs->cache.size() < 100 && w.zoomBar->isVisible(), "Grid decoded offscreen items");
    expect(preview(0).width() == 2 * preview(0).height() && preview(1).height() == 2 * preview(1).width(),
           "Thumbnail aspect ratio changed");
    expect(thumbs->cache.contains(w.sorted.mapToSource(w.sorted.index(2, 0)).row()) && preview(2).isNull(),
           "Broken image did not fall back to an icon");
    auto rect = w.grid->visualRect(w.sorted.index(0, 0));
    auto rendered = w.grid->viewport()->grab(rect).toImage();
    expect(rendered.pixelColor(rendered.rect().center()) == QColor(Qt::red), "Grid did not paint image");
    QTest::mouseClick(w.grid->viewport(), Qt::LeftButton, Qt::NoModifier, rect.center());
    w.zoomIn->click();
    expect(w.grid->iconSize().width() == 128 && w.selection() == QStringList{"001.PNG"},
           "Zoom button lost selection");
    QTest::keyClick(w.grid, Qt::Key_Plus, Qt::ControlModifier);
    expect(w.grid->iconSize().width() == 160, "Zoom shortcut failed");
    QTest::keyClick(w.grid, Qt::Key_0, Qt::ControlModifier);
    expect(w.grid->iconSize().width() == defaultGridSize, "Reset failed");
    auto viewport = w.grid->viewport();
    QWheelEvent wheel({10, 10}, viewport->mapToGlobal(QPoint(10, 10)), {}, {0, 120}, Qt::NoButton,
                      Qt::ControlModifier, Qt::NoScrollPhase, false);
    QApplication::sendEvent(viewport, &wheel);
    expect(w.grid->iconSize().width() == 128, "Ctrl+wheel failed");
    QTimer::singleShot(0, [&] {
        auto menu = qobject_cast<QMenu *>(QApplication::activePopupWidget());
        expect(menu, "Grid size menu missing");
        for (auto action : menu->actions())
            if (action->text() == "256 px")
                action->trigger();
        menu->close();
    });
    w.zoomLabel->click();
    expect(w.grid->iconSize().width() == 256 && !w.zoomIn->isEnabled(), "Size menu failed");
    expect(QTest::qWaitFor([&] { return preview(0).width() >= 256; }, 3000),
           "Thumbnail stayed low resolution");
    w.grid->scrollToBottom();
    ready(w.sorted.rowCount() - 1);
    edit(w, [](QWidget *dlg) { dlg->findChild<QCheckBox *>("gridThumbnails")->click(); });
    expect(!thumbs->enabled && thumbs->cache.isEmpty(), "Thumbnail toggle did not clear previews");
    edit(w, [](QWidget *dlg) { dlg->findChild<QCheckBox *>("gridThumbnails")->click(); });
    w.grid->scrollToTop();
    w.grid->viewport()->repaint();
    expect(thumbs->running > 0 && thumbs->running <= 2, "Unexpected number of concurrent decoders");
    w.navigate(dir.filePath("other"));
    loaded(w);
    ready(0);
    expect(preview(0).pixelColor(0, 0) == QColor(Qt::blue) && thumbs->cache.size() == 1,
           "Stale thumbnail crossed folders");
    w.close();
    Window again(dir.filePath("other"));
    expect(again.grid->iconSize().width() == 256 && again.active() == again.grid,
           "Grid size or view was not saved");
    again.close();
    puts("Grid rendering, zoom, lazy loading, fallback and invalidation passed");
}

int main(int argc, char **argv) {
    // The window launches itself with worker flags. Delegate those to the real Blood executable.
    const bool storage = argc == 2 && QByteArray(argv[1]) == "--test-storage";
    if (argc > 1 && !storage) {
        execv("build/bloodfile", argv);
        return 1;
    }
    QTemporaryDir root;
    expect(root.isValid(), "Missing temporary directory");
    for (const auto &name : {"HOME", "XDG_CONFIG_HOME", "XDG_CACHE_HOME", "XDG_DATA_HOME"})
        qputenv(name, root.path().toUtf8());
    QApplication app(argc, argv);
    app.setApplicationName("Bloodfile");
    app.setApplicationDisplayName("Portiko");
    app.setOrganizationName("Bloodfile");
    app.setQuitOnLastWindowClosed(false);
    syncColors(app.palette());
    const auto originalPalette = app.palette();
    QDir dir(root.filePath("files"));
    expect(dir.mkpath("subfolder"), "Cannot make test folder");
    for (auto name : {"file10.md", "file2.md", ".secret"}) {
        QFile f(dir.filePath(name));
        expect(f.open(QIODevice::WriteOnly), "Cannot make test files");
        f.write("# Title\n\n");
        f.write(QByteArray("A paragraph.\n\n").repeated(90));
    }
    if (storage) {
        testStorage(dir.path());
        return 0;
    }
    Window w(dir.path());
    w.show();
    loaded(w);
    expect(w.sorted.rowCount() == 3 && w.list->isColumnHidden(5), "Wrong default visibility");
    expect(!w.preview && !w.manager, "Unused inspector or network client initialized at startup");
    {
        QAbstractItemModelTester tester(&w.sorted, QAbstractItemModelTester::FailureReportingMode::Fatal);
        expect(w.selectNames({"file10.md", "file2.md"}), "Cannot select files for filtering");
        w.filter->setText("E2.");
        expect(w.sorted.rowCount() == 1 && w.selection() == QStringList{"file2.md"},
               "Case-insensitive filter lost the matching selection");
        expect(w.clearFilter->isVisible(), "Filter clear action missing");
        w.clearFilter->trigger();
        expect(w.filter->text().isEmpty() && !w.clearFilter->isVisible(), "Filter did not clear");
        QPersistentModelIndex current(w.list->selectionModel()->selectedRows().first());
        w.list->sortByColumn(0, Qt::DescendingOrder);
        expect(current.data() == "file2.md" && w.selection() == QStringList{"file2.md"} &&
                   w.sorted.index(0, 0).data() == "subfolder",
               "Reverse sort changed a persistent index or selection");
        w.list->sortByColumn(0, Qt::AscendingOrder);
        w.toggleHidden();
        expect(!w.scanner && w.sorted.rowCount() == 4 && w.selectNames({".secret", "file10.md"}),
               "Visibility toggle reread a clean directory or missed dotfiles");
        w.toggleHidden();
        expect(!w.scanner && w.sorted.rowCount() == 3 && w.selection() == QStringList{"file10.md"},
               "Hidden row remained selected or a visible selection was dropped");
        QFile newFile(dir.filePath(".new"));
        expect(newFile.open(QFile::WriteOnly), "Cannot create hidden file");
        newFile.close();
        expect(QTest::qWaitFor([&] { return w.reload.isActive(); }), "Directory change was missed");
        w.toggleHidden();
        loaded(w);
        expect(w.sorted.rowCount() == 5 && w.selection() == QStringList{"file10.md"},
               "Pending directory change lost a file or selection");
        w.toggleHidden();
        expect(newFile.remove(), "Cannot remove hidden file");
        w.list->clearSelection();
    }
    {
        const auto sibling = root.filePath("data & notes");
        expect(QDir().mkpath(sibling), "Cannot create sibling folder");
        auto last = w.crumbButtons.last();
        w.navigate(sibling);
        loaded(w);
        expect(w.crumbButtons.last() == last && last->accessibleName() == sibling,
               "Reused breadcrumb has a stale destination");
        w.travel(-1);
        loaded(w);
        expect(w.path == dir.path() && last->accessibleName() == dir.path() && w.sorted.rowCount() == 3,
               "Back navigation showed the wrong directory");
        last->click();
        expect(w.location->text() == dir.path() && w.address->currentWidget() == w.location,
               "Current breadcrumb lost location editing");
        w.active()->setFocus();
    }
    edit(
        w,
        [](QWidget *dlg) {
            dlg->findChild<QComboBox *>("theme")->setCurrentIndex(1);
            dlg->findChild<QCheckBox *>("dense")->click();
        },
        false);
    expect(app.palette() == originalPalette && !w.prefs.contains("theme") && !w.prefs.contains("dense"),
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
               w.list->verticalHeader()->defaultSectionSize() == qMax(22, w.fontMetrics().height()) + 3,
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
    w.preview->wordWrap->click();
    expect(!w.prefs.value("inspectorWordWrap", true).toBool(), "Word wrap preference was not saved");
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
    // Click the icon. The filename itself is the inline rename target.
    auto cell = w.list->visualRect(w.sorted.index(0, 0));
    auto folder = QPoint(cell.left() + 21, cell.center().y());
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
    expect(!next.preview->wordWrap->isChecked() &&
               next.preview->rendered->lineWrapMode() == QTextEdit::NoWrap,
           "Word wrap preference was not restored");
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
    testDesign(root.path());
    testExtensions(root.path());
    testBundled(root.path());
    testAnswers(root.path());
    testGrid(root.path());
    testRename(root.path());
    testSidebar(root.path());
    puts("Preferences, preview retention, context menus, single click and tab restoration passed");
}
