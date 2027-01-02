// One menu bar for the entire window. Resolve the active pane and its
// extension context when each menu opens, including after a focus change.
static void resetMenu(QMenu &menu) {
    qDeleteAll(menu.findChildren<QMenu *>(QString(), Qt::FindDirectChildrenOnly));
    menu.clear();
}
void showActions() {
    appMenu->menu()->exec(navigation->mapToGlobal(QPoint(0, navigation->height())));
}
void populateMainMenu(QMenu &menu) {
    menu.addAction(QIcon::fromTheme("tab-new", icon("plus")), "New Tab\tCtrl+T", this,
                   [this] { addTab(currentFolder()); });
    menu.addAction(icon("cloud"), "Connect to Server…", this, [this] { connectToServer(); });
    menu.addSeparator();
    for (auto id : {"file", "edit", "view", "go", "tools"}) {
        const auto key = QString::fromLatin1(id);
        auto entry = menu.addMenu(key.left(1).toUpper() + key.mid(1));
        connect(entry, &QMenu::aboutToShow, this, [this, entry, key] {
            resetMenu(*entry);
            populateMenuBar(*entry, key);
        });
    }
    addExtensionActions(menu, "actions", extensionContext());
    menu.addSeparator();
    menuBarToggle(menu);
    menu.addAction(icon("plugin"), "Extensions…\tCtrl+Shift+E", this, [this] { plugins(); });
    menu.addAction(icon("settings"), "Configure Portiko…\tCtrl+,", this, [this] { settings(); });
    menu.addAction("Keyboard Shortcuts", this, [this] { keyboardHelp(); });
}
void showMenuBar(bool visible) {
    if (visible && !menuBar) {
        menuBar = new QMenuBar(this);
        layout()->setMenuBar(menuBar);
        auto add = [this](QString title, QString location) {
            auto menu = menuBar->addMenu(title);
            menu->setObjectName(location);
            connect(menu, &QMenu::aboutToShow, this, [this, menu, location] {
                resetMenu(*menu);
                sidebarTarget()->populateMenuBar(*menu, location);
            });
        };
        add("&File", "file");
        add("&Edit", "edit");
        add("&View", "view");
        add("&Go", "go");
        add("&Tools", "tools");
        add("&Settings", "settings");
        add("&Help", "help");
    }
    if (menuBar)
        menuBar->setVisible(visible);
    appMenu->setVisible(!visible);
    if (other)
        other->appMenu->setVisible(!visible);
}
void toggleMenuBar() {
    const bool visible = !prefs.value("menuBar", false).toBool();
    prefs.setValue("menuBar", visible);
    (owner ? owner : this)->showMenuBar(visible);
}
void menuBarToggle(QMenu &menu) {
    auto a = menu.addAction("Show Menu Bar\tCtrl+M", this, [this] { toggleMenuBar(); });
    a->setCheckable(true);
    a->setChecked(prefs.value("menuBar", false).toBool());
}
void populateMenuBar(QMenu &m, const QString &location) {
    const auto ctx = extensionContext();
    const auto names = specialView() ? selection() : ctx.names;
    if (location == "file") {
        m.addAction(icon("plus"), "New Tab\tCtrl+T", this, [this] { addTab(currentFolder()); });
        auto create = m.addMenu(icon("folder"), "Create New");
        create->setEnabled(!readOnlyLocation());
        fillNewMenu(*create, ctx);
        m.addSeparator();
        m.addAction(icon("pin"),
                    pinned().contains(currentFolder()) ? "Unpin This Folder\tCtrl+D"
                                                       : "Pin This Folder\tCtrl+D",
                    this, [this] { favorite(); });
        m.addAction("Properties\tAlt+Enter", this, [this, names] { properties(names); });
        m.addAction("Close Tab\tCtrl+W", this, [this] { closeTab(tabs->currentIndex()); });
    } else if (location == "edit") {
        auto selection = m.addMenu("Selection");
        selection->setEnabled(!names.isEmpty() && !readOnlyLocation());
        if (selection->isEnabled())
            fileContext(*selection, names);
        m.addSeparator();
        m.addAction(QIcon::fromTheme("edit-cut"), "Cut\tCtrl+X", this, [this] {
             copy(true);
         })->setEnabled(!readOnlyLocation() && !names.isEmpty());
        m.addAction(icon("copy"), "Copy\tCtrl+C", this, [this] {
             copy(false);
         })->setEnabled(!names.isEmpty());
        pasteAction(m, pasteTarget(), "Paste\tCtrl+V");
        m.addAction(icon("link"), "Copy Location\tCtrl+Shift+C", this,
                    [this, names] { copyLocation(names); });
        m.addSeparator();
        m.addAction("Select All\tCtrl+A", this, [this] { active()->selectAll(); });
        if (showingRecent()) {
            m.addSeparator();
            if (!names.isEmpty())
                m.addAction("Remove from Recent Files", this, [this, names] { changeRecent(names); });
            m.addAction("Clear Recent Files…", this, [this] { changeRecent(); });
        }
    } else if (location == "view") {
        if (!specialView()) {
            fillViewMenu(m);
            fillSortMenu(*m.addMenu("Sort By"));
        }
        m.addAction(icon("refresh"), "Refresh\tF5", this, [this] { load(true); });
    } else if (location == "go") {
        m.addAction(icon("back"), "Back\tAlt+Left", this, [this] {
             travel(-1);
         })->setEnabled(back->isEnabled());
        m.addAction(icon("next"), "Forward\tAlt+Right", this, [this] {
             travel(1);
         })->setEnabled(forward->isEnabled());
        m.addAction(icon("up"), "Parent Folder\tAlt+Up", this, [this] { up(); })->setEnabled(!specialView());
        m.addAction(icon("home"), "Home\tAlt+Home", this, [this] { navigate(home()); });
        m.addAction(icon("recent"), "Recent Files", this, [this] { navigate(RecentTree::location); });
        m.addAction(icon("network"), "Network", this, [this] { navigate(Network::location); });
        m.addAction(icon("cloud"), "Connect to Server…", this, [this] { connectToServer(); });
        m.addAction(icon("trash"), "Trash", this, [this] { openTrash(); });
        m.addAction("Edit Location\tCtrl+L", this, [this] { editPath(); });
    } else if (location == "tools") {
        m.addAction(icon("terminal"), "Open Terminal Here\tF4", this, [this] { terminal(); });
        auto git = m.addMenu(icon("git"), "Git");
        git->setEnabled(!branchName.isEmpty() && search.isEmpty());
        if (git->isEnabled())
            fillGitMenu(*git);
        m.addAction(icon("plugin"), "Extensions…\tCtrl+Shift+E", this, [this] { plugins(); });
    } else if (location == "settings") {
        menuBarToggle(m);
        m.addAction(icon("settings"), "Configure Portiko…\tCtrl+,", this, [this] { settings(); });
    } else if (location == "help") {
        m.addAction("Keyboard Shortcuts", this, [this] { keyboardHelp(); });
    }
    addExtensionActions(m, location, ctx);
    if (location == "file" && m.parent() == (owner ? owner : this)->menuBar) {
        m.addSeparator();
        m.addAction(QIcon::fromTheme("application-exit"), "&Quit\tCtrl+Q", this,
                    [this] { window()->close(); });
    }
}
