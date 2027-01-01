#pragma once
#include <numeric>
#include <QStringConverter>
#if defined(__GLIBC__)
#include <malloc.h>
#endif

// Large clears can leave many non-contiguous allocations in glibc arenas.
// Coalesce bursts (e.g. navigation) and release free pages after painting.
static void reclaimAfterBrowse() {
#if defined(__GLIBC__)
    static QTimer *timer = [] {
        auto t = new QTimer(qApp);
        t->setSingleShot(true);
        QObject::connect(t, &QTimer::timeout, t, [] { malloc_trim(0); });
        return t;
    }();
    timer->start(350);
#endif
}

static QString bytes(qint64 n) {
    return QLocale().formattedDataSize(n, n > 1023 ? 1 : 0, QLocale::DataSizeIecFormat);
}
static const QSet<QString> &imageFormats() {
    static const auto formats = QSet<QString>{"jpg",  "jpeg", "png",  "webp", "gif",  "bmp", "ico",
                                              "avif", "heic", "heif", "tif",  "tiff", "jxl", "svg"};
    return formats;
}
static const QSet<QString> &videoFormats() {
    static const QSet<QString> formats{"mp4", "m4v", "mov", "mkv",  "avi", "webm", "mpg", "mpeg", "ogv",
                                       "wmv", "flv", "3gp", "m2ts", "mts", "vob",  "mxf", "qt"};
    return formats;
}
static const QSet<QString> &audioFormats() {
    static const QSet<QString> formats{"mp3", "wav", "wave", "flac", "ogg",  "oga",  "opus", "m4a",
                                       "m4b", "aac", "alac", "aif",  "aiff", "aifc", "wma",  "ape",
                                       "wv",  "ac3", "mka",  "amr",  "au",   "caf",  "mp2",  "weba"};
    return formats;
}
// Valid until the next model reset. Copy names before handing them to Qt
// model clients, delayed callbacks or worker jobs.
struct Entry {
    QStringView name;
    quint64 size, modified, created;
    int kind;
    QString renameSuffix() const {
        const auto dot = name.lastIndexOf('.');
        return kind != 1 && dot > 0 ? name.mid(dot).toString() : QString{};
    }
    QString ext() const {
        int dot = name.lastIndexOf('.');
        return dot > name.lastIndexOf('/') + 1 ? name.mid(dot + 1).toString().toLower() : QString();
    }
    QString type() const {
        if (kind == 1)
            return "Folder";
        if (kind == 2)
            return "Link";
        if (kind == 3)
            return "Device";
        if (kind == 4)
            return "KIO item";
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
            for (const auto &ext : videoFormats())
                t.insert(ext, {"video", "#eb9ac3", "#b1467c"});
            for (const auto &ext : audioFormats())
                t.insert(ext, {"music", "#96c3ff", "#2867a9"});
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
// Store filenames back-to-back, avoiding one heap allocation per row.
// Offsets survive growth, moves and copies of the two backing arrays.
class DirectoryRows {
    struct Record {
        quint64 size, modified, created;
        qsizetype start;
        int kind;
    };
    QVector<Record> records;
    QString names;
    bool hidden = false;

  public:
    void reserve(qsizetype bytes) {
        records.reserve(bytes / 48);
        names.reserve(bytes / 2);
    }
    void append(QByteArrayView utf8, quint64 size, quint64 modified, quint64 created, int kind) {
        const auto start = names.size();
        records.append({size, modified, created, start, kind});
        QStringDecoder decoder(QStringDecoder::Utf8, QStringConverter::Flag::Stateless);
        names += decoder(utf8);
        hidden |= start < names.size() && names.at(start) == '.';
    }
    bool hasHidden() const { return hidden; }
    bool isEmpty() const { return records.isEmpty(); }
    qsizetype size() const { return records.size(); }
    Entry at(qsizetype row) const {
        const auto &r = records.at(row);
        const auto end = row + 1 < size() ? records.at(row + 1).start : names.size();
        return {QStringView(names).sliced(r.start, end - r.start), r.size, r.modified, r.created, r.kind};
    }
};

struct Files : QAbstractTableModel {
    DirectoryRows rows;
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
        const auto e = rows.at(i.row());
        auto c = i.column();
        if (role == Qt::EditRole && !c)
            return e.name.toString();
        if (role == Qt::DisplayRole) {
            switch (c) {
            case 0:
                return e.name.toString();
            case 1:
                return changes.value(e.name).toString();
            case 2:
                return e.type();
            case 3:
                return e.kind == 1 || e.kind == 4 ? QString("—") : bytes(e.size);
            case 4:
            case 5: {
                const auto timestamp = c == 4 ? e.modified : e.created;
                return timestamp ? QLocale().toString(QDateTime::fromSecsSinceEpoch(timestamp), QLocale::ShortFormat)
                                 : QString("—");
            }
            }
        }
        if (role == Qt::ToolTipRole && tooltips)
            return e.name.toString().toHtmlEscaped();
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
        }
        if (role == Qt::FontRole && c == 1) {
            QFont f = QApplication::font();
            f.setBold(true);
            return f;
        }
        return {};
    }
    Qt::ItemFlags flags(const QModelIndex &i) const override {
        if (!i.isValid())
            return Qt::NoItemFlags;
        if (base.isEmpty())
            return QAbstractTableModel::flags(i);
        auto flags = QAbstractTableModel::flags(i) | Qt::ItemIsDragEnabled;
        if (!i.column())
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
        if (base.isEmpty())
            return m;
        QList<QUrl> urls;
        for (auto i : idx)
            if (!i.column())
                urls << QUrl::fromLocalFile(QDir(base).filePath(rows.at(i.row()).name.toString()));
        m->setUrls(urls);
        return m;
    }
    void replace(DirectoryRows next) {
        if (rows.size() >= 8192 || next.size() >= 8192)
            reclaimAfterBrowse();
        beginResetModel();
        rows = std::move(next);
        endResetModel();
    }
    void git(QJsonObject next) {
        if (changes == next)
            return;
        changes = next;
        if (!rows.isEmpty())
            emit dataChanged(index(0, 1), index(rows.size() - 1, 1));
    }
};

