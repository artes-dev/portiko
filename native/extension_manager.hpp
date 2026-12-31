#pragma once

// This dialog owns its discovery results. No action is started by discovery,
// installation or configuration. The browser launches the confirmed action.
struct ExtensionManager : QDialog {
    QSettings &prefs;
    const QString folder;
    const ExtensionContext context;
    const int selected;
    QList<Extension> entries;
    QListWidget *list = new QListWidget;
    QLineEdit *search = new QLineEdit;
    QStackedWidget *pages = new QStackedWidget;
    QLabel *count = label("", "meta"), *heading = label("", "title"), *kind = label("", "meta");
    QLabel *summary = label(""), *options = label("", "meta"), *location = label("", "meta");
    QLabel *badge = label("", "extensionBadge"), *hint = label("", "small"), *empty = label("", "meta");
    QCheckBox *enabled = new QCheckBox("Enabled");
    QComboBox *commandPicker = new PreferenceChoice;
    QPushButton *configure, *remove, *run;
    Extension requested;
    ExtensionCommand requestedCommand;
    QJsonObject requestedInputs;
    bool browse = false, refreshPreviews = false;

    ExtensionManager(QWidget *parent, QSettings &settings, QString path, ExtensionContext ctx)
        : QDialog(parent), prefs(settings), folder(std::move(path)), context(std::move(ctx)),
          selected(context.names.size()) {
        setWindowTitle("Extensions");
        setObjectName("extensionManager");
        resize(838, 578);
        auto outer = column(this, 20);
        outer->setSpacing(16);
        auto top = row();
        top->setSpacing(12);
        top->addWidget(label("Extensions", "title"));
        top->addWidget(count);
        top->addStretch();
        top->addWidget(button("refresh", "", "Refresh extensions", [this] {
            refreshPreviews = true;
            reload(currentKey());
        }));
        top->addWidget(button(
            "plus", "Add extension…", "Install an action or inspector",
            [this] {
                const auto file = QFileDialog::getOpenFileName(
                    this, "Add extension", context.directory,
                    "Actions and extension manifests (*);;Extension manifests (*.json)");
                if (!file.isEmpty())
                    addFile(file);
            },
            "primary", primaryInk));
        outer->addLayout(top);

        auto body = row();
        body->setSpacing(22);
        outer->addLayout(body, 1);
        auto rail = new QWidget;
        rail->setFixedWidth(272);
        auto left = column(rail);
        left->setSpacing(10);
        body->addWidget(rail);
        search->setPlaceholderText("Search installed");
        search->setAccessibleName("Search installed extensions");
        search->addAction(icon("search", muted), QLineEdit::LeadingPosition);
        search->setClearButtonEnabled(true);
        left->addWidget(search);
        list->setObjectName("extensionList");
        list->setAccessibleName("Installed extensions");
        list->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        list->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
        left->addWidget(list);
        body->addWidget(pages, 1);
        auto detail = new QWidget;
        pages->addWidget(detail);
        empty->setAlignment(Qt::AlignCenter);
        empty->setWordWrap(true);
        pages->addWidget(empty);
        auto right = column(detail);
        right->setSpacing(12);
        auto title = row();
        title->setSpacing(12);
        badge->setFixedSize(46, 46);
        badge->setAlignment(Qt::AlignCenter);
        title->addWidget(badge);
        auto names = column(nullptr);
        heading->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
        names->addWidget(heading);
        names->addWidget(kind);
        title->addLayout(names, 1);
        title->addWidget(enabled);
        right->addLayout(title);
        for (auto text : {summary, options, hint}) {
            text->setWordWrap(true);
            text->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
        }
        right->addWidget(summary);
        commandPicker->setAccessibleName("Extension command");
        right->addWidget(commandPicker);
        connect(commandPicker, &QComboBox::currentIndexChanged, this, [this] { showCommand(); });
        right->addWidget(label("CONFIGURATION", "section"));
        right->addWidget(options);
        right->addWidget(label("PROGRAM", "section"));
        auto program = row();
        location->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
        program->addWidget(location, 1);
        program->addWidget(button("copy", "", "Copy extension path",
                                  [this] { QApplication::clipboard()->setText(current().program); }));
        right->addLayout(program);
        right->addStretch();
        right->addWidget(hint);
        auto controls = row();
        configure = button("settings", "Configure…", "Configure extension", [this] { configureCurrent(); });
        remove = button("trash", "Remove…", "Remove extension", [this] { removeCurrent(); });
        run = button("arrow", "Run", "Run extension", [this] { requestRun(); }, "primary", primaryInk);
        controls->addWidget(configure);
        controls->addWidget(remove);
        controls->addStretch();
        controls->addWidget(run);
        right->addLayout(controls);
        auto bottom = row();
        outer->addLayout(bottom);
        bottom->addWidget(button("folder", "Open extensions folder", "Open extensions folder", [this] {
            if (!QDir().mkpath(folder)) {
                error("Could not open your extensions folder.");
                return;
            }
            browse = true;
            accept();
        }));
        bottom->addStretch();
        bottom->addWidget(button("", "Close", "Close extensions", [this] { reject(); }));
        for (auto b : findChildren<QPushButton *>()) {
            b->setAutoDefault(false);
            b->setFocusPolicy(Qt::StrongFocus);
        }
        connect(list, &QListWidget::currentRowChanged, this, [this] { showDetails(); });
        connect(search, &QLineEdit::textChanged, this, [this] { filterList(currentKey()); });
        connect(enabled, &QCheckBox::clicked, this, [this](bool checked) {
            const auto e = current();
            if (checked && e.renderer() && !e.bundled &&
                !confirm("Enable automatic previews",
                         "Run " + e.program +
                             " whenever you preview a matching file?\n\nThe program receives document text "
                             "and runs with your account permissions. Only enable code you trust.",
                         "Enable")) {
                enabled->setChecked(false);
                return;
            }
            prefs.setValue(e.key, checked);
            refreshPreviews |= e.renderer();
            updateRow(list->currentRow());
            showDetails();
        });
        reload();
        list->setFocus();
    }

