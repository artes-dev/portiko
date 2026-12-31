// The compact title bar stays unchanged. Create a real Qt menu bar on demand
// and populate each menu when opened, so selection, Git and theme stay current.
void showMenuBar(bool visible) {
    if (visible && !menuBar) {
        menuBar = new QMenuBar(surface);
        menuBar->setNativeMenuBar(false);
        static_cast<QVBoxLayout *>(surface->layout())->insertWidget(1, menuBar);
        auto add = [this](QString title, QString location) {
            auto menu = menuBar->addMenu(title);
            menu->setObjectName(location);
            connect(menu, &QMenu::aboutToShow, this, [this, menu, location] {
                // QMenu::clear drops submenu actions but leaves the owned menus alive.
                qDeleteAll(menu->findChildren<QMenu *>(QString(), Qt::FindDirectChildrenOnly));
                menu->clear();
                populateMenuBar(*menu, location);
            });
        };
        add("&File", "file");
        add("&Edit", "edit");
        add("&View", "view");
        add("&Go", "go");
        add("&Tools", "tools");
    }
    if (menuBar)
        menuBar->setVisible(visible);
}
void toggleMenuBar() {
    const bool visible = !menuBar || menuBar->isHidden();
    prefs.setValue("menuBar", visible);
    auto host = owner ? owner : this;
    host->showMenuBar(visible);
    if (host->other)
        host->other->showMenuBar(visible);
}
void menuBarToggle(QMenu &menu) {
    auto a = menu.addAction("Show menu bar\tCtrl+M", this, [this] { toggleMenuBar(); });
    a->setCheckable(true);
    a->setChecked(menuBar && !menuBar->isHidden());
}
void populateMenuBar(QMenu &m, const QString &location) {
    const auto ctx = extensionContext();
    const auto &names = ctx.names;
    if (location == "file") {
        m.addAction(icon("plus"), "New tab\tCtrl+T", this, [this] { addTab(currentFolder()); });
        auto create = m.addMenu(icon("folder"), "Create new");
        create->setEnabled(!readOnlyLocation());
        fillNewMenu(*create, ctx);
        m.addSeparator();
        m.addAction("Properties\tAlt+Enter", this, [this, names] { properties(names); });
        m.addAction("Close tab\tCtrl+W", this, [this] { closeTab(tabs->currentIndex()); });
    } else if (location == "edit") {
        m.addAction("Cut\tCtrl+X", this, [this] { copy(true); })->setEnabled(!readOnlyLocation() && !names.isEmpty());
        m.addAction(icon("copy"), "Copy\tCtrl+C", this, [this] {
             copy(false);
         })->setEnabled(!names.isEmpty());
        pasteAction(m, path, "Paste\tCtrl+V");
        m.addAction(icon("link"), "Copy location\tCtrl+Shift+C", this,
                    [this, names] { copyLocation(names); });
        m.addSeparator();
        m.addAction("Select all\tCtrl+A", this, [this] { active()->selectAll(); });
        m.addAction("Batch rename…\tCtrl+Shift+R", this, [this] {
             batchRename();
         })->setEnabled(!readOnlyLocation() && search.isEmpty());
        if (!undo.isEmpty())
            m.addAction("Undo batch rename\tCtrl+Z", this, [this] { undoBatch(); });
    } else if (location == "view") {
        fillViewMenu(m);
        fillSortMenu(*m.addMenu("Sort by"));
        m.addAction(icon("refresh"), "Refresh\tF5", this, [this] { load(true); });
        menuBarToggle(m);
    } else if (location == "go") {
        m.addAction(icon("back"), "Back\tAlt+Left", this, [this] {
             travel(-1);
         })->setEnabled(back->isEnabled());
        m.addAction(icon("next"), "Forward\tAlt+Right", this, [this] {
             travel(1);
         })->setEnabled(forward->isEnabled());
        m.addAction(icon("up"), "Parent folder\tAlt+Up", this, [this] { up(); });
        m.addAction(icon("home"), "Home\tAlt+Home", this, [this] { navigate(home()); });
        m.addAction(icon("cloud"), "Connect to Server…", this, [this] { connectToServer(); });
        m.addAction(icon("trash"), "Trash", this, [this] { openTrash(); });
        m.addAction("Edit location\tCtrl+L", this, [this] { editPath(); });
    } else if (location == "tools") {
        m.addAction(icon("terminal"), "Open terminal here\tF4", this, [this] { terminal(); });
        if (!branchName.isEmpty() && search.isEmpty())
            fillGitMenu(*m.addMenu(icon("git"), "Git"));
        m.addAction(icon("plugin"), "Extensions\tCtrl+Shift+E", this, [this] { plugins(); });
        m.addAction(icon("settings"), "Settings\tCtrl+,", this, [this] { settings(); });
    }
    addExtensionActions(m, location, ctx);
}
