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
    ExtensionManager m(&w, prefs, folder, w.extensionContext());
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
    expect(QFile::link(action, base + "/link") && !Extension::candidate(base + "/link", bad).isEmpty(),
           "Symlink installed");
    write(base + "/bad.json", R"({"version":1,"name":"Bad","extensions":["invalid.file"]})");
    expect(!Extension::candidate(base + "/bad.json", bad).isEmpty(), "Malformed manifest accepted");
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
        dlg.run->click();
        expect(dlg.requested.program == a.program, "Run did not launch the action directly");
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

    // Opening the menu must not run the program. Triggering the action
    // launches it directly and results must stay in the originating pane.
    const auto tool = base + "/native-menu-test";
    write(tool, R"(#!/usr/bin/env python3
import json,sys
request=json.load(sys.stdin)
command=request["command"]
if command=="copy":
    print(request["selection"][0],end="")
elif command=="choose":
    print(json.dumps(["render.json"]))
elif command=="info":
    print("Checked "+request["selection"][0])
elif command!="reload":
    sys.exit("Unknown extension command")
)");
    write(tool + ".json", R"({
        "version":1, "name":"Inspector toolkit",
        "commands":[
          {"id":"copy","label":"Copy A & B","icon":"copy","menus":["tools","context","actions"],"when":"file","extensions":["demo"],"result":"clipboard"},
          {"id":"choose","label":"Select manifest","menus":["view","new"],"result":"select"},
          {"id":"info","label":"Show info","menus":["edit"],"when":"selection","result":"status"},
          {"id":"reload","label":"Reload list","menus":["file"],"result":"refresh"}
        ]
    })");
    w.toggleMenuBar();
    expect(w.menuBar && w.menuBar->isVisible() && prefs.value("menuBar").toBool(), "Missing menu bar");
    auto barMenu = [&](QString id) {
        auto menu = w.menuBar->findChild<QMenu *>(id);
        expect(menu, "Menu bar entry missing");
        menu->aboutToShow();
        return menu;
    };
    auto find = [](QMenu *menu, QString command) -> QAction * {
        for (auto a : menu->actions())
            if (a->property("commandId").toString() == command)
                return a;
        return nullptr;
    };
    expect(!find(barMenu("tools"), "copy"), "Unexpected command before install");
    Extension toolkit;
    manage([&](auto &dlg) {
        confirm();
        dlg.addFile(tool + ".json");
        toolkit = dlg.current();
        expect(dlg.commandPicker->isVisible() && dlg.commandPicker->count() == 4,
               "Commands missing in manager");
    });
    auto copyAction = find(barMenu("tools"), "copy");
    expect(copyAction && copyAction->text() == "Copy A && B" && !copyAction->icon().isNull(),
           "Native label or icon missing");
    QApplication::clipboard()->setText("unchanged");
    for (bool general : {false, true}) {
        QTimer::singleShot(0, [&] {
            auto popup = qobject_cast<QMenu *>(QApplication::activePopupWidget());
            expect(popup && find(popup, "copy"), "Missing context or Actions command");
            popup->close();
        });
        if (general)
            w.showActions();
        else
            w.menu(w.mapToGlobal(QPoint(15, 15)));
    }
    expect(QApplication::clipboard()->text() == "unchanged", "Menu discovery ran a command");
    copyAction->trigger();
    expect(QTest::qWaitFor([&] { return QApplication::clipboard()->text() == "input.demo"; }, 3000),
           "Clipboard result failed");
    QMenu creation;
    w.fillNewMenu(creation, w.extensionContext());
    expect(find(&creation, "choose"), "New menu contribution missing");
    auto invoke = [&](QString menu, QString command) {
        auto act = find(barMenu(menu), command);
        expect(act, "Missing contributed command");
        act->trigger();
    };
    invoke("edit", "info");
    expect(QTest::qWaitFor([&] { return w.notice->text() == "Checked input.demo"; }, 3000),
           "Status command failed");
    // Simulate a watcher reload between dispatch and delivery. The old
    // response must not take over the selection of the new file model.
    invoke("view", "choose");
    w.load(true);
    loaded(w);
    expect(QTest::qWaitFor(
               [&] {
                   for (auto p : w.findChildren<QProcess *>())
                       if (p->program() == toolkit.program)
                           return false;
                   return true;
               },
               3000) &&
               w.selection() == QStringList{"input.demo"},
           "Stale command changed the selection");
    invoke("view", "choose");
    expect(QTest::qWaitFor([&] { return w.selection() == QStringList{"render.json"}; }, 3000),
           "Selection command failed");
    expect(!find(barMenu("tools"), "copy"), "Command still visible on unsupported suffix");
    int gen = w.generation;
    invoke("file", "reload");
    expect(QTest::qWaitFor([&] { return w.generation > gen; }, 3000), "Refresh command failed");
    loaded(w);
    w.selectNames({"input.demo"});
    w.openSplit(dir.path(), &w);
    loaded(*w.other);
    w.other->selectNames({"render.json"});
    QMenu right;
    w.other->populateMenuBar(right, "tools");
    expect(!w.other->menuBar && !w.other->appMenu->isVisible() &&
               !find(&right, "copy") && !find(barMenu("tools"), "copy"),
           "Shared menu bar ignored active split selection");
    w.focusPane(false);
    expect(find(barMenu("tools"), "copy"), "Menu did not follow focus back to left pane");
    w.closeSplit();
    manage([&](auto &dlg) {
        dlg.search->setText("Copy A & B");
        expect(dlg.current().key == toolkit.key, "Command search failed");
        dlg.enabled->click();
    });
    expect(!find(barMenu("tools"), "copy"), "Disabled command still visible");
    manage([&](auto &dlg) {
        dlg.search->setText(toolkit.name);
        confirm();
        dlg.remove->click();
    });
    expect(!find(barMenu("view"), "choose") && !prefs.contains(toolkit.key + "/manifest"),
           "Removed command still registered");
    expect(!find(barMenu("tools"), "largest"), "Background-only storage command shown for selection");
    w.list->clearSelection();
    invoke("tools", "largest");
    expect(QTest::qWaitFor([&] { return w.selection() == QStringList{"render.json"}; }, 3000),
           "Bundled storage command did not select the largest file");
    w.toggleMenuBar();
    expect(w.menuBar->isHidden() && !prefs.value("menuBar").toBool(), "Menu bar did not hide");
    puts("Native extension menus, selection filters, dispatch, results, split panes and removal passed");
    w.close();
    puts(
        "Extension discovery, approval, configuration, action input, preview integrity and removal passed");
}