    const Extension &current() const { return entries.at(list->currentRow()); }
    QString currentKey() const { return list->currentRow() < 0 ? QString() : current().key; }
    void error(const QString &message) {
        QMessageBox box(QMessageBox::Warning, "Extensions", "", QMessageBox::Ok, this);
        box.setTextFormat(Qt::PlainText);
        box.setText(message);
        box.exec();
    }
    static bool ask(QWidget *parent, QString title, QString text, QString action) {
        QMessageBox box(QMessageBox::Question, title, "", QMessageBox::Cancel, parent);
        box.setTextFormat(Qt::PlainText);
        box.setText(text);
        auto yes = box.addButton(action, QMessageBox::AcceptRole);
        box.setDefaultButton(QMessageBox::Cancel);
        box.exec();
        return box.clickedButton() == yes;
    }
    bool confirm(QString title, QString text, QString action) { return ask(this, title, text, action); }
    static bool confirmRun(QWidget *parent, const Extension &e, const ExtensionCommand &cmd,
                           const ExtensionContext &ctx, const QSettings &prefs, QJsonObject &values) {
        const QString input =
            e.input(prefs) == "folder"
                ? "the current folder only"
                : ctx.names.isEmpty() ? "the current folder"
                : ctx.names.size() == 1 ? "the current folder and one selected item"
                : QString("the current folder and %1 selected items").arg(ctx.names.size());
        const QString clip = cmd.result == "clipboard" ? " Its output will replace your clipboard." : "";
        QString permission = "This program can read and change files. It receives " + input;
        if (cmd.viewFiles)
            permission += " and the names of visible files";
        permission += "." + clip + "\n\n" + ctx.directory;
        if (!cmd.inputs.isEmpty())
            return extensionForm(parent, e, cmd, e.program + "\n\n" + permission, values);
        return ask(parent, "Run extension",
                   "Run “" + cmd.label + "” using " + e.program + "?\n\n" + permission, "Run");
    }
    static QString symbol(const Extension &e) {
        if (e.renderer())
            return "file";
        return !e.commands.isEmpty() && strokes.contains(e.commands.first().icon) ? e.commands.first().icon
                                                                                  : "terminal";
    }
    void updateRow(int i) {
        const auto &e = entries.at(i);
        auto item = list->item(i);
        const bool active = e.enabled(prefs);
        const auto type = e.renderer() ? "Inspector" : "Action";
        const QString status = active ? "Enabled" : "Disabled";
        item->setData(Qt::AccessibleTextRole, e.name + " · " + type + " · " + status);
        item->setToolTip(e.program.toHtmlEscaped());
        auto cell = new QWidget;
        cell->setAttribute(Qt::WA_TransparentForMouseEvents);
        auto line = row(cell, 12);
        line->setSpacing(10);
        auto pic = label("");
        pic->setPixmap(icon(symbol(e), active ? accent : muted).pixmap(21));
        line->addWidget(pic);
        auto labels = column(nullptr);
        labels->setSpacing(4);
        labels->addStretch();
        auto name = label("", "fieldTitle");
        name->setText(name->fontMetrics().elidedText(e.name, Qt::ElideMiddle, 163));
        labels->addWidget(name);
        labels->addWidget(label(QString(type) + (e.bundled ? "  ·  Bundled" : "  ·  User"), "small"));
        labels->addStretch();
        line->addLayout(labels, 1);
        auto dot = label("", active ? "extensionOn" : "extensionOff");
        dot->setFixedSize(8, 8);
        line->addWidget(dot);
        list->setItemWidget(item, cell);
    }
    void reload(const QString &preferred = {}) {
        prefs.sync();
        QSignalBlocker block(list);
        list->clear();
        entries = Extension::inspectors(folder, prefs) + Extension::actions(folder, prefs);
        for (int i = 0; i < entries.size(); ++i) {
            auto it = new QListWidgetItem(list);
            it->setSizeHint(QSize(0, 62));
            updateRow(i);
        }
        count->setText(QString("%1 installed").arg(entries.size()));
        filterList(preferred);
    }
    void filterList(const QString &preferred) {
        QSignalBlocker block(list);
        const auto term = search->text().trimmed();
        int next = -1;
        for (int i = 0; i < entries.size(); ++i) {
            const auto &e = entries.at(i);
            auto keywords = e.name + (e.renderer() ? " inspector " : " action ") +
                            (e.bundled ? "bundled " : "user ") + e.types(prefs).join(" ");
            for (const auto &c : e.commands)
                keywords += " " + c.label + " " + c.menus.join(" ") + " " + c.suffixes.join(" ");
            const bool match = keywords.contains(term, Qt::CaseInsensitive);
            list->item(i)->setHidden(!match);
            if (match && (next < 0 || e.key == preferred))
                next = i;
        }
        list->setCurrentRow(next);
        if (next >= 0)
            list->scrollToItem(list->item(next));
        showDetails();
    }
    void showDetails() {
        if (list->currentRow() < 0) {
            empty->setText(entries.isEmpty() ? "Add a local action or inspector to get started."
                                             : "No matching extensions.\nTry a different search.");
            pages->setCurrentWidget(empty);
            return;
        }
        pages->setCurrentIndex(0);
        const auto &e = current();
        const bool active = e.enabled(prefs);
        enabled->setChecked(active);
        heading->setText(heading->fontMetrics().elidedText(e.name, Qt::ElideMiddle, 270));
        heading->setToolTip(e.name.toHtmlEscaped());
        badge->setPixmap(icon(symbol(e), accent).pixmap(25));
        kind->setText((e.renderer() ? QString("Inspector") : QString("Action")) +
                      (e.bundled ? "  ·  Bundled" : "  ·  User installed"));
        location->setText(location->fontMetrics().elidedText(e.program, Qt::ElideMiddle, 382));
        location->setToolTip(e.program.toHtmlEscaped());
        remove->setVisible(!e.bundled);
        run->setVisible(!e.renderer());
        commandPicker->setVisible(!e.commands.isEmpty());
        if (e.renderer()) {
            summary->setText(
                e.bundled && e.name == "Markdown"
                    ? "Preview formatted Markdown in the inspector, including tables, task lists and code "
                      "blocks."
                    : "Render matching text files automatically when you select them in the inspector.");
            const auto suffixes = e.types(prefs).join("  ·  ");
            options->setText(options->fontMetrics().elidedText(suffixes, Qt::ElideRight, 454));
            options->setToolTip(suffixes.toHtmlEscaped());
            hint->setText(!prefs.value("textPreview", true).toBool()
                              ? "Text previews are off in Settings → Inspector."
                          : !active ? "Disabled. Matching files open as source."
                                    : "Select a matching file and press F11 to show the inspector.");
        } else {
            summary->setText(
                !e.description.isEmpty() ? e.description
                : e.bundled && e.name == "Storage breakdown"
                    ? "Group files by type, review storage use or select the largest file."
                : e.commands.isEmpty()
                    ? "Run this action on demand and view its output in a copyable results window."
                    : "Choose a command to see where it appears in Portiko.");
            QSignalBlocker guard(commandPicker);
            commandPicker->clear();
            for (const auto &cmd : e.actionCommands())
                commandPicker->addItem(icon(strokes.contains(cmd.icon) ? cmd.icon : "plugin"), cmd.label);
            showCommand();
        }
    }
    void showCommand() {
        if (list->currentRow() < 0 || commandPicker->currentIndex() < 0)
            return;
        const auto &e = current();
        const auto cmd = e.actionCommands().at(commandPicker->currentIndex());
        const auto mode = e.input(prefs);
        const bool active = e.enabled(prefs);
        const bool matches = cmd.matches(context, mode);
        run->setEnabled(active && matches);
        const QString input = mode == "folder"     ? "Folder only"
                              : mode == "required" ? "Selection required"
                                                   : "Folder and selection";
        QStringList locations;
        for (const auto &menu : cmd.menus)
            locations << (menu == "context" ? "Right-click" : menu.left(1).toUpper() + menu.mid(1));
        const QString menus = e.showCommands(prefs) ? locations.join(", ") : "Manager only";
        options->setText(input + QString("   ·   %1 s time limit\n").arg(e.timeout(prefs)) + menus);
        options->setToolTip(menus);
        hint->setText(
            !active                                 ? "Enable this extension to run it."
            : cmd.repository && !context.repository ? "Open a Git repository to use this command."
            : !matches && !cmd.suffixes.isEmpty()
                ? "Select supported files (" + cmd.suffixes.join(", ") + ")."
            : !matches ? "Unavailable for this selection or input setting."
                       : QString("%1   ·   %2")
                             .arg(hint->fontMetrics().elidedText(context.directory, Qt::ElideMiddle, 285),
                                  mode == "folder" ? "Folder only" : QString("%1 selected").arg(selected)));
    }
    void addFile(const QString &source) {
        Extension e;
        if (auto message = Extension::candidate(source, e); !message.isEmpty())
            return error(message);
        if (!confirm(
                "Add extension",
                "Install " + e.name + " from\n" + e.program +
                    "?\n\nExtensions can read and change files with your account permissions. Only install "
                    "code you trust.\n\n" +
                    (e.renderer()
                         ? "This inspector starts disabled. Enable it separately for automatic previews."
                         : "This action asks for confirmation each time it runs."),
                "Install"))
            return;
        if (auto message = e.install(folder, prefs); !message.isEmpty())
            return error(message);
        search->clear();
        reload(e.key);
    }
    void removeCurrent() {
        const auto e = current();
        if (e.bundled ||
            !confirm("Remove extension",
                     "Move the installed copy to the Trash and clear its configuration?\n\n" + e.program,
                     "Remove"))
            return;
        if (auto message = e.uninstall(folder, prefs); !message.isEmpty())
            return error(message);
        refreshPreviews |= e.renderer();
        reload();
    }
    void requestRun() {
        const auto &e = current();
        if (e.renderer() || !e.enabled(prefs))
            return;
        const auto cmd = e.actionCommands().at(commandPicker->currentIndex());
        if (!cmd.matches(context, e.input(prefs)) ||
            !confirmRun(this, e, cmd, context, prefs, requestedInputs))
            return;
        requested = e;
        requestedCommand = cmd;
        accept();
    }
    void configureCurrent();
};

