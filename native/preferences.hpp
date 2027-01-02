// QSettings syncs its lock and data files on the GUI thread. Coalesce view
// changes across both panes and let the new contents paint before saving.
void rememberView(const QString &key, QVariant value) {
    auto host = owner ? owner : this;
    host->pendingView.insert(key, value);
    host->saveView.start(100);
}
void flushView() {
    saveView.stop();
    for (auto it = pendingView.cbegin(); it != pendingView.cend(); ++it)
        prefs.setValue(it.key(), it.value());
    pendingView.clear();
}

// Only the currently visible tab starts a scan. Inactive tabs may be on slow mounts.
void startSession(QString start) {
    const auto startup = prefs.value("startup", "home").toString();
    if (start.isEmpty() && startup == "restore") {
        QSignalBlocker guard(tabs);
        for (const auto &folder : prefs.value("session/folders").toStringList())
            if (QDir::isAbsolutePath(folder) ||
                (Locations::isUrl(folder) && !Locations::normalize(folder).isEmpty()))
                addTab(folder);
        if (!pages.empty()) {
            tabs->setCurrentIndex(qBound(0, prefs.value("session/active").toInt(), tabs->count() - 1));
            activate();
            return;
        }
    }
    if (start.isEmpty() && startup == "custom")
        start = prefs.value("startFolder").toString();
    addTab(start.isEmpty() ? home() : start);
}

void updateCaption() {
    const auto folder = sidebarTarget()->currentFolder();
    setWindowTitle((prefs.value("fullTitle", false).toBool() ? folder : labelOf(folder)) + " — Portiko");
}
void updateAddress() {
    const auto folder = currentFolder();
    (owner ? owner : this)->updateCaption();
    location->setText(folder);
    address->setCurrentIndex(prefs.value("editablePath", false).toBool());
    crumbsForPath();
}

void updateRowHeight() {
    list->verticalHeader()->setMinimumSectionSize(1);
    list->verticalHeader()->setDefaultSectionSize(qMax(22, fontMetrics().height()) +
                                                  (prefs.value("dense", false).toBool() ? 3 : 8));
}

void applyPreferences(bool refreshPreview = false) {
    if (!owner)
        applyTheme();
    singleClick = prefs.value("singleClick", false).toBool();
    files.tooltips = prefs.value("tooltips", true).toBool();
    updateRowHeight();
    configureGridSize(prefs.value("iconSize", defaultGridSize).toInt());
    thumbnails->persistent = prefs.value("cacheThumbnails", true).toBool();
    thumbnails->setEnabled(prefs.value("gridThumbnails", true).toBool());
    const bool foldersFirst = prefs.value("foldersFirst", true).toBool();
    const bool hiddenLast = prefs.value("hiddenLast", false).toBool();
    const bool natural = prefs.value("natural", false).toBool();
    if (foldersFirst != sorted.foldersFirst || hiddenLast != sorted.hiddenLast ||
        natural != sorted.natural) {
        sorted.foldersFirst = foldersFirst;
        sorted.hiddenLast = hiddenLast;
        sorted.natural = natural;
        sorted.invalidate();
    }
    list->sortByColumn(qBound(0, prefs.value("sortColumn", 0).toInt(), files.columnCount() - 1),
                       prefs.value("descending", false).toBool() ? Qt::DescendingOrder
                                                                 : Qt::AscendingOrder);
    updateColumns();
    view(prefs.value("grid", false).toBool());
    if (!other && !owner)
        showInspector(prefs.value("pane", false).toBool());
    else if (path.isEmpty())
        showInspector(false);
    const bool reloadHidden = hidden != prefs.value("hidden", false).toBool();
    hidden = prefs.value("hidden", false).toBool();
    hiddenBtn->setChecked(hidden);
    if (showingRecent()) {
        updateAddress();
        load(true);
    } else if (!path.isEmpty()) {
        updateAddress();
        if (reloadHidden)
            updateHidden();
        else if (refreshPreview)
            inspect();
    }
}