// Both views use the same flat directory. Sort source row numbers once, then
// project that order for every keystroke. Thumbnails stay keyed by source row.
struct Filter : QAbstractProxyModel {
    Files &files;
    bool foldersFirst = true, hiddenLast = false, natural = false;
    std::optional<QCollator> collator;
    QVector<int> order, visible, inverse;
    QString query;
    bool showHidden = false;
    int column = 0;
    Qt::SortOrder direction = Qt::AscendingOrder;

    Filter(Files &f) : files(f) {
        setSourceModel(&files);
        connect(&files, &Files::modelAboutToBeReset, this, [this] { beginResetModel(); });
        connect(&files, &Files::modelReset, this, [this] {
            if (order.capacity() > 8192 && files.rowCount() < order.capacity() / 4) {
                order = QVector<int>();
                visible = QVector<int>();
                inverse = QVector<int>();
            }
            if (visible.isSharedWith(order))
                visible = QVector<int>();
            order.resize(files.rowCount());
            std::iota(order.begin(), order.end(), 0);
            reorder();
            endResetModel();
        });
        connect(&files, &Files::dataChanged, this, [this] {
            if (column == 1)
                invalidate();
            if (rowCount())
                emit dataChanged(index(0, 1), index(rowCount() - 1, 1));
        });
    }
    int rowCount(const QModelIndex &p = {}) const override { return p.isValid() ? 0 : visible.size(); }
    int columnCount(const QModelIndex &p = {}) const override { return files.columnCount(p); }
    QModelIndex parent(const QModelIndex &) const override { return {}; }
    QModelIndex index(int row, int col, const QModelIndex &p = {}) const override {
        return hasIndex(row, col, p) ? createIndex(row, col) : QModelIndex{};
    }
    QModelIndex mapToSource(const QModelIndex &i) const override {
        return i.model() == this ? files.index(visible.value(i.row(), -1), i.column()) : QModelIndex{};
    }
    QModelIndex mapFromSource(const QModelIndex &i) const override {
        return i.model() == &files ? index(inverse.value(i.row(), -1), i.column()) : QModelIndex{};
    }
    QVariant headerData(int section, Qt::Orientation orientation, int role) const override {
        return files.headerData(section, orientation, role);
    }
    int sortColumn() const { return column; }
    Qt::SortOrder sortOrder() const { return direction; }
    void sort(int col, Qt::SortOrder next) override {
        if (col == column && next == direction)
            return;
        column = col;
        direction = next;
        invalidate();
    }
    void invalidate() {
        emit layoutAboutToBeChanged({}, VerticalSortHint);
        const auto previous = persistentIndexList();
        QModelIndexList mapped;
        mapped.reserve(previous.size());
        for (auto i : previous)
            mapped.append(mapToSource(i));
        reorder();
        for (auto &i : mapped)
            i = mapFromSource(i);
        changePersistentIndexList(previous, mapped);
        emit layoutChanged({}, VerticalSortHint);
    }
    void filter(const QString &text, bool hidden) {
        if (text == query && hidden == showHidden)
            return;
        beginResetModel();
        query = text;
        showHidden = hidden;
        project();
        endResetModel();
    }

