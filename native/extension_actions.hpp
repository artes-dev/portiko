// Window methods. Build commands from metadata and the current pane only.
// Use the selection from the menu that triggered the command.
ExtensionContext extensionContext() const {
    ExtensionContext ctx;
    ctx.directory = path;
    ctx.repository = !branchName.isEmpty();
    for (const auto &idx : list->selectionModel()->selectedRows()) {
        const auto &entry = files.rows.at(sorted.mapToSource(idx).row());
        ctx.names << entry.name.toString();
        if (entry.kind == 0) {
            ++ctx.files;
            ctx.suffixes.insert(entry.ext());
        } else if (entry.kind == 1)
            ++ctx.folders;
    }
    return ctx;
}

void addExtensionActions(QMenu &menu, const QString &placement, const ExtensionContext &ctx) {
    if (readOnlyLocation())
        return;
    if (!actionCache)
        actionCache = Extension::actions(pluginPath, prefs);
    bool first = true;
    for (const auto &e : *actionCache) {
        if (!e.enabled(prefs) || !e.showCommands(prefs))
            continue;
        QList<ExtensionCommand> commands;
        for (const auto &cmd : e.actionCommands()) {
            if (cmd.menus.contains(placement) && cmd.matches(ctx, e.input(prefs)) &&
                Extension::validLabel(cmd.label))
                commands << cmd;
        }
        if (commands.isEmpty())
            continue;
        if (first && !menu.isEmpty())
            menu.addSeparator();
        first = false;
        auto target = &menu;
        if (e.commands.size() >= 3 && commands.size() > 1)
            target = menu.addMenu(icon(ExtensionManager::symbol(e)), QString(e.name).replace("&", "&&"));
        for (const auto &cmd : commands) {
            auto name = cmd.label;
            auto action = target->addAction(icon(strokes.contains(cmd.icon) ? cmd.icon : "plugin"),
                                            name.replace("&", "&&"), this, [this, e, cmd, ctx] {
                                                QJsonObject inputs;
                                                if (collectExtensionInputs(this, e, cmd, inputs))
                                                    runExtension(e, cmd, ctx, inputs);
                                            });
            action->setMenuRole(QAction::NoRole);
            action->setProperty("extensionKey", e.key);
            action->setProperty("commandId", cmd.id);
            action->setToolTip((e.name + " · " + e.program).toHtmlEscaped());
        }
    }
}

void launchSidebarCommand(const Extension &e, const ExtensionCommand &cmd, QString drive = {}) {
    QJsonObject request{{"version", 1}, {"command", cmd.id}, {"directory", ""},
                        {"selection", QJsonArray()}, {"settings", e.settings(prefs)}};
    if (!drive.isEmpty())
        request["drive"] = drive;
    dispatchExtension(e, cmd, {}, request);
}

void plugins() {
    auto ctx = extensionContext();
    ExtensionManager manager(this, prefs, pluginPath, ctx);
    manager.exec();
    prefs.sync();
    auto host = owner ? owner : this;
    host->actionCache.reset();
    if (host->other)
        host->other->actionCache.reset();
    host->sidebar();
    if (manager.refreshPreviews) {
        host->inspectors = Extension::inspectors(pluginPath, prefs);
        host->inspect();
        if (host->other) {
            host->other->inspectors = host->inspectors;
            host->other->inspect();
        }
    }
    if (manager.browse)
        addTab(pluginPath);
    if (!manager.requested.program.isEmpty())
        runExtension(manager.requested, manager.requestedCommand, ctx, manager.requestedInputs);
}

