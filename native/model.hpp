#pragma once
static QString bytes(qint64 n) {
    return QLocale().formattedDataSize(n, n > 1023 ? 1 : 0, QLocale::DataSizeIecFormat);
}
static const QSet<QString> &imageFormats() {
    static const auto formats = QSet<QString>{"jpg",  "jpeg", "png",  "webp", "gif",  "bmp", "ico",
                                              "avif", "heic", "heif", "tif",  "tiff", "jxl", "svg"};
    return formats;
}
struct Entry {
    QString name;
    quint64 size, modified, created;
    int kind;
    QString renameSuffix() const {
        const auto dot = name.lastIndexOf('.');
        return kind != 1 && dot > 0 ? name.mid(dot) : QString{};
    }
    QString ext() const {
        int dot = name.lastIndexOf('.');
        return dot > name.lastIndexOf('/') + 1 ? name.mid(dot + 1).toLower() : QString();
    }
    QString type() const {
        if (kind == 1)
            return "Folder";
        if (kind == 2)
            return "Link";
        if (kind == 3)
            return "Device";
        auto e = ext();
        if (name.endsWith(".tar." + e, Qt::CaseInsensitive))
            return "TAR." + e.left(8).toUpper();
        return e.isEmpty() ? "File" : e.left(14).toUpper();
    }
    QIcon symbol() const {
        if (kind == 1)
            return icon("dir", blue);
        if (kind == 2)
            return icon("link", accent);
        auto e = ext();
        struct Glyph {
            QString iconName, dark, light;
        };
        static const QHash<QString, Glyph> types = [] {
            QHash<QString, Glyph> t;
            auto add = [&](QString exts, QString key, QString dark, QString light) {
                for (const auto &e : exts.split(' '))
                    t.insert(e, {key, dark, light});
            };
            for (const auto &ext : imageFormats())
                t.insert(ext, {"image", "#d9a0ff", "#8652b6"});
            add("mp4 mov mkv avi webm", "video", "#eb9ac3", "#b1467c");
            add("wav mp3 flac opus ogg", "music", "#96c3ff", "#2867a9");
            add("zip 7z xz tar gz bz2 rar zst", "archive", "#fac849", "#e17a08");
            add("py js c h cpp ts rs go sh html css json cc kt java rb toml yaml yml xml md hpp", "code",
                "#c196ff", "#6747d2");
            add("blood", "code", "#ff878f", "#c03c55");
            add("pdf", "pdf", "#ff8278", "#e24733");
            add("csv xls xlsx ods", "sheet", "#61d990", "#168752");
            return t;
        }();
        auto it = types.constFind(e);
        return it == types.end() ? icon("file") : icon(it->iconName, lightTheme ? it->light : it->dark);
    }
};
struct Files : QAbstractTableModel {
    QVector<Entry> rows;
    std::function<void(const Entry &, QString)> renameRequested;
    QJsonObject changes;
    QString base;
    bool tooltips = true;
    int rowCount(const QModelIndex &p = {}) const override { return p.isValid() ? 0 : rows.size(); }
    int columnCount(const QModelIndex &p = {}) const override { return p.isValid() ? 0 : 6; }
    QVariant headerData(int i, Qt::Orientation o, int role) const override {
        static const QStringList headers{"Name", "Git", "Type", "Size", "Modified", "Created"};
        if (o == Qt::Horizontal && role == Qt::DisplayRole)
            return headers.value(i);
        if (role == Qt::TextAlignmentRole)
            return int(Qt::AlignVCenter | (i == 3 ? Qt::AlignRight : Qt::AlignLeft));
        return {};
    }
    QVariant data(const QModelIndex &i, int role) const override {
        if (!i.isValid() || i.row() >= rows.size())
            return {};
        auto &e = rows[i.row()];
        auto c = i.column();
        if (role == Qt::EditRole && !c)
            return e.name;
        if (role == Qt::DisplayRole) {
            switch (c) {
            case 0:
                return e.name;
            case 1:
                return changes.value(e.name).toString();
            case 2:
                return e.type();
            case 3:
                return e.kind == 1 ? QString("—") : bytes(e.size);
            case 4:
            case 5: {
                const auto timestamp = c == 4 ? e.modified : e.created;
                return timestamp ? QDateTime::fromSecsSinceEpoch(timestamp).toString("MMM d, yyyy   HH:mm")
                                 : QString("—");
            }
            }
        }
        if (role == Qt::ToolTipRole && tooltips)
            return e.name.toHtmlEscaped();
        if (role == Qt::DecorationRole && !c)
            return e.symbol();
        if (role == Qt::TextAlignmentRole && c == 3)
            return int(Qt::AlignRight | Qt::AlignVCenter);
        if (role == Qt::ForegroundRole) {
            if (c == 1) {
                auto t = changes.value(e.name).toString();
                if (t == "M")
                    return QColor(lightTheme ? "#93490b" : "#f4be78");
                if (t == "D")
                    return QColor(lightTheme ? "#b42f48" : "#f28394");
                return QColor(accent);
            }
            if (c > 1 || e.name.startsWith('.'))
                return QColor(lightTheme ? "#283447" : "#e5e6ec");
        }
        if (role == Qt::FontRole && c) {
            QFont f = QApplication::font();
            f.setPixelSize(c == 2 ? 13 : 14);
            if (c == 1)
                f.setBold(true);
            return f;
        }
        return {};
    }
    Qt::ItemFlags flags(const QModelIndex &i) const override {
        auto flags = QAbstractTableModel::flags(i) | Qt::ItemIsDragEnabled;
        if (i.isValid() && !i.column())
            flags |= Qt::ItemIsEditable;
        return flags;
    }
    bool setData(const QModelIndex &i, const QVariant &value, int role) override {
        if (role != Qt::EditRole || !checkIndex(i, CheckIndexOption::IndexIsValid) || i.column() ||
            !renameRequested)
            return false;
        const auto &entry = rows.at(i.row());
        const auto name = value.toString();
        // The worker and subsequent directory scan own the actual model change.
        if (!name.isEmpty() && name != entry.name)
            renameRequested(entry, name);
        return true;
    }
    QStringList mimeTypes() const override { return {"text/uri-list"}; }
    QMimeData *mimeData(const QModelIndexList &idx) const override {
        auto *m = new QMimeData;
        QList<QUrl> urls;
        for (auto i : idx)
            if (!i.column())
                urls << QUrl::fromLocalFile(QDir(base).filePath(rows[i.row()].name));
        m->setUrls(urls);
        return m;
    }
    void replace(QVector<Entry> next) {
        beginResetModel();
        rows = std::move(next);
        endResetModel();
    }
    void git(QJsonObject next) {
        changes = next;
        if (!rows.isEmpty())
            emit dataChanged(index(0, 1), index(rows.size() - 1, 1));
    }
};