inline void ExtensionManager::configureCurrent() {
    const auto e = current();
    QDialog dlg(this);
    dlg.setWindowTitle("Configure extension");
    dlg.setFixedWidth(484);
    auto layout = column(&dlg, 20);
    layout->setSpacing(12);
    layout->addWidget(label(fontMetrics().elidedText(e.name, Qt::ElideMiddle, 360), "title"));
    auto note = [&](QString text) {
        auto l = label(text, "meta");
        l->setWordWrap(true);
        layout->addWidget(l);
    };
    QLineEdit *types = nullptr;
    QComboBox *input = nullptr;
    QCheckBox *menus = nullptr;
    QComboBox *timeout = nullptr;
    QPlainTextEdit *data = nullptr;
    if (e.renderer()) {
        note("File extensions to preview automatically");
        types = new QLineEdit(e.types(prefs).join(", "));
        types->setAccessibleName("File extensions");
        layout->addWidget(types);
        note("Separate suffixes with commas. The first enabled renderer for each suffix takes priority. "
             "Images and PDFs use the built-in preview.");
    } else {
        note("Files to send when you run this action");
        input = new PreferenceChoice;
        input->setObjectName("extensionInput");
        input->setAccessibleName("Action input");
        input->addItem("Folder and selection", "auto");
        input->addItem("Require a selection", "required");
        input->addItem("Folder only", "folder");
        input->setCurrentIndex(qMax(0, input->findData(e.input(prefs))));
        layout->addWidget(input);
        auto line = row();
        line->addWidget(label("Time limit"), 1);
        timeout = new PreferenceChoice;
        timeout->setObjectName("extensionTimeout");
        timeout->setAccessibleName("Time limit");
        for (int i = 1; i <= 30; ++i)
            timeout->addItem(QString("%1 s").arg(i), i);
        timeout->setMinimumWidth(100);
        timeout->setCurrentIndex(e.timeout(prefs) - 1);
        line->addWidget(timeout);
        layout->addLayout(line);
        menus = new QCheckBox(e.commands.isEmpty() ? "Show in right-click, Actions and Tools menus"
                                                   : "Show commands in Portiko menus");
        menus->setObjectName("extensionMenus");
        menus->setChecked(e.showCommands(prefs));
        layout->addWidget(menus);
        if (!e.bundled) {
            note("Optional JSON settings sent to this action. Use keys supported by the extension. "
                 "Settings are stored in plain text.");
            data = new QPlainTextEdit;
            data->setAccessibleName("Extension settings");
            data->setPlaceholderText("{}");
            if (!e.settings(prefs).isEmpty())
                data->setPlainText(QString::fromUtf8(QJsonDocument(e.settings(prefs)).toJson()));
            data->setFixedHeight(116);
            layout->addWidget(data);
        }
    }
    auto warning = label("", "meta");
    warning->setWordWrap(true);
    warning->hide();
    layout->addWidget(warning);
    auto buttons = new QDialogButtonBox(QDialogButtonBox::Save | QDialogButtonBox::Cancel |
                                        QDialogButtonBox::RestoreDefaults);
    buttons->button(QDialogButtonBox::Save)->setObjectName("primary");
    layout->addWidget(buttons);
    connect(buttons->button(QDialogButtonBox::RestoreDefaults), &QPushButton::clicked, &dlg, [&] {
        warning->hide();
        if (types)
            types->setText(e.suffixes.join(", "));
        else {
            input->setCurrentIndex(0);
            menus->setChecked(!e.commands.isEmpty());
            timeout->setCurrentIndex(29);
            if (data)
                data->clear();
        }
    });
    connect(buttons, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);
    connect(buttons, &QDialogButtonBox::accepted, &dlg, [&] {
        if (types) {
            QStringList suffixes;
            for (auto s : types->text().toLower().split(',')) {
                s = s.trimmed();
                if (s.startsWith('.'))
                    s.remove(0, 1);
                suffixes << s;
            }
            suffixes.removeDuplicates();
            if (!Extension::validTypes(suffixes)) {
                warning->setText("Enter one or more suffixes, for example md, markdown.");
                warning->show();
                return;
            }
            if (suffixes == e.suffixes)
                prefs.remove(e.key + "/types");
            else
                prefs.setValue(e.key + "/types", suffixes);
            refreshPreviews = true;
        } else {
            if (data && !data->toPlainText().trimmed().isEmpty()) {
                const auto doc = QJsonDocument::fromJson(data->toPlainText().toUtf8());
                if (!doc.isObject()) {
                    warning->setText("Enter a valid JSON object or leave this field blank.");
                    warning->show();
                    return;
                }
                prefs.setValue(e.key + "/settings", doc.toJson(QJsonDocument::Compact));
            } else
                prefs.remove(e.key + "/settings");
            prefs.setValue(e.key + "/input", input->currentData());
            prefs.setValue(e.key + "/menus", menus->isChecked());
            prefs.setValue(e.key + "/timeout", timeout->currentData());
        }
        dlg.accept();
    });
    if (dlg.exec() == Accepted)
        filterList(e.key);
}
