#pragma once

// Captured from the active pane's in-memory model when a menu opens. No file
// probing or extension processes are needed to decide which commands to show.
struct ExtensionContext {
    QString directory;
    QStringList names;
    int files = 0, folders = 0;
    QSet<QString> suffixes;
    bool repository = false;
};

struct ExtensionCommand {
    QString id, label, icon = "plugin", when = "always", result = "text";
    QStringList menus, suffixes;
    bool repository = false, viewFiles = false;
    QJsonArray inputs;
    QString next;

    bool matches(const ExtensionContext &ctx, const QString &input) const {
        const auto n = ctx.names.size();
        if ((repository && !ctx.repository) || (viewFiles && input == "folder"))
            return false;
        if (n == 0)
            return input != "required" && suffixes.isEmpty() &&
                   (when == "always" || when == "background" || when == "files-or-background");
        if (when == "background" || (input == "folder" && (when != "always" || !suffixes.isEmpty())) ||
            (when == "file" && n != 1) || (when == "folder" && n != 1))
            return false;
        if ((when == "file" || when == "files" || when == "files-or-background" || !suffixes.isEmpty()) &&
            ctx.files != n)
            return false;
        if ((when == "folder" || when == "folders") && ctx.folders != n)
            return false;
        return suffixes.isEmpty() ||
               std::all_of(ctx.suffixes.begin(), ctx.suffixes.end(),
                           [this](const QString &suffix) { return suffixes.contains(suffix); });
    }
};

// Actions are discovered on demand. Automatic previews require either a shipped
// manifest or an explicit installation recorded in the user's preferences.
struct Extension {
    QString name, program, key;
    QStringList suffixes;
    bool bundled = false, enabledByDefault = true;
    QByteArray digest;
    QList<ExtensionCommand> commands;
    QByteArray commandManifest;
    QString description;

