// Window methods. Build commands from metadata and the current pane only.
// Capturing one selection snapshot also keeps confirmation and stdin in sync.
ExtensionContext extensionContext() const {
    ExtensionContext ctx;
    ctx.directory = path;
    for (const auto &idx : list->selectionModel()->selectedRows()) {
        const auto &entry = files.rows.at(sorted.mapToSource(idx).row());
        ctx.names << entry.name;
        if (entry.kind == 0) {
            ++ctx.files;
            ctx.suffixes.insert(entry.ext());
        } else if (entry.kind == 1)
            ++ctx.folders;
    }
    return ctx;
}

void addExtensionActions(QMenu &menu, const QString &placement, const ExtensionContext &ctx) {
    if (!actionCache)
        actionCache = Extension::actions(pluginPath, prefs);
    bool first = true;
    for (const auto &e : *actionCache) {
        if (!e.enabled(prefs) || !e.showCommands(prefs))
            continue;
        for (const auto &cmd : e.actionCommands()) {
            if (!cmd.menus.contains(placement) || !cmd.matches(ctx, e.input(prefs)) ||
                !Extension::validLabel(cmd.label))
                continue;
            if (first && !menu.isEmpty())
                menu.addSeparator();
            first = false;
            auto name = cmd.label;
            auto action = menu.addAction(icon(strokes.contains(cmd.icon) ? cmd.icon : "plugin"),
                                         name.replace("&", "&&"), this, [this, e, cmd, ctx] {
                                             if (ExtensionManager::confirmRun(this, e, cmd, ctx, prefs))
                                                 runExtension(e, cmd, ctx);
                                         });
            action->setMenuRole(QAction::NoRole);
            action->setProperty("extensionKey", e.key);
            action->setProperty("commandId", cmd.id);
            action->setToolTip((e.name + " · " + e.program).toHtmlEscaped());
        }
    }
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
        runExtension(manager.requested, manager.requestedCommand, ctx);
}

void runExtension(const Extension &e, const ExtensionCommand &cmd, const ExtensionContext &ctx) {
    const auto mode = e.input(prefs);
    if (!e.enabled(prefs) || !cmd.matches(ctx, mode) || !Extension::regular(QFileInfo(e.program)) ||
        !QFileInfo(e.program).isExecutable()) {
        problem("This extension command is no longer available.");
        return;
    }
    QJsonObject request{{"version", 1},
                        {"directory", ctx.directory},
                        {"selection", mode == "folder" ? QJsonArray() : array(ctx.names)}};
    if (!cmd.id.isEmpty())
        request["command"] = cmd.id;
    const auto settings = e.settings(prefs);
    if (!settings.isEmpty())
        request["settings"] = settings;
    auto proc = job(
        {}, json(request),
        [this, cmd, ctx, gen = generation](const QByteArray &out) {
            if (out.size() > 4 * 1024 * 1024) {
                problem("Extension output exceeded 4 MiB.");
                return;
            }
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
            } else if (gen == generation && path == ctx.directory) {
                if (cmd.result == "refresh") {
                    load(true);
                } else if (cmd.result == "select" && selection() == ctx.names) {
                    auto doc = QJsonDocument::fromJson(out);
                    QStringList names;
                    for (const auto &v : doc.array()) {
                        if (!v.isString() || v.toString().isEmpty()) {
                            problem("Expected an array of relative filenames.");
                            return;
                        }
                        names << v.toString();
                    }
                    if (!doc.isArray()) {
                        problem("Expected an array of relative filenames.");
                        return;
                    }
                    if (names.isEmpty() || !selectNames(names, true, true))
                        say("No matching files in this view");
                    else
                        active()->setFocus();
                }
            }
        },
        {}, e.program);
    connect(proc, &QProcess::readyReadStandardOutput, proc, [proc] {
        if (proc->bytesAvailable() > 4 * 1024 * 1024)
            proc->kill();
    });
    QTimer::singleShot(e.timeout(prefs) * 1000, proc, [proc] { proc->kill(); });
}
