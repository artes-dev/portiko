// Exercise shipped manifests, direct invocation and both legs of the native
// result picker. All changes are confined to a disposable local repository.
static void testBundled(const QString &base) {
    QSettings().clear();
    QDir dir(base + "/bundled commands");
    expect(dir.mkpath("."), "Missing test directory");
    QImage img(128, 64, QImage::Format_RGB32);
    img.fill(Qt::blue);
    expect(img.save(dir.filePath("sky.png")) &&
               QFile::copy(dir.filePath("sky.png"), dir.filePath("sky copy.png")),
           "Missing picture");
    expect(!QProcess::execute("python3",
                              {"-c",
                               "import sys,zipfile\nwith zipfile.ZipFile(sys.argv[1],'w') as z:\n "
                               "z.writestr('src/index.txt',b'example')\n z.writestr('skip.md',b'hidden')",
                               dir.filePath("bundle.zip")}),
           "Archive creation failed");
    auto git = [&](QStringList args) {
        QStringList flags{"-C", dir.path(),
                          "-c", "user.name=Portiko",
                          "-c", "user.email=test@example.invalid",
                          "-c", "core.hooksPath=/dev/null",
                          "-c", "commit.gpgsign=false"};
        expect(!QProcess::execute("git", flags + args), "Local git fixture failed");
    };
    git({"init", "--quiet"});
    git({"remote", "add", "origin", "git@github.com:example/fixture.git"});
    git({"commit", "--quiet", "--allow-empty", "-m", "Initial"});
    git({"add", "sky.png"});
    git({"commit", "--quiet", "-m", "Add test image"});

    Window w(dir.path());
    w.show();
    loaded(w);
    const QString cloudKey = "actions/bundled/" + Extension::id("cloud-drives.py");
    auto hasCloudLauncher = [&] {
        for (int i = 0; i < w.places->count(); ++i) {
            auto widget = w.places->itemAt(i)->widget();
            if (widget && widget->property("extensionKey").toString() == cloudKey)
                return true;
        }
        return false;
    };
    expect(!hasCloudLauncher(), "Cloud Drives must be opt-in");
    w.prefs.setValue(cloudKey, true);
    w.sidebar();
    expect(hasCloudLauncher(), "Missing Cloud Drives launcher");
    w.prefs.remove(cloudKey);
    w.sidebar();
    expect(!hasCloudLauncher(), "Disabled Cloud Drives launcher still visible");
    expect(!w.branchName.isEmpty(), "Missing Git status");
    auto invoke = [&](QString command, std::function<void(QWidget *)> configure = {}) {
        QMenu menu;
        w.addExtensionActions(menu, "context", w.extensionContext());
        auto actions = menu.actions();
        for (auto a : menu.actions())
            if (a->menu())
                actions.append(a->menu()->actions());
        for (auto action : actions) {
            if (action->property("commandId").toString() != command)
                continue;
            QTimer::singleShot(0, [configure] {
                auto d = QApplication::activeModalWidget();
                expect(!qobject_cast<QMessageBox *>(d), "Extension unexpectedly requested approval");
                if (configure) {
                    expect(d && d->objectName() == "extensionForm", "Missing command options");
                    configure(d);
                }
            });
            action->trigger();
            return;
        }
        qFatal("Missing menu action %s", qPrintable(command));
    };
    auto result = [&](std::function<void(QDialog *)> inspect) {
        bool seen = false;
        QTimer poll;
        QObject::connect(&poll, &QTimer::timeout, [&] {
            auto dlg = qobject_cast<QDialog *>(QApplication::activeModalWidget());
            if (!dlg)
                return;
            poll.stop();
            if (auto msg = qobject_cast<QMessageBox *>(dlg))
                qFatal("Unexpected message %s", qPrintable(msg->text()));
            seen = true;
            inspect(dlg);
            if (dlg->isVisible())
                dlg->reject();
        });
        poll.start(10);
        expect(QTest::qWaitFor([&] { return seen; }, 3500), "Extension dialog timed out");
    };
    invoke("duplicates");
    result([](auto dialog) {
        auto d = dynamic_cast<ExtensionChoices *>(dialog);
        expect(d && d->list->topLevelItemCount() == 2 && d->checked().size() == 1,
               "Duplicate review missing");
        d->apply->click();
    });
    expect(w.selection().size() == 1 && QFileInfo::exists(dir.filePath(w.selection().first())),
           "Duplicate selection failed");
    w.selectNames({"sky.png"});
    invoke("permalink");
    expect(QTest::qWaitFor(
               [] {
                   return QApplication::clipboard()->text().startsWith(
                       "https://github.com/example/fixture/blob/");
               },
               3000),
           "Clipboard permalink failed");
    invoke("history");
    result([](QDialog *d) {
        auto text = d->findChild<QPlainTextEdit *>();
        expect(text && text->toPlainText().contains("Add test image"), "Missing history");
    });
    invoke("compare", [](QWidget *d) {
        auto from = d->findChild<QLineEdit *>("input-from");
        auto to = d->findChild<QLineEdit *>("input-to");
        expect(from && to && from->text() == "HEAD~1" && to->text() == "HEAD", "Revision fields missing");
        from->setText("HEAD");
        d->findChild<QPushButton *>("primary")->click();
    });
    result([](QDialog *d) {
        auto text = d->findChild<QPlainTextEdit *>();
        expect(text && text->toPlainText().contains("No changes between these revisions"),
               "Revisions not passed to worker");
    });
    invoke("resize", [](QWidget *d) { qobject_cast<QDialog *>(d)->reject(); });
    expect(!QFileInfo::exists(dir.filePath("sky-resized.png")), "Cancelled resize created output");
    invoke("resize", [](QWidget *d) {
        auto edge = d->findChild<QSpinBox *>("input-edge");
        expect(edge && edge->maximum() == 16384, "Resize input missing");
        expect(!d->findChild<QLabel *>("permission"), "Options still show permission prompt");
        edge->setValue(32);
        d->findChild<QPushButton *>("primary")->click();
    });
    auto created = [&](QString name) {
        expect(QTest::qWaitFor(
                   [&] {
                       return QFileInfo::exists(dir.filePath(name)) &&
                              w.notice->text().startsWith("Created");
                   },
                   4000),
               "Output missing");
        loaded(w);
    };
    created("sky-resized.png");
    expect(QImage(dir.filePath("sky-resized.png")).size() == QSize(32, 16), "Size setting ignored");
    w.selectNames({"sky.png"});
    // Launch through the manager as well as via right-click.
    QTimer::singleShot(0, [] {
        auto manager = dynamic_cast<ExtensionManager *>(QApplication::activeModalWidget());
        expect(manager, "Manager not shown");
        manager->search->setText("Image Tools");
        manager->commandPicker->setCurrentIndex(manager->commandPicker->findText("Convert images…"));
        expect(manager->run->isEnabled(), "Missing convert command");
        QTimer::singleShot(0, [] {
            auto form = QApplication::activeModalWidget();
            auto format = form->findChild<QComboBox *>("input-format");
            expect(format, "Missing output format");
            format->setCurrentText("JPEG");
            form->findChild<QPushButton *>("primary")->click();
        });
        manager->run->click();
    });
    w.plugins();
    created("sky-converted.jpg");
    w.selectNames({"sky.png"});
    invoke("compress", [](QWidget *d) {
        expect(d->findChild<QSpinBox *>("input-quality"), "Compression missing");
        d->findChild<QPushButton *>("primary")->click();
    });
    created("sky-compressed.webp");
    w.selectNames({"sky.png"});
    invoke("strip");
    created("sky-clean.png");

    w.selectNames({"bundle.zip"});
    invoke("inspect");
    result([](QDialog *dlg) {
        auto picker = dynamic_cast<ExtensionChoices *>(dlg);
        expect(picker && !picker->apply->isEnabled() && picker->list->topLevelItemCount() == 2,
               "Missing archive list");
        picker->findChild<QLineEdit *>()->setText("index");
        expect(picker->list->topLevelItem(1)->isHidden(), "Archive filter failed");
        for (auto button : picker->findChildren<QPushButton *>())
            if (button->text() == "Check visible")
                button->click();
        expect(picker->checked().size() == 1 && picker->apply->isEnabled(), "Wrong archive subset");
        picker->apply->click();
    });
    expect(QTest::qWaitFor(
               [&] {
                   return QFileInfo::exists(dir.filePath("bundle extracted/src/index.txt")) &&
                          w.notice->text().startsWith("Extracted");
               },
               3500) &&
               !QFileInfo::exists(dir.filePath("bundle extracted/skip.md")),
           "Selective extraction failed");
    loaded(w);
    w.close();
    puts(
        "Bundled commands passed through native menus, input fields, result pickers and extension manager");
}