    bool renderer() const { return !suffixes.isEmpty(); }
    bool showCommands(const QSettings &prefs) const {
        return prefs.value(key + "/menus", !commands.isEmpty()).toBool();
    }
    QList<ExtensionCommand> actionCommands() const {
        if (!commands.isEmpty())
            return commands;
        // A plain version-1 executable can opt in via Configure. Keep the
        // original request shape for these single-action extensions.
        ExtensionCommand command;
        command.label = name;
        command.menus = {"context", "actions", "tools"};
        return {command};
    }
    bool enabled(const QSettings &prefs) const {
        return prefs.value(key, bundled ? enabledByDefault : !renderer()).toBool();
    }
    QStringList types(const QSettings &prefs) const {
        return prefs.value(key + "/types", suffixes).toStringList();
    }
    int timeout(const QSettings &prefs) const {
        return qBound(1, prefs.value(key + "/timeout", 30).toInt(), 30);
    }
    QString input(const QSettings &prefs) const { return prefs.value(key + "/input", "auto").toString(); }
    QJsonObject settings(const QSettings &prefs) const {
        return QJsonDocument::fromJson(prefs.value(key + "/settings").toByteArray()).object();
    }
    static QString shipped() { return QCoreApplication::applicationDirPath() + "/plugins"; }
    static QString id(const QString &file) { return QString::fromLatin1(file.toUtf8().toHex()); }
    static bool regular(const QFileInfo &f) { return f.isFile() && !f.isSymLink(); }
    static bool validFileName(const QString &name) {
        return !name.trimmed().isEmpty() && !name.startsWith('.') && !name.contains('/') &&
               !name.contains(QChar::Null) && !name.contains('\n') && !name.contains('\r');
    }
    static bool validTypes(const QStringList &types) {
        static const QRegularExpression pattern(R"(\A[a-z0-9_+-]+\z)");
        return !types.isEmpty() && std::all_of(types.begin(), types.end(), [](const auto &type) {
            return pattern.match(type).hasMatch();
        });
    }
    static bool validLabel(const QString &text) {
        static const QRegularExpression controls(R"([\p{Cc}\p{Cf}\p{Zl}\p{Zp}])");
        return !text.trimmed().isEmpty() && text.size() <= 80 && !controls.match(text).hasMatch();
    }
    static bool validToken(const QString &id) {
        static const QRegularExpression token(R"(\A[a-zA-Z][a-zA-Z0-9_-]{0,63}\z)");
        return token.match(id).hasMatch();
    }
    static bool validInputs(const QJsonValue &value) {
        if (!value.isArray() || value.toArray().size() > 6)
            return false;
        QSet<QString> ids;
        for (const auto &field : value.toArray()) {
            auto spec = field.toObject();
            auto id = spec["id"].toString();
            auto type = spec["type"].toString();
            auto initial = spec.value("default");
            if (!validToken(id) || ids.contains(id) || !validLabel(spec["label"].toString()))
                return false;
            ids.insert(id);
            if (type == "integer") {
                int lo = spec["min"].toInt(INT_MAX), hi = spec["max"].toInt(INT_MIN);
                int n = initial.toInt(INT_MIN);
                if (lo < -1000000000 || hi > 1000000000 || n < lo || n > hi)
                    return false;
            } else if (type == "text") {
                if (!initial.isString() ||
                    (!initial.toString().isEmpty() && !validLabel(initial.toString())))
                    return false;
            } else if (type == "choice") {
                auto options = spec["options"].toArray();
                if (options.size() > 32 || !options.contains(initial))
                    return false;
                for (auto option : options)
                    if (!validLabel(option.toString()))
                        return false;
            } else
                return false;
        }
        return true;
    }
    static bool parseCommands(const QJsonObject &obj, Extension &e) {
        static const QSet<QString> locations{"sidebar", "context", "actions", "new", "file",
                                             "edit",    "view",    "go",  "tools"};
        static const QSet<QString> conditions{"always", "background", "selection", "file",
                                              "files",  "folder",     "folders",   "files-or-background"};
        static const QSet<QString> results{"text", "select", "clipboard", "status", "refresh", "choices"};
        if (obj.contains("description")) {
            e.description = obj["description"].toString().simplified();
            if (e.description.isEmpty() || e.description.size() > 180)
                return false;
        }
        const auto commands = obj["commands"].toArray();
        if (commands.isEmpty() || commands.size() > 24 || obj.contains("extensions"))
            return false;
        QSet<QString> ids;
        QList<ExtensionCommand> parsed;
        for (const auto &entry : commands) {
            const auto record = entry.toObject();
            ExtensionCommand c;
            c.id = record["id"].toString();
            c.label = record["label"].toString().trimmed();
            if (record.contains("icon"))
                c.icon = record["icon"].toString();
            if (record.contains("when"))
                c.when = record["when"].toString();
            if (record.contains("result"))
                c.result = record["result"].toString();
            if (!validToken(c.id) || ids.contains(c.id) || !validLabel(c.label) || !validToken(c.icon) ||
                !conditions.contains(c.when) || !results.contains(c.result))
                return false;
            if ((record.contains("repository") && !record["repository"].isBool()) ||
                (record.contains("viewFiles") && !record["viewFiles"].isBool()) ||
                (record.contains("inputs") && !validInputs(record["inputs"])))
                return false;
            c.repository = record["repository"].toBool();
            c.viewFiles = record["viewFiles"].toBool();
            c.inputs = record["inputs"].toArray();
            if (record.contains("next")) {
                c.next = record["next"].toString();
                if (c.result != "choices" || !validToken(c.next) || c.next == c.id)
                    return false;
            }
            ids.insert(c.id);
            for (const auto &place : record["menus"].toArray()) {
                if (!locations.contains(place.toString()))
                    return false;
                c.menus << place.toString();
            }
            c.menus.removeDuplicates();
            if (c.menus.contains("sidebar") &&
                (c.when != "always" || c.repository || c.viewFiles || record.contains("extensions") ||
                 !c.inputs.isEmpty() || c.result != "status"))
                return false;
            if (c.menus.isEmpty())
                return false;
            if (record.contains("extensions")) {
                for (const auto &type : record["extensions"].toArray())
                    c.suffixes << type.toString();
                if (!validTypes(c.suffixes) || c.when == "background" || c.when.startsWith("folder"))
                    return false;
            }
            parsed << c;
        }
        e.commands = parsed;
        e.commandManifest = QJsonDocument(obj).toJson(QJsonDocument::Compact);
        return true;
    }
    static bool manifest(const QJsonObject &obj, Extension &e) {
        e.name = obj["name"].toString().trimmed();
        if (obj["version"].toInt() != 1 || !validLabel(e.name))
            return false;
        e.enabledByDefault = obj["enabledByDefault"].toBool(true);
        if (obj.contains("commands"))
            return parseCommands(obj, e);
        if (!obj["extensions"].isArray())
            return false;
        for (const auto &type : obj["extensions"].toArray())
            e.suffixes << type.toString();
        e.suffixes.removeDuplicates();
        return validTypes(e.suffixes);
    }
    static bool readManifest(const QFileInfo &info, Extension &e) {
        QFile file(info.absoluteFilePath());
        if (!regular(info) || info.size() > 8192 || !file.open(QIODevice::ReadOnly))
            return false;
        return manifest(QJsonDocument::fromJson(file.read(8192)).object(), e);
    }
    static QList<Extension> shippedInspectors() {
        QDir dir(shipped() + "/inspectors");
        QList<Extension> result;
        for (const auto &info : dir.entryInfoList({"*.json"}, QDir::Files | QDir::NoSymLinks, QDir::Name)) {
            QFileInfo exe(dir.filePath(info.completeBaseName()));
            Extension e;
            if (!regular(exe) || !exe.isExecutable() || !readManifest(info, e) || !e.renderer())
                continue;
            e.program = exe.absoluteFilePath();
            e.key = "inspectors/" + exe.fileName(); // Preserve existing Markdown preferences.
            e.bundled = true;
            result << e;
        }
        return result;
    }
    static QList<Extension> inspectors(const QString &folder, QSettings &prefs) {
        QList<Extension> result = shippedInspectors();
        prefs.beginGroup("customInspectors");
        for (const auto &key : prefs.childKeys()) {
            const auto obj = QJsonDocument::fromJson(prefs.value(key).toByteArray()).object();
            const auto file = obj["file"].toString();
            Extension e;
            if (!validFileName(file) || id(file) != key || !manifest(obj, e) || !e.renderer())
                continue;
            e.digest = QByteArray::fromHex(obj["digest"].toString().toLatin1());
            if (e.digest.size() != 32)
                continue;
            e.program = folder + "/inspectors/" + file;
            e.key = "userInspectors/" + key;
            result << e;
        }
        prefs.endGroup();
        return result;
    }
    static QList<Extension> actions(const QString &folder, const QSettings &prefs) {
        QList<Extension> result;
        for (const auto &base : {shipped(), folder}) {
            QDir dir(base);
            for (const auto &file :
                 dir.entryInfoList(QDir::Files | QDir::Executable | QDir::NoSymLinks, QDir::Name)) {
                if (!regular(file) || !validFileName(file.fileName()))
                    continue;
                Extension e;
                e.bundled = base == shipped();
                e.name = file.fileName();
                e.program = file.absoluteFilePath();
                e.key = (e.bundled ? "actions/bundled/" : "actions/user/") + id(e.name);
                if (e.bundled) {
                    QFileInfo sidecar(e.program + ".json");
                    if (sidecar.exists() && (!readManifest(sidecar, e) || e.commands.isEmpty()))
                        continue;
                } else if (prefs.contains(e.key + "/manifest")) {
                    auto doc = QJsonDocument::fromJson(prefs.value(e.key + "/manifest").toByteArray());
                    if (!manifest(doc.object(), e) || e.commands.isEmpty())
                        continue;
                }
                result << e;
            }
        }
        return result;
    }

