#pragma once

// Actions are discovered on demand. Automatic previews require either a shipped
// manifest or an explicit installation recorded in the user's preferences.
struct Extension {
    QString name, program, key;
    QStringList suffixes;
    bool bundled = false;
    QByteArray digest;

    bool renderer() const { return !suffixes.isEmpty(); }
    bool enabled(const QSettings &prefs) const { return prefs.value(key, bundled || !renderer()).toBool(); }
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
    static bool manifest(const QJsonObject &obj, Extension &e) {
        e.name = obj["name"].toString().trimmed();
        if (obj["version"].toInt() != 1 || e.name.isEmpty() || e.name.contains('\n') ||
            !obj["extensions"].isArray())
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
            if (!regular(exe) || !exe.isExecutable() || !readManifest(info, e))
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
            if (!validFileName(file) || id(file) != key || !manifest(obj, e))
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
    static QList<Extension> actions(const QString &folder) {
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
                return "Choose a version 1 inspector manifest with a name and lowercase file extensions.";
            file = QFileInfo(file.dir().filePath(file.completeBaseName()));
        } else
            e.name = file.fileName();
        QFile input(file.absoluteFilePath());
        if (!validFileName(file.fileName()) || !regular(file) || !input.open(QIODevice::ReadOnly))
            return "Choose a readable, regular file. An inspector needs a program next to its JSON "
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
