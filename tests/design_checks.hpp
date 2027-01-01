static void testDesign(const QString &base) {
    QSettings().clear();
    QDir root(base + "/inspector");
    expect(root.mkpath("Components"), "Inspector fixture unavailable");
    QFile config(root.filePath("config.toml"));
    expect(config.open(QFile::WriteOnly), "Cannot create TOML fixture");
    config.write("[appearance]\ntheme = \"graphite\"\ncount = 42\nenabled = true\n");
    config.close();
    {
        QPdfWriter writer(root.filePath("report.pdf"));
        QPainter p(&writer);
        p.fillRect(p.viewport(), Qt::red);
        writer.newPage();
        p.fillRect(p.viewport(), Qt::blue);
    }
    auto desktop = qgetenv("XDG_CURRENT_DESKTOP");
    qputenv("XDG_CURRENT_DESKTOP", "KDE");
    auto systemPalette = [&](QByteArray background) {
        QSaveFile file(base + "/kdeglobals");
        expect(file.open(QFile::WriteOnly), "Cannot write test KDE palette");
        file.write("[Colors:Window]\nBackgroundNormal=" + background +
                   "\n[Colors:View]\nBackgroundNormal=" + background + "\n");
        expect(file.commit(), "Cannot replace test KDE palette");
    };
    systemPalette("20,30,40");
    QSettings().setValue("pane", true);
    Window w(root.path());
    w.show();
    loaded(w);
    expect(!lightTheme && !(w.windowFlags() & Qt::FramelessWindowHint) &&
               !w.findChild<QWidget *>("windowButtons") && qApp->styleSheet().isEmpty(),
           "Window manager or native application style was overridden");
    expect(w.windowTitle().endsWith(" — Portiko") && !QIcon(":/portiko/portiko.svg").pixmap(32).isNull(),
           "Portiko title or artwork missing");
    expect(w.tabStrip->isHidden() && w.newButton->isVisible() && w.gridBtn->isVisible() &&
               w.appMenu->isVisible() && w.navigation->isVisible(),
           "Navigation tools missing");
    w.addTab(root.filePath("Components"));
    loaded(w);
    expect(w.tabs->isVisible() && w.tabs->count() == 2, "Second tab is inaccessible");
    QTest::keyClick(w.active(), Qt::Key_PageUp, Qt::ControlModifier);
    loaded(w);
    expect(w.tabs->currentIndex() == 0, "Previous tab shortcut unavailable");
    QTest::keyClick(w.active(), Qt::Key_PageDown, Qt::ControlModifier);
    loaded(w);
    expect(w.tabs->currentIndex() == 1, "Next tab shortcut unavailable");
    w.tabs->tabCloseRequested(1);
    loaded(w);
    expect(!w.tabStrip->isVisible() && w.path == root.path(), "Single tab bar still present");
    w.togglePlaces();
    expect(w.side->isHidden(), "Places didn't hide");
    w.togglePlaces();
    expect(w.side->isVisible(), "Places didn't return");
    auto original = w.size();
    w.resize(650, 480);
    expect(QTest::qWaitFor([&] { return w.side->isHidden() && w.views->width() >= 215; }) &&
               w.prefs.value("sidebar/visible").toBool() && w.appMenu->isVisible(),
           "Tiling obscured file names or lost the sidebar preference");
    w.resize(original);
    expect(QTest::qWaitFor([&] { return w.side->isVisible(); }), "Sidebar didn't return after expanding");
    auto main = w.appMenu->menu();
    for (int i = 0; i < 2; ++i) {
        main->aboutToShow();
        expect(main->findChildren<QMenu *>(QString(), Qt::FindDirectChildrenOnly).size() == 5,
               "Main menu lost or duplicated a submenu");
    }
    edit(w, [](QWidget *dlg) {
        auto picker = dlg->findChild<QComboBox *>("theme");
        expect(picker->currentData() == "system" && picker->itemText(0) == "Graphite Dark" &&
                   picker->itemText(1) == "Porcelain Light",
               "Missing theme names");
        picker->setCurrentIndex(picker->findData("system"));
    });
    expect(!lightTheme && w.prefs.value("theme") == "system", "Dark KDE palette not used");
    w.selectNames({"config.toml"});
    expect(QTest::qWaitFor([&] { return w.preview->source->isVisible(); }, 3000), "Missing config preview");
    auto source = w.preview->source;
    expect(source->numbers->isVisible() && !source->document()->firstBlock().layout()->formats().empty() &&
               !source->document()->findBlockByNumber(2).layout()->formats().empty(),
           "Missing syntax colors");
    expect(w.typeValue->text() == "TOML file" && w.info->text().contains("selected"), "Missing metadata");
    systemPalette("245,245,250");
    expect(QTest::qWaitFor([&] { return lightTheme; }, 3000), "Missed live KDE palette change");
    expect(QTest::qWaitFor([&] { return w.list->palette().base().color() == QColor(245, 245, 250); }),
           "Native view palette ignored");
    Entry folder;
    folder.kind = 1;
    const auto face = folder.symbol().pixmap(96).toImage();
    const auto fill = face.pixelColor(face.rect().center());
    expect(fill.alpha() > 200 && fill.blue() > fill.red() + 40 && qGray(fill.rgb()) < 190,
           "Folder face disappears on a light background");
    expect(QTest::qWaitFor(
               [&] {
                   return w.fileName->text() == "config.toml" && source->colors->light &&
                          source->isVisible();
               },
               1000),
           "Theme lost selection");
    for (auto b : w.propertiesBox->findChildren<QPushButton *>())
        if (b->accessibleName() == "Copy full path")
            b->click();
    expect(QApplication::clipboard()->text() == config.fileName(), "Inspector copied wrong path");
    auto file = QFile::encodeName(config.fileName());
    if (::lgetxattr(file.constData(), "user.xdg.tags", nullptr, 0) < 0 && errno == ENODATA) {
        auto changeTags = [&](const QString &text) {
            expect(QTest::qWaitFor([&] { return w.editTags->isEnabled(); }, 3000),
                   "Tag editor unavailable");
            QTimer::singleShot(0, [&] {
                auto dlg = qobject_cast<QInputDialog *>(QApplication::activeModalWidget());
                expect(dlg, "Tag dialog missing");
                dlg->setTextValue(text);
                dlg->accept();
            });
            w.editTags->click();
            expect(QTest::qWaitFor([&] { return w.editTags->isEnabled(); }, 3000), "Tag update timeout");
        };
        changeTags("Config, Project, Config");
        expect(w.tags == QStringList{"Config", "Project"}, "Tags did not save");
        w.inspect();
        expect(QTest::qWaitFor([&] { return w.tags.size() == 2; }), "Tags did not reload");
        changeTags("");
        expect(w.tags.empty() && ::lgetxattr(file.constData(), "user.xdg.tags", nullptr, 0) < 0 &&
                   errno == ENODATA,
               "Tags did not clear");
        puts("Tag writing, deduplication, reload and removal passed");
    }
    if (!QStandardPaths::findExecutable("pdftoppm").isEmpty() &&
        !QStandardPaths::findExecutable("pdfinfo").isEmpty()) {
        w.selectNames({"report.pdf"});
        auto rendered = [&](int page) {
            expect(QTest::qWaitFor(
                       [&] {
                           return !w.previewDelay.isActive() && w.pageIndex == page &&
                                  w.paper->isVisible() && !w.pdfWorker;
                       },
                       7000),
                   "PDF page failed to render");
            auto &img = w.paper->image;
            return img.pixelColor(img.width() / 2, img.height() / 2);
        };
        expect(rendered(1) == QColor(Qt::red) && w.pageTotal == 2 && !w.previousPage->isEnabled(),
               "Wrong PDF cover");
        w.nextPage->click();
        expect(rendered(2) == QColor(Qt::blue) && !w.nextPage->isEnabled(), "PDF did not advance");
        w.load(true);
        loaded(w);
        expect(rendered(2) == QColor(Qt::blue), "Folder refresh reset the selected PDF page");
        w.previousPage->click();
        expect(rendered(1) == QColor(Qt::red), "Previous PDF page failed");
        w.nextPage->click();
        w.selectNames({"config.toml"});
        expect(QTest::qWaitFor([&] { return w.preview->source->isVisible() && !w.pdfWorker; }, 3000) &&
                   w.paper->isHidden() && w.pageControls->isHidden(),
               "Stale PDF preview");
        puts("PDF page rendering, navigation and selection changes passed");
    }
    w.showMaximized();
    expect(QTest::qWaitFor([&] { return w.isMaximized(); }), "Maximize failed");
    w.showNormal();
    expect(QTest::qWaitFor([&] { return !w.isMaximized(); }), "Restore failed");
    w.openSplit(root.path(), &w);
    expect(!w.other->isWindow() && w.splitButton->isChecked() && w.other->splitButton->isChecked(),
           "Split should have one decorated window");
    w.other->togglePane();
    systemPalette("25,25,26");
    expect(QTest::qWaitFor([&] { return !lightTheme && !w.other->preview->source->colors->light; }, 3000),
           "Split ignored live system color change");
    w.closeSplit();
    expect(!w.splitButton->isChecked(), "Split action remained checked");
    w.close();
    qputenv("XDG_CURRENT_DESKTOP", desktop);
    puts("Inspector syntax, metadata, native window controls and live KDE switching passed");
}
