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
        file.write("[Colors:Window]\nBackgroundNormal=" + background + "\n");
        expect(file.commit(), "Cannot replace test KDE palette");
    };
    systemPalette("20,30,40");
    QSettings().setValue("pane", true);
    Window w(root.path());
    w.show();
    loaded(w);
    expect(!lightTheme && (w.windowFlags() & Qt::FramelessWindowHint) && w.windowButtons->isVisible(),
           "Graphite or title bar unavailable");
    expect(w.windowTitle().endsWith(" — Portiko") && w.logo->isVisible() && w.logo->mark.isValid() &&
               !QIcon(":/portiko/portiko.svg").pixmap(32).isNull(),
           "Portiko title or artwork missing");
    auto wordmark = [&] {
        QImage image(w.logo->size(), QImage::Format_ARGB32_Premultiplied);
        image.fill(Qt::transparent);
        QPainter painter(&image);
        w.logo->mark.render(&painter, image.rect());
        painter.end();
        return image;
    };
    const auto darkMark = wordmark();
    expect(w.newButton->isVisible() && w.gridBtn->isVisible() && w.filterKey->isVisible(),
           "Navigation tools missing");
    edit(w, [](QWidget *dlg) {
        auto picker = dlg->findChild<QComboBox *>("theme");
        expect(picker->itemText(0) == "Graphite Dark" && picker->itemText(1) == "Porcelain Light",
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
    expect(w.logo->mark.isValid() && wordmark() != darkMark, "Wordmark did not follow KDE theme");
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
                       }, 7000),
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
    w.maximize->click();
    expect(QTest::qWaitFor([&] { return w.isMaximized(); }), "Maximize failed");
    w.maximize->click();
    expect(QTest::qWaitFor([&] { return !w.isMaximized(); }), "Restore failed");
    w.openSplit(root.path(), &w);
    expect(w.windowButtons->isHidden() && w.other->windowButtons->isVisible(), "Duplicate title controls");
    w.other->togglePane();
    systemPalette("25,25,26");
    expect(QTest::qWaitFor([&] { return !lightTheme && !w.other->preview->source->colors->light; }, 3000),
           "Split ignored live system color change");
    w.closeSplit();
    expect(w.windowButtons->isVisible(), "Missing controls after closing split");
    w.close();
    qputenv("XDG_CURRENT_DESKTOP", desktop);
    puts("Inspector syntax, metadata, themed window controls and live KDE switching passed");
}
