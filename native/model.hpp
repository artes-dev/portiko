#pragma once
static QString bytes(qint64 n) {
    return QLocale().formattedDataSize(n, n > 1023 ? 1 : 0, QLocale::DataSizeIecFormat);
}
struct Entry {
    QString name;
    quint64 size, modified, created;
    int kind;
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
        return e.isEmpty() ? "File" : e.left(14).toUpper();
    }
    QIcon symbol() const {
        if (kind == 1)
            return icon("dir", blue);
        if (kind == 2)
            return icon("link", accent);
        auto e = ext();
        static const QHash<QString, QPair<QString, QString>> types = [] {
            QHash<QString, QPair<QString, QString>> t;
            auto add = [&](QString exts, QString key, QString color) {
                for (const auto &e : exts.split(' '))
                    t.insert(e, {key, color});
            };
            add("jpg jpeg png webp svg ico bmp gif avif heic tif", "image", "#d9a0ff");
            add("mp4 mov mkv avi webm", "video", "#eb9ac3");
            add("wav mp3 flac opus ogg", "music", "#96c3ff");
            add("zip 7z xz tar gz bz2 rar zst", "box", "#efba72");
            add("py js c h cpp ts rs go sh html css json cc kt java rb toml yaml yml xml md hpp", "code",
                "#6ad2c3");
            add("blood", "code", "#ff878f");
            add("pdf", "file", "#fa967e");
            return t;
        }();
        auto it = types.constFind(e);
        return it == types.end() ? icon("file") : icon(it->first, it->second);
    }
};
struct Files : QAbstractTableModel {
    QVector<Entry> rows;
    QJsonObject changes;
    QString base;
    int rowCount(const QModelIndex &p = {}) const override { return p.isValid() ? 0 : rows.size(); }
    int columnCount(const QModelIndex &p = {}) const override { return p.isValid() ? 0 : 5; }
    QVariant headerData(int i, Qt::Orientation o, int role) const override {
        static const QStringList headers{"Name", "Git", "Type", "Size", "Modified"};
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
                return e.modified
                           ? QDateTime::fromSecsSinceEpoch(e.modified).toString("MMM d, yyyy   HH:mm")
                           : QString("—");
            }
        }
        if (role == Qt::ToolTipRole)
            return e.name.toHtmlEscaped();
        if (role == Qt::DecorationRole && !c)
            return e.symbol();
        if (role == Qt::TextAlignmentRole && c == 3)
            return int(Qt::AlignRight | Qt::AlignVCenter);
        if (role == Qt::ForegroundRole) {
            if (c == 1) {
                auto t = changes.value(e.name).toString();
                return QColor(t == "M" ? "#f4be78" : t == "D" ? "#f28394" : accent);
            }
            if (c > 1 || e.name.startsWith('.'))
                return QColor("#9cabbe");
        }
        if (role == Qt::FontRole && c) {
            QFont f = QApplication::font();
            f.setPixelSize(c == 2 ? 12 : 13);
            if (c == 1)
                f.setBold(true);
            return f;
        }
        return {};
    }
    Qt::ItemFlags flags(const QModelIndex &i) const override {
        return QAbstractTableModel::flags(i) | Qt::ItemIsDragEnabled;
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
    Filter(Files &f) : files(f) {
        setSourceModel(&files);
        setFilterCaseSensitivity(Qt::CaseInsensitive);
        setSortCaseSensitivity(Qt::CaseInsensitive);
    }
    bool lessThan(const QModelIndex &a, const QModelIndex &b) const override {
        const auto &x = files.rows[a.row()], &y = files.rows[b.row()];
        if ((x.kind == 1) != (y.kind == 1))
            return (x.kind == 1) == (sortOrder() == Qt::AscendingOrder);
        switch (a.column()) {
        case 1:
            return files.changes.value(x.name).toString() < files.changes.value(y.name).toString();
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
        }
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