struct Filter : QSortFilterProxyModel {
    Files &files;
    bool foldersFirst = true, hiddenLast = false, natural = false;
    QCollator collator;
    Filter(Files &f) : files(f) {
        // The C locale has no numeric collation, even on ICU-enabled Qt.
        if (collator.locale().language() == QLocale::C)
            collator.setLocale(QLocale::English);
        collator.setNumericMode(true);
        collator.setCaseSensitivity(Qt::CaseInsensitive);
        setSourceModel(&files);
        setFilterCaseSensitivity(Qt::CaseInsensitive);
        setSortCaseSensitivity(Qt::CaseInsensitive);
    }
    bool lessThan(const QModelIndex &a, const QModelIndex &b) const override {
        const auto &x = files.rows[a.row()], &y = files.rows[b.row()];
        if (hiddenLast && x.name.startsWith('.') != y.name.startsWith('.'))
            return y.name.startsWith('.') == (sortOrder() == Qt::AscendingOrder);
        if (foldersFirst && (x.kind == 1) != (y.kind == 1))
            return (x.kind == 1) == (sortOrder() == Qt::AscendingOrder);
        switch (a.column()) {
        case 1:
            if (auto order =
                    files.changes.value(x.name).toString().compare(files.changes.value(y.name).toString()))
                return order < 0;
            break;
        case 2:
            if (x.type() != y.type())
                return x.type() < y.type();
            break;
        case 3:
            if (x.size != y.size)
                return x.size < y.size;
            break;
        case 4:
            if (x.modified != y.modified)
                return x.modified < y.modified;
            break;
        case 5:
            if (x.created != y.created)
                return x.created < y.created;
            break;
        }
        if (natural)
            return collator.compare(x.name, y.name) < 0;
        return x.name.compare(y.name, Qt::CaseInsensitive) < 0;
    }
};

static QVector<Entry> unpack(const QByteArray &raw) {
    QVector<Entry> out;
    out.reserve(raw.size() / 48);
    for (qsizetype pos = 0; pos + 25 < raw.size();) {
        const char *p = raw.constData() + pos;
        qsizetype end = raw.indexOf('\0', pos + 25);
        if (end < 0)
            break;
        out.append(Entry{QString::fromUtf8(p + 25, end - pos - 25), qFromLittleEndian<quint64>(p + 1),
                         qFromLittleEndian<quint64>(p + 9), qFromLittleEndian<quint64>(p + 17), int(*p)});
        pos = end + 1;
    }
    return out;
}
