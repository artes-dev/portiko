#pragma once
#include "listing.hpp"

inline QIcon Entry::symbol() const {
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

struct Files : QAbstractTableModel {
    DirectoryRows rows;
    std::function<void(const Entry &, QString)> renameRequested;
    QJsonObject changes;
    QString base;
    bool tooltips = true;
    // Adjacent rows often share sizes and timestamps. Limit reuse to the
    // current event loop pass so timezone and locale changes take effect.
    mutable quint64 lastDate = 0, lastSize = 0;
    mutable QString dateLabel, sizeLabel;
    mutable bool clearQueued = false;
    void reuseLabels() const {
        if (clearQueued)
            return;
        clearQueued = true;
        QTimer::singleShot(0, this, [this] {
            dateLabel.clear();
            sizeLabel.clear();
            clearQueued = false;
        });
    }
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
                return e.gitMark(changes);
            case 2:
                return e.type();
            case 3:
                if (e.kind == 1 || e.kind == 4)
                    return QStringLiteral("—");
                if (e.size != lastSize || sizeLabel.isEmpty()) {
                    reuseLabels();
                    lastSize = e.size;
                    sizeLabel = bytes(e.size);
                }
                return sizeLabel;
            case 4:
            case 5: {
                const auto timestamp = c == 4 ? e.modified : e.created;
                if (!timestamp)
                    return QStringLiteral("—");
                if (timestamp != lastDate || dateLabel.isEmpty()) {
                    reuseLabels();
                    lastDate = timestamp;
                    dateLabel = QLocale().toString(QDateTime::fromSecsSinceEpoch(timestamp), QLocale::ShortFormat);
                }
                return dateLabel;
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
                auto t = e.gitMark(changes);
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
        next.packNames();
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
    QVector<int> order, visible, restoredOrder;
    mutable QVector<int> inverse;
    // Share the common dotfile-free projection with filter clear and hide.
    // Keep the additional indexes bounded for very large folders.
    QVector<int> plain;
    QString query;
    bool showHidden = false;
    int column = 0;
    Qt::SortOrder direction = Qt::AscendingOrder;

    Filter(Files &f) : files(f) {
        setSourceModel(&files);
        connect(&files, &Files::modelAboutToBeReset, this, [this] { beginResetModel(); });
        connect(&files, &Files::modelReset, this, [this] {
            if (!restoredOrder.isEmpty() && restoredOrder.size() == files.rowCount()) {
                order = std::exchange(restoredOrder, {});
                plain = {};
                project();
                endResetModel();
                return;
            }
            restoredOrder = {};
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
        if (i.model() != &files || visible.isEmpty())
            return {};
        // Painting and scrolling map only from the view to the source. Build
        // the reverse index on demand for selection and persistent indexes.
        if (inverse.isEmpty()) {
            inverse.fill(-1, order.size());
            for (int row = 0; row < visible.size(); ++row)
                inverse[visible.at(row)] = row;
        }
        return index(inverse.value(i.row(), -1), i.column());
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
    // When the dotfiles form one contiguous range, Qt can shift existing
    // indexes and selections without resetting either view or its headers.
    bool toggleDotfiles(bool hidden) {
        if (!query.isEmpty() || showHidden == hidden)
            return false;
        if (!files.rows.hasHidden()) {
            showHidden = hidden;
            return true;
        }
        if (plain.isEmpty() || plain.size() >= order.size())
            return false;
        const int count = order.size() - plain.size();
        const int first = std::mismatch(plain.cbegin(), plain.cend(), order.cbegin()).first - plain.cbegin();
        if (!std::equal(plain.cbegin() + first, plain.cend(), order.cbegin() + first + count))
            return false;
        if (hidden)
            beginInsertRows({}, first, first + count - 1);
        else
            beginRemoveRows({}, first, first + count - 1);
        showHidden = hidden;
        project();
        if (hidden)
            endInsertRows();
        else
            endRemoveRows();
        return true;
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
        inverse.clear();
        if (query.isEmpty() && !showHidden && !plain.isEmpty()) {
            visible = plain;
            return;
        }
        if (query.isEmpty() && (showHidden || !files.rows.hasHidden())) {
            visible = order; // Implicitly shared until a filter excludes rows.
            return;
        }
        if (visible.isSharedWith(plain) || visible.isSharedWith(order))
            visible = {};
        visible.clear();
        visible.reserve(order.size());
        const NameMatch matches(files.rows, query);
        for (int row : std::as_const(order)) {
            if (!matches.accepts(row, showHidden))
                continue;
            visible.append(row);
        }
        if (query.isEmpty() && !showHidden && order.size() <= 65536)
            plain = visible;
    }
    void reorder() {
        plain = {};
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
        if (column == 0 && !natural &&
            files.rows.orderNames(order, direction == Qt::DescendingOrder, foldersFirst, hiddenLast, false)) {
            project();
            return;
        }
        std::stable_sort(order.begin(), order.end(), [this](int a, int b) {
            const auto &x = files.rows.at(a), &y = files.rows.at(b);
            if (hiddenLast && x.dotfile() != y.dotfile())
                return y.dotfile();
            if (foldersFirst && (x.kind == 1) != (y.kind == 1))
                return x.kind == 1;
            return direction == Qt::AscendingOrder ? less(x, y) : less(y, x);
        });
        project();
    }
    bool less(const Entry &x, const Entry &y) const {
        switch (column) {
        case 1:
            if (auto order = x.gitMark(files.changes).compare(y.gitMark(files.changes)))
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
            return x.withUtf16([&](QStringView left) {
                return y.withUtf16([&](QStringView right) { return collator->compare(left, right) < 0; });
            });
        return x.name.compare(y.name, Qt::CaseInsensitive) < 0;
    }
};