    // Don't run third-party scripts while inspecting the installation candidate.
    static QString candidate(const QString &source, Extension &e) {
        QFileInfo file(source);
        if (file.suffix().compare("json", Qt::CaseInsensitive) == 0) {
            if (!readManifest(file, e))
                return "Invalid extension manifest. Use version 1, a name and either commands or inspector "
                       "file extensions.";
            file = QFileInfo(file.dir().filePath(file.completeBaseName()));
        } else
            e.name = file.fileName();
        QFile input(file.absoluteFilePath());
        if (!validFileName(file.fileName()) || !regular(file) || !input.open(QIODevice::ReadOnly))
            return "Choose a readable, regular file. An extension needs a program next to its JSON "
                   "manifest with the same name and no .json suffix.";
        const auto header = input.read(4);
        if (!header.startsWith("#!") && !header.startsWith("\177ELF"))
            return "Choose a Linux executable or a script whose first line starts with #!.";
        e.program = file.absoluteFilePath();
        return {};
    }

    // Stage with private permissions. Publishing a completed copy must never
    // overwrite another extension or change permissions on the source file.
    QString install(const QString &folder, QSettings &prefs) {
        const QString target = folder + (renderer() ? "/inspectors" : "");
        const auto file = QFileInfo(program).fileName();
        if (!validFileName(file) || (!renderer() && file == "inspectors"))
            return "Choose a visible filename other than the reserved name inspectors.";
        const auto dest = target + "/" + file;
        const auto registry = "customInspectors/" + id(file);
        if (QFileInfo(folder).isSymLink() || QFileInfo(target).isSymLink() || !QDir().mkpath(target))
            return "The extensions directory is unavailable or is a symbolic link.";
        if (QFileInfo::exists(dest) || QFileInfo(dest).isSymLink() ||
            (renderer() && prefs.contains(registry)))
            return "An extension with this filename is already installed. Remove it first or choose "
                   "another file.";
        QFile source(program);
        QTemporaryFile temp(target + "/.portiko-XXXXXX");
        if (!regular(QFileInfo(program)) || !source.open(QIODevice::ReadOnly) || !temp.open())
            return "Could not read the program or create its installed copy.";
        QCryptographicHash hash(QCryptographicHash::Sha256);
        while (!source.atEnd()) {
            auto block = source.read(128 * 1024);
            if (block.isEmpty() || temp.write(block) != block.size())
                return "The extension could not be copied.";
            if (renderer())
                hash.addData(block);
        }
        if (source.error() != QFile::NoError || !temp.flush() ||
            !temp.setPermissions(QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner) ||
            !temp.rename(dest))
            return "Could not install the extension. Check permissions and available space.";
        temp.setAutoRemove(false);
        program = dest;
        key = (renderer() ? "userInspectors/" : "actions/user/") + id(file);
        prefs.remove(key);
        if (!commands.isEmpty())
            prefs.setValue(key + "/manifest", commandManifest);
        if (renderer()) {
            digest = hash.result();
            const QJsonObject record{{"version", 1},
                                     {"file", file},
                                     {"name", name},
                                     {"extensions", QJsonArray::fromStringList(suffixes)},
                                     {"digest", QString::fromLatin1(digest.toHex())}};
            prefs.setValue(registry, QJsonDocument(record).toJson(QJsonDocument::Compact));
        }
        return {};
    }
    QString uninstall(const QString &folder, QSettings &prefs) const {
        const auto file = QFileInfo(program).fileName();
        const auto target = folder + (renderer() ? "/inspectors" : "");
        if (bundled || !validFileName(file) || program != target + "/" + file ||
            QFileInfo(folder).isSymLink() || QFileInfo(target).isSymLink() ||
            QFileInfo(program).isSymLink())
            return "Only regular files in your extensions directory can be removed.";
        if (QFileInfo::exists(program) && (!regular(QFileInfo(program)) || !QFile::moveToTrash(program)))
            return "Could not move this extension to the Trash. Check the permissions of your extensions "
                   "folder.";
        if (renderer())
            prefs.remove("customInspectors/" + id(file));
        prefs.remove(key);
        return {};
    }
    // Called on a preview worker, never on the browsing thread.
    bool approved() const {
        if (bundled)
            return true;
        QFile file(program);
        QCryptographicHash hash(QCryptographicHash::Sha256);
        return renderer() && regular(QFileInfo(program)) && file.open(QIODevice::ReadOnly) &&
               hash.addData(&file) && hash.result() == digest;
    }
};