// A dialog owns a draft. Merely visiting a page never writes preferences.
void settings() {
    if (owner) {
        owner->settings();
        return;
    }
    flushView();
    QDialog dlg(this);
    dlg.setWindowTitle("Configure Portiko");
    const int unit = qMax(18, dlg.fontMetrics().height());
    dlg.resize(QSize(43 * unit, 30 * unit).boundedTo(screen()->availableGeometry().size() * 0.9));
    auto outer = column(&dlg, 12);
    outer->setSpacing(16);
    auto body = row();
    body->setSpacing(24);
    outer->addLayout(body, 1);
    auto nav = new QListWidget;
    nav->setObjectName("settingsNav");
    nav->setAccessibleName("Settings Categories");
    nav->setIconSize({22, 22});
    body->addWidget(nav);
    auto sections = new QStackedWidget;
    body->addWidget(sections, 1);
    connect(nav, &QListWidget::currentRowChanged, sections, &QStackedWidget::setCurrentIndex);
    auto buttons = new QDialogButtonBox(QDialogButtonBox::Save | QDialogButtonBox::Cancel);
    buttons->button(QDialogButtonBox::Save)->setObjectName("primary");
    outer->addWidget(buttons);
    connect(buttons, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);

    QList<Fn> writes;
    QVBoxLayout *v = nullptr;
    auto page = [&](QString name, QString symbol) {
        if (v)
            v->addStretch();
        auto section = new QWidget;
        auto item = new QListWidgetItem(icon(symbol), name, nav);
        const int width = nav->fontMetrics().horizontalAdvance(name) + nav->iconSize().width() + 30;
        nav->setFixedWidth(qMax(nav->minimumWidth(), width));
        item->setSizeHint({width - 6, qMax(34, nav->fontMetrics().height() + 12)});
        auto scroll = new QScrollArea;
        scroll->setFrameShape(QFrame::NoFrame);
        scroll->setWidgetResizable(true);
        scroll->setWidget(section);
        section->setAutoFillBackground(false);
        scroll->viewport()->setAutoFillBackground(false);
        sections->addWidget(scroll);
        v = column(section);
        v->setSpacing(12);
        v->addWidget(label(name, "title"));
    };
    auto group = [&](QString text) {
        v->addSpacing(4);
        v->addWidget(label(text, "section"));
    };
    auto check = [&](QString id, QString name, bool initial = false) {
        auto box = new QCheckBox(name);
        box->setObjectName(id);
        box->setChecked(prefs.value(id, initial).toBool());
        writes << [=, this] { prefs.setValue(id, box->isChecked()); };
        return box;
    };
    auto choice = [&](QString id, QString title, QStringList names, QVariantList values, int initial = 0) {
        auto line = row();
        v->addLayout(line);
        auto caption = label(title + ":");
        line->addWidget(caption, 1);
        auto combo = new QComboBox;
        caption->setBuddy(combo);
        combo->setAccessibleName(title);
        combo->setObjectName(id);
        combo->setMinimumWidth(235);
        for (int i = 0; i < names.size(); ++i)
            combo->addItem(names[i], values.at(i));
        const int index = combo->findData(prefs.value(id, values.at(initial)));
        combo->setCurrentIndex(index < 0 ? initial : index);
        line->addWidget(combo);
        writes << [=, this] { prefs.setValue(id, combo->currentData()); };
        return combo;
    };
    auto picker = [&](QString id, QString hint, bool directory) {
        auto field = new QWidget;
        auto line = row(field);
        v->addWidget(field);
        auto edit = new QLineEdit(prefs.value(id).toString());
        edit->setPlaceholderText(hint);
        edit->setAccessibleName(hint);
        edit->setObjectName(id);
        line->addWidget(edit);
        line->addWidget(button("folder", "", "Browse", [&, edit, directory] {
            auto file = directory ? QFileDialog::getExistingDirectory(&dlg, "Select folder", edit->text())
                                  : QFileDialog::getOpenFileName(&dlg, "Select terminal", edit->text());
            if (!file.isEmpty())
                edit->setText(file);
        }));
        writes << [=, this] { prefs.setValue(id, edit->text()); };
        return edit;
    };

    page("Appearance", "image");
    group("Workspace");
    choice("theme", "Color theme", {"Graphite Dark", "Porcelain Light", "Follow system (KDE)"},
           {"dark", "light", "system"}, 2);
    choice("grid", "File view", {"Details", "Grid"}, {false, true});
    QStringList sizes;
    QVariantList pixels;
    for (int size : gridSizes) {
        sizes << QString::number(size) + " px";
        pixels << size;
    }
    choice("iconSize", "Grid thumbnail size", sizes, pixels, gridSizes.indexOf(defaultGridSize));
    v->addWidget(check("gridThumbnails", "Show image thumbnails in Grid", true));
    v->addWidget(check("cacheThumbnails", "Use the desktop thumbnail cache for local images", true));
    v->addWidget(check("dense", "Use compact rows in Details"));
    v->addWidget(check("tooltips", "Show filenames in tooltips", true));
    group("Location");
    v->addWidget(check("editablePath", "Always show an editable address bar"));
    v->addWidget(check("fullTitle", "Show the full path in the window title"));

    page("Files and Sorting", "list");
    group("Sort Order");
    choice("sortColumn", "Sort by", {"Name", "Git status", "Type", "Size", "Modified", "Created"},
           {0, 1, 2, 3, 4, 5});
    choice("descending", "Direction", {"Ascending", "Descending"}, {false, true});
    v->addWidget(check("foldersFirst", "Show folders first", true));
    v->addWidget(check("hidden", "Show hidden files and folders"));
    v->addWidget(check("hiddenLast", "Place hidden items last"));
    v->addWidget(check("natural", "Sort numbers naturally (file2 before file10)"));
    group("Details Columns");
    auto columns = new QGridLayout;
    columns->setVerticalSpacing(10);
    v->addLayout(columns);
    columns->addWidget(check("typeColumn", "Type", true), 0, 0);
    columns->addWidget(check("sizeColumn", "Size", true), 0, 1);
    columns->addWidget(check("gitColumn", "Git status", true), 0, 2);
    columns->addWidget(check("modifiedColumn", "Modified", true), 1, 0);
    columns->addWidget(check("createdColumn", "Created"), 1, 1);

    const auto startupPage = nav->count();
    page("Startup and Tabs", "folder");
    group("When No Folder Is Specified");
    auto startup = choice("startup", "Open", {"Home folder", "Custom folder", "Restore previous tabs"},
                          {"home", "custom", "restore"});
    auto startFolder = picker("startFolder", "Absolute folder path or KIO URL", true);
    auto togglePicker = [=] {
        const bool enabled = startup->currentData() == "custom";
        startFolder->parentWidget()->setEnabled(enabled);
    };
    connect(startup, &QComboBox::currentIndexChanged, &dlg, togglePicker);
    togglePicker();
    auto remember = label("Restore saves the folder paths and active tab from the last window you close. "
                          "Opening a specific folder always takes priority.",
                          "small");
    remember->setWordWrap(true);
    v->addWidget(remember);
    group("Tabs");
    v->addWidget(check("confirmClose", "Ask before closing a window with multiple tabs"));

    const auto behaviorPage = nav->count();
    page("Behavior", "settings");
    group("Navigation");
    choice("singleClick", "Open items", {"Double-click", "Single-click icon or row"}, {false, true});
    v->addWidget(check("doubleClickUp", "Double-click empty space to go up one folder", true));
    v->addWidget(check("recentFiles", "Remember and show recently opened files", true));
    group("Ask Before");
    v->addWidget(check("confirmTrash", "Moving items to the Trash", true));
    v->addWidget(check("confirmMove", "Moving items to a different folder", true));
    v->addWidget(check("confirmExtension", "Changing a filename extension", true));
    group("Terminal (F4)");
    auto terminalPath = picker("terminal", "Auto-detect terminal", false);

    page("Inspector", "panel");
    group("Previews");
    choice("acceleration", "GPU acceleration",
           {"Automatic (video decoding)", "OpenGL video", "OpenGL video, photos and grid", "Off"},
           {"auto", "video", "on", "off"});
    auto gpuHint = label("Automatic uses the system video decoder when available. OpenGL can use more "
                         "memory and take longer to display the first preview.", "small");
    gpuHint->setWordWrap(true);
    v->addWidget(gpuHint);
    v->addWidget(check("pane", "Show the inspector panel"));
    v->addWidget(check("textPreview", "Preview text and run enabled document renderers", true));
    choice("imageLimit", "Image preview limit", {"Off", "8 MiB", "32 MiB", "64 MiB", "128 MiB"},
           {0, 8, 32, 64, 128}, 2);
    auto hint =
        label("F11 toggles the panel. Manage individual renderers, including Markdown, under Extensions.",
              "small");
    hint->setWordWrap(true);
    v->addWidget(hint);

    v->addStretch();
    nav->setCurrentRow(0);
    connect(buttons, &QDialogButtonBox::accepted, &dlg, [&] {
        if (Locations::isUrl(startFolder->text()) && Locations::normalize(startFolder->text()).isEmpty()) {
            nav->setCurrentRow(startupPage);
            problem("Use a valid URL without a password.");
            return;
        }
        if (startup->currentData() == "custom" &&
            (startup->currentData() != prefs.value("startup") ||
             startFolder->text() != prefs.value("startFolder").toString()) &&
            !Locations::isUrl(Locations::normalize(startFolder->text())) &&
            (!QDir::isAbsolutePath(startFolder->text()) || !QFileInfo(startFolder->text()).isDir())) {
            nav->setCurrentRow(startupPage);
            startFolder->setFocus();
            problem("Choose an existing folder or a KIO URL without a password.");
            return;
        }
        const QFileInfo terminalFile(terminalPath->text());
        if (!terminalPath->text().isEmpty() && terminalPath->text() != prefs.value("terminal").toString() &&
            (!terminalFile.isAbsolute() || !terminalFile.isFile() || !terminalFile.isExecutable())) {
            nav->setCurrentRow(behaviorPage);
            terminalPath->setFocus();
            problem("Choose a terminal executable or leave the field empty for automatic detection.");
            return;
        }
        for (const auto &write : writes)
            write();
        if (startup->currentData() != "restore")
            prefs.remove("session");
        prefs.sync();
        dlg.accept();
    });
    const bool previousPane = !pane->isHidden();
    const auto previousGPU = prefs.value("acceleration", "auto").toString();
    const auto previousText = prefs.value("textPreview", true).toBool();
    const auto previousLimit = prefs.value("imageLimit", 32).toInt();
    if (dlg.exec() == QDialog::Accepted) {
        const bool gpuChanged = previousGPU != prefs.value("acceleration").toString();
        if (gpuChanged) {
            stopPlayback();
            if (other)
                other->stopPlayback();
        }
        const bool refresh = gpuChanged || previousPane != prefs.value("pane", false).toBool() ||
                             previousText != prefs.value("textPreview").toBool() ||
                             previousLimit != prefs.value("imageLimit").toInt();
        applyPreferences(refresh);
        if (other) {
            other->applyPreferences(refresh);
            sidebarTarget()->active()->setFocus();
        }
    }
}
