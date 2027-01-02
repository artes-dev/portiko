#pragma once
#include "recent_store.hpp"

// Recent entries are references to files in different directories. Keep them
// out of the folder model and its drag, rename and delete paths.
struct RecentTree final : QTreeWidget {
    inline static const QString location = QStringLiteral("recentfiles:/");
    QList<Recent::Item> entries;
    int visibleFiles = 0;

    RecentTree() {
        setObjectName("recentFiles");
        setAccessibleName("Recent Files");
        setHeaderLabels({"Name", "Location", "Opened"});
        setFrameShape(QFrame::NoFrame);
        setSelectionBehavior(SelectRows);
        setSelectionMode(ExtendedSelection);
        setEditTriggers(NoEditTriggers);
        setContextMenuPolicy(Qt::CustomContextMenu);
        setIconSize({22, 22});
        setIndentation(20);
        setTextElideMode(Qt::ElideMiddle);
        setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        header()->setStretchLastSection(false);
        header()->setSectionResizeMode(0, QHeaderView::Stretch);
        header()->setSectionResizeMode(1, QHeaderView::Fixed);
        header()->setSectionResizeMode(2, QHeaderView::ResizeToContents);
        header()->setSectionsMovable(false);
    }
    void resizeEvent(QResizeEvent *event) override {
        QTreeWidget::resizeEvent(event);
        const auto available = viewport()->width();
        setColumnHidden(1, available < 410);
        setColumnWidth(1, available * 38 / 100);
    }
    static QString dateLabel(QDate day, QDate today) {
        if (day == today)
            return "Today";
        if (day == today.addDays(-1))
            return "Yesterday";
        return QLocale().toString(day, QLocale::LongFormat);
    }
    const Recent::Item &file(const QModelIndex &idx) const {
        return entries.at(idx.siblingAtColumn(0).data(Qt::UserRole).toInt());
    }
    static Entry entry(const Recent::Item &item) {
        return {{item.path}, item.size, item.modified, item.created, 0};
    }
    QStringList paths() const {
        QStringList paths;
        for (const auto &idx : selectionModel()->selectedRows())
            if (idx.parent().isValid())
                paths << file(idx).path;
        return paths;
    }
    void showEntries(QList<Recent::Item> items, const QString &text, bool enabled) {
        const auto selected = paths();
        const auto current = currentIndex().parent().isValid() ? file(currentIndex()).path : QString();
        QSet<QDate> collapsed;
        if (text.isEmpty())
            for (int i = 0; i < topLevelItemCount(); ++i) {
                const auto group = topLevelItem(i);
                if (!group->isExpanded() && group->childCount())
                    collapsed.insert(group->data(0, Qt::UserRole).toDate());
            }
        const QSignalBlocker block(this);
        clear();
        entries = std::move(items);
        const auto today = QDate::currentDate();
        const auto locale = QLocale();
        const int height = qMax(30, fontMetrics().height() + 10);
        QTreeWidgetItem *group = nullptr;
        QDate last;
        visibleFiles = 0;
        for (int n = 0; n < entries.size(); ++n) {
            const auto &item = entries.at(n);
            if (!item.path.contains(text, Qt::CaseInsensitive))
                continue;
            const auto when = item.opened.toLocalTime();
            if (!group || last != when.date()) {
                last = when.date();
                group = new QTreeWidgetItem(this, {dateLabel(last, today)});
                group->setFlags(Qt::ItemIsEnabled);
                group->setFirstColumnSpanned(true);
                group->setData(0, Qt::UserRole, last);
                group->setExpanded(!collapsed.contains(last));
                auto title = font();
                title.setBold(true);
                group->setFont(0, title);
                group->setSizeHint(0, {0, height + 6});
                group->setBackground(0, palette().alternateBase());
            }
            const QFileInfo path(item.path);
            auto row = new QTreeWidgetItem(group, {path.fileName(), path.absolutePath(),
                                                   locale.toString(when.time(), QLocale::ShortFormat)});
            row->setFlags(Qt::ItemIsSelectable | Qt::ItemIsEnabled);
            row->setData(0, Qt::UserRole, n);
            row->setIcon(0, entry(item).symbol());
            row->setSizeHint(0, {0, height});
            row->setToolTip(0, item.path.toHtmlEscaped());
            row->setToolTip(1, item.path.toHtmlEscaped());
            row->setToolTip(2, locale.toString(when, QLocale::LongFormat).toHtmlEscaped());
            if (selected.contains(item.path))
                row->setSelected(true);
            if (current == item.path)
                setCurrentItem(row, 0, QItemSelectionModel::NoUpdate);
            ++visibleFiles;
        }
        if (!visibleFiles) {
            const auto hint = !enabled ? "Recent Files is turned off in Settings."
                              : entries.isEmpty() ? "No recent files"
                                                  : "No matching files";
            auto empty = new QTreeWidgetItem(this, {QString::fromUtf8(hint)});
            empty->setFirstColumnSpanned(true);
            empty->setFlags(Qt::NoItemFlags);
            empty->setSizeHint(0, {0, height * 2});
            empty->setTextAlignment(0, Qt::AlignCenter);
        }
    }
};
