// Exercise the real manager and child dialogs with an isolated user profile.
static void testExtensions(const QString &base) {
    QSettings().clear();
    QSettings().setValue("pane", true);
    auto write = [](QString path, QByteArray bytes) {
        QFile f(path);
        expect(f.open(QFile::WriteOnly) && f.write(bytes) == bytes.size(), "Extension fixture failed");
    };
    QDir dir(base + "/extension test");
    expect(dir.mkpath("."), "Cannot create extension test directory");
    write(dir.filePath("input.demo"), "Hello");
    const auto action = dir.filePath("List & count");
    write(action, "#!/bin/sh\ncat\n");
    const auto script = dir.filePath("render");
    const auto manifest = script + ".json";
    write(script, "#!/bin/sh\nprintf '<b>Demo renderer</b>'\n");
    write(manifest, R"({"version":1,"name":"Demo","extensions":["demo"]})");
    auto confirm = [](bool yes = true) {
        QTimer::singleShot(0, [yes] {
            auto box = qobject_cast<QMessageBox *>(QApplication::activeModalWidget());
            expect(box && box->defaultButton() == box->button(QMessageBox::Cancel), "Unsafe confirmation");
            for (auto b : box->buttons())
                if (box->buttonRole(b) == (yes ? QMessageBox::AcceptRole : QMessageBox::RejectRole)) {
                    b->click();
                    return;
                }
            expect(false, "No confirmation button");
        });
    };
    Window w(dir.path());
    w.show();
    loaded(w);
    auto &prefs = w.prefs;
    const auto folder = w.pluginPath;
    ExtensionManager m(&w, prefs, folder, w.path, 0);
    m.show();
    expect(m.current().bundled && m.current().renderer() && !m.remove->isVisible(),
           "Missing bundled inspector");
    auto builtIn = m.current();
    expect(!builtIn.uninstall(folder, prefs).isEmpty(), "Bundled extension removal allowed");
    m.enabled->click();
    expect(!prefs.value("inspectors/markdown").toBool(), "Legacy inspector setting lost");
    m.enabled->click();
    m.search->setText("nothing matches");
    expect(m.pages->currentWidget() == m.empty, "Filter empty state missing");
    m.search->setText("storage");
    expect(!m.current().renderer() && m.run->isVisible(), "Action filtering failed");
    m.search->clear();
    confirm(false);
    m.addFile(action);
    expect(!QFileInfo::exists(folder + "/List & count"), "Cancelled install wrote a file");
    confirm();
    m.addFile(action);
    const auto a = m.current();
    expect(!a.bundled && !a.renderer() && a.program == folder + "/List & count" && m.remove->isVisible() &&
               QFileInfo(a.program).isExecutable() && !QFileInfo(action).isExecutable(),
           "Action install failed");
    Extension dup;
    expect(Extension::candidate(action, dup).isEmpty() && !dup.install(folder, prefs).isEmpty(),
           "Duplicate action accepted");
    Extension bad;
    expect(QFile::link(action, dir.filePath("link")) &&
               !Extension::candidate(dir.filePath("link"), bad).isEmpty(),
           "Symlink installed");
    write(dir.filePath("bad.json"), R"({"version":1,"name":"Bad","extensions":["invalid.file"]})");
    expect(!Extension::candidate(dir.filePath("bad.json"), bad).isEmpty(), "Malformed manifest accepted");
    m.enabled->click();
    expect(!m.run->isEnabled() && !a.enabled(prefs), "Action disable failed");
    m.enabled->click();
    QTimer::singleShot(0, [&] {
        auto d = QApplication::activeModalWidget();
        auto input = d->findChild<QComboBox *>("extensionInput");
        auto timeout = d->findChild<QComboBox *>("extensionTimeout");
        auto json = d->findChild<QPlainTextEdit *>();
        auto save = d->findChild<QDialogButtonBox *>()->button(QDialogButtonBox::Save);
        expect(input && timeout && json, "Missing action configuration");
        input->setCurrentIndex(input->findData("required"));
        timeout->setCurrentIndex(timeout->findData(9));
        json->setPlainText("not JSON");
        save->click();
        expect(d->isVisible() && a.input(prefs) == "auto", "Invalid settings committed a partial change");
        json->setPlainText(R"({"style":"short"})");
        save->click();
    });
    m.configure->click();
    expect(!m.run->isEnabled() && a.timeout(prefs) == 9 && a.input(prefs) == "required",
           "Action options not applied");
    confirm();
    m.addFile(manifest);
    const auto r = m.current();
    expect(r.renderer() && !r.bundled && !r.enabled(prefs) && r.approved(),
           "Custom renderer automatically enabled or missing");
    confirm(false);
    m.enabled->click();
    expect(!r.enabled(prefs), "Approval bypassed");
    confirm();
    m.enabled->click();
    QTimer::singleShot(0, [&] {
        auto d = QApplication::activeModalWidget();
        auto line = d->findChild<QLineEdit *>();
        auto save = d->findChild<QDialogButtonBox *>()->button(QDialogButtonBox::Save);
        line->setText("*.demo");
        save->click();
        expect(d->isVisible(), "Invalid suffix accepted");
        line->setText(".DEMO, example, demo");
        save->click();
    });
    m.configure->click();
    expect(r.types(prefs) == QStringList{"demo", "example"}, "Inspector suffixes not normalized");
    m.close();
    prefs.sync();
    w.selectNames({"input.demo"});
    auto manage = [&](std::function<void(ExtensionManager &)> fn) {
        QTimer::singleShot(0, [&] {
            auto dlg = dynamic_cast<ExtensionManager *>(QApplication::activeModalWidget());
            expect(dlg && dlg->selected == 1, "Wrong management window or selection");
            fn(*dlg);
            if (dlg->isVisible())
                dlg->reject();
        });
        w.plugins();
    };
    manage([&](auto &dlg) {
        dlg.search->setText("example");
        expect(dlg.current().key == r.key && dlg.enabled->isChecked(), "Inspector not restored");
        dlg.enabled->click();
        confirm();
        dlg.enabled->click();
    });
    expect(QTest::qWaitFor(
               [&] {
                   return w.preview->rendered->isVisible() &&
                          w.preview->rendered->toPlainText() == "Demo renderer";
               },
               3000),
           "Custom preview not activated");
    write(r.program, "#!/bin/sh\necho replaced\n");
    w.inspect();
    expect(
        QTest::qWaitFor(
            [&] { return w.preview->source->isVisible() && w.preview->notice->text().contains("changed"); },
            3000),
        "Modified renderer ran");
    manage([&](auto &dlg) {
        dlg.search->setText("List & count");
        expect(dlg.current().key == a.key && dlg.run->isEnabled(), "Action not restored");
        confirm(false);
        dlg.run->click();
        expect(dlg.requested.program.isEmpty(), "Cancelled action ran");
        confirm();
        dlg.run->click();
    });
    bool received = false;
    QTimer closeOutput;
    QObject::connect(&closeOutput, &QTimer::timeout, &w, [&] {
        auto dialog = qobject_cast<QDialog *>(QApplication::activeModalWidget());
        if (!dialog)
            return;
        auto text = dialog->findChild<QPlainTextEdit *>();
        expect(text && dialog->windowTitle() == a.name, "Action failed");
        auto request = QJsonDocument::fromJson(text->toPlainText().toUtf8()).object();
        received = request["selection"].toArray() == QJsonArray{"input.demo"} &&
                   request["directory"] == w.path && request["settings"].toObject()["style"] == "short";
        dialog->accept();
    });
    closeOutput.start(10);
    expect(QTest::qWaitFor([&] { return received; }, 3000), "Action lost settings or selection");
    closeOutput.stop();
    manage([&](auto &dlg) {
        for (auto e : {a, r}) {
            dlg.search->setText(e.name);
            confirm(false);
            dlg.remove->click();
            expect(QFileInfo::exists(e.program), "Cancelled removal lost the installed copy");
            confirm();
            dlg.remove->click();
            expect(!QFileInfo::exists(e.program) && !prefs.contains(e.key), "Removal failed");
        }
    });
    expect(QFileInfo::exists(script) && QFileInfo::exists(manifest) && QFileInfo::exists(action) &&
               w.inspectors.size() == Extension::shippedInspectors().size(),
           "Removal changed original files or left an inspector registered");
    w.close();
    puts(
        "Extension discovery, approval, configuration, action input, preview integrity and removal passed");
}