  private:
    void project() {
        if (query.isEmpty() && (showHidden || !files.rows.hasHidden())) {
            visible = order; // Implicitly shared until a filter excludes rows.
            inverse.resize(order.size());
            for (int i = 0; i < order.size(); ++i)
                inverse[order.at(i)] = i;
            return;
        }
        visible.clear();
        visible.reserve(order.size());
        inverse.fill(-1, order.size());
        for (int row : std::as_const(order)) {
            const auto &name = files.rows.at(row).name;
            if ((!showHidden && name.startsWith('.')) ||
                (query.size() == 1 ? !name.contains(query.at(0), Qt::CaseInsensitive)
                                   : !query.isEmpty() && !name.contains(query, Qt::CaseInsensitive)))
                continue;
            inverse[row] = visible.size();
            visible.append(row);
        }
    }
    void reorder() {
        if (natural && !collator) {
            collator.emplace();
            // The C locale has no numeric collation, even on ICU-enabled Qt.
            if (collator->locale().language() == QLocale::C)
                collator->setLocale(QLocale::English);
            collator->setNumericMode(true);
            collator->setCaseSensitivity(Qt::CaseInsensitive);
        }
        if (visible.isSharedWith(order))
            visible = QVector<int>();
        std::stable_sort(order.begin(), order.end(), [this](int a, int b) {
            const auto &x = files.rows.at(a), &y = files.rows.at(b);
            if (hiddenLast && x.name.startsWith('.') != y.name.startsWith('.'))
                return y.name.startsWith('.');
            if (foldersFirst && (x.kind == 1) != (y.kind == 1))
                return x.kind == 1;
            return direction == Qt::AscendingOrder ? less(x, y) : less(y, x);
        });
        project();
    }
    bool less(const Entry &x, const Entry &y) const {
        switch (column) {
        case 1:
            if (auto order =
                    files.changes.value(x.name).toString().compare(files.changes.value(y.name).toString()))
                return order < 0;
            break;
        case 2:
            if (auto order = x.type().compare(y.type()))
                return order < 0;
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
            return collator->compare(x.name, y.name) < 0;
        return x.name.compare(y.name, Qt::CaseInsensitive) < 0;
    }
};

static DirectoryRows unpack(const QByteArray &raw) {
    DirectoryRows out;
    out.reserve(raw.size());
    for (qsizetype pos = 0; pos + 25 < raw.size();) {
        const char *p = raw.constData() + pos;
        qsizetype end = raw.indexOf('\0', pos + 25);
        if (end < 0)
            break;
        out.append({p + 25, end - pos - 25}, qFromLittleEndian<quint64>(p + 1),
                   qFromLittleEndian<quint64>(p + 9), qFromLittleEndian<quint64>(p + 17), int(*p));
        pos = end + 1;
    }
    return out;
}