void runExtension(const Extension &e, const ExtensionCommand &cmd, const ExtensionContext &ctx,
                  const QJsonObject &inputs) {
    const auto mode = e.input(prefs);
    if (!requireFolder())
        return;
    if (!cmd.matches(ctx, mode) || path != ctx.directory || (cmd.viewFiles && selection() != ctx.names)) {
        problem("This extension command is no longer available for the current selection.");
        return;
    }
    QJsonObject request{{"version", 1},
                        {"directory", ctx.directory},
                        {"selection", mode == "folder" ? QJsonArray() : array(ctx.names)}};
    if (!cmd.id.isEmpty())
        request["command"] = cmd.id;
    if (!inputs.isEmpty())
        request["inputs"] = inputs;
    if (cmd.viewFiles) {
        // Collect visible files only when the command runs, never while opening a menu.
        QJsonArray visible;
        for (int row = 0; row < sorted.rowCount(); ++row) {
            const auto &entry = files.rows.at(sorted.mapToSource(sorted.index(row, 0)).row());
            if (entry.kind == 0)
                visible.append(entry.name.toString());
        }
        request["viewFiles"] = visible;
    }
    const auto settings = e.settings(prefs);
    if (!settings.isEmpty())
        request["settings"] = settings;
    dispatchExtension(e, cmd, ctx, request);
}

void dispatchExtension(const Extension &e, const ExtensionCommand &cmd, const ExtensionContext &ctx,
                       const QJsonObject &request) {
    if (!e.enabled(prefs) || !Extension::regular(QFileInfo(e.program)) ||
        !QFileInfo(e.program).isExecutable()) {
        problem("This extension is no longer available.");
        return;
    }
    say("Running " + e.name + "…");
    auto proc = job(
        {}, json(request),
        [this, e, cmd, ctx, request, gen = generation](const QByteArray &out) {
            if (out.size() > 4 * 1024 * 1024) {
                problem("Extension output exceeded 4 MiB.");
                return;
            }
            auto current = [&] { return gen == generation && path == ctx.directory; };
            if (notice->text().startsWith("Running "))
                say("");
            if (cmd.result == "text") {
                display(cmd.label, QString::fromUtf8(out));
            } else if (cmd.result == "status") {
                say(QString::fromUtf8(out));
            } else if (cmd.result == "clipboard") {
                if (out.isEmpty()) {
                    say("Nothing to copy");
                    return;
                }
                QApplication::clipboard()->setText(QString::fromUtf8(out));
                say("Copied to clipboard");
            } else if (cmd.result == "refresh") {
                if (current())
                    load(true);
                if (path == ctx.directory && !out.isEmpty())
                    say(QString::fromUtf8(out.left(4096)));
            } else if (current() && selection() == ctx.names) {
                auto doc = QJsonDocument::fromJson(out);
                QStringList names;
                if (cmd.result == "choices") {
                    const bool continuation = !cmd.next.isEmpty();
                    if (!ExtensionChoices::valid(doc.object(), continuation)) {
                        problem("Invalid extension results.");
                        return;
                    }
                    ExtensionChoices dialog(this, doc.object(), continuation);
                    if (dialog.exec() != QDialog::Accepted)
                        return;
                    names = dialog.checked();
                    if (names.isEmpty())
                        return;
                    if (!current() || selection() != ctx.names) {
                        problem("The folder or selection changed. Run the command again.");
                        return;
                    }
                    if (continuation) {
                        auto follow = cmd;
                        follow.id = cmd.next;
                        follow.next.clear();
                        follow.result = "refresh";
                        auto next = request;
                        next["command"] = follow.id;
                        next["choices"] = array(names);
                        dispatchExtension(e, follow, ctx, next);
                        return;
                    }
                } else {
                    if (!doc.isArray()) {
                        problem("Expected an array of relative filenames.");
                        return;
                    }
                    for (const auto &v : doc.array()) {
                        if (!v.isString() || v.toString().isEmpty()) {
                            problem("Expected an array of relative filenames.");
                            return;
                        }
                        names << v.toString();
                    }
                }
                if (names.isEmpty() || !selectNames(names, true, true))
                    say("No matching files in this view");
                else
                    active()->setFocus();
            } else
                say("Folder or selection changed. Run the command again.");
        },
        [this](QString message) {
            say("Extension failed");
            problem(message);
        },
        e.program);
    connect(proc, &QProcess::readyReadStandardOutput, proc, [proc] {
        if (proc->bytesAvailable() > 4 * 1024 * 1024)
            proc->kill();
    });
    QTimer::singleShot(e.timeout(prefs) * 1000, proc, [proc] { proc->kill(); });
}
