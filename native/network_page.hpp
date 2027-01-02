#pragma once
#include "network_discovery.hpp"

// Keep discovered locations separate from real files. A server can present
// shares with identical names to those on other servers, so key rows by URL.
struct NetworkPage final : QWidget {
    QTreeWidget *tree = new QTreeWidget;
    QPushButton *open, *mount, *manual, *kde;
    Network::Discovery *discovery = nullptr;
    int visibleCount = 0;
    NetworkPage() {
        auto page = column(this);
        auto tools = row(nullptr, 6);
        tools->setContentsMargins(6, 6, 6, 0);
        page->addLayout(tools);
        tools->addWidget(manual = button("plus", "Connect to Server…", "Connect to Server", {}));
        tools->addWidget(kde = button("cloud", "KDE Locations", "Browse KDE network shortcuts", {}));
        tools->addStretch();
        tools->addWidget(open = button("folder", "Open", "Open selected location", {}));
        tools->addWidget(mount = button("drive", "Mount", "Mount selected share", {}));
        page->addWidget(tree);
        tree->setObjectName("networkShares");
        tree->setAccessibleName("Network shares");
        tree->setFrameShape(QFrame::NoFrame);
        tree->setHeaderLabels({"Name", "Type", "Location"});
        tree->setSelectionMode(QAbstractItemView::SingleSelection);
        tree->setSelectionBehavior(QAbstractItemView::SelectRows);
        tree->setEditTriggers(QAbstractItemView::NoEditTriggers);
        tree->setContextMenuPolicy(Qt::CustomContextMenu);
        tree->setIconSize({22, 22});
        tree->setTextElideMode(Qt::ElideMiddle);
        tree->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        tree->header()->setStretchLastSection(false);
        tree->header()->setSectionResizeMode(0, QHeaderView::Stretch);
        tree->header()->setSectionResizeMode(1, QHeaderView::ResizeToContents);
        tree->header()->setSectionResizeMode(2, QHeaderView::Fixed);
        tree->header()->setSectionsMovable(false);
    }
    void resizeEvent(QResizeEvent *ev) override {
        QWidget::resizeEvent(ev);
        tree->setColumnHidden(2, width() < 460);
        tree->setColumnWidth(2, width() * 42 / 100);
        kde->setVisible(width() > 580);
        manual->setText(width() > 420 ? "Connect to Server…" : "Connect…");
    }
    void stop() {
        if (discovery) {
            discovery->stop();
            discovery->deleteLater();
            discovery = nullptr;
        }
    }
    QString selected() const {
        const auto rows = tree->selectedItems();
        return rows.isEmpty() ? QString() : rows.first()->data(0, Qt::UserRole).toString();
    }
    void populate(const QList<Network::Item> &mounted, const QList<Network::Item> &saved,
                  const QString &filter, int scroll) {
        const QSignalBlocker guard(tree);
        const auto current = selected();
        QSet<QString> collapsed;
        for (int i = 0; i < tree->topLevelItemCount(); ++i) {
            auto group = tree->topLevelItem(i);
            if (group->childCount() && !group->isExpanded())
                collapsed.insert(group->text(0));
        }
        tree->clear();
        visibleCount = 0;
        QSet<QString> shown;
        auto group = [&](QString title, QList<Network::Item> items) {
            QTreeWidgetItem *heading = nullptr;
            std::sort(items.begin(), items.end(), [](const auto &a, const auto &b) {
                return a.name == b.name ? a.url < b.url : QString::localeAwareCompare(a.name, b.name) < 0;
            });
            for (const auto &item : std::as_const(items)) {
                if (shown.contains(item.url))
                    continue;
                shown.insert(item.url);
                if (!item.name.contains(filter, Qt::CaseInsensitive) &&
                    !item.type.contains(filter, Qt::CaseInsensitive) &&
                    !item.url.contains(filter, Qt::CaseInsensitive))
                    continue;
                if (!heading) {
                    heading = new QTreeWidgetItem(tree, {title});
                    heading->setFlags(Qt::ItemIsEnabled);
                    heading->setFirstColumnSpanned(true);
                    heading->setExpanded(!filter.isEmpty() || !collapsed.contains(title));
                    auto bold = font();
                    bold.setBold(true);
                    heading->setFont(0, bold);
                    heading->setBackground(0, palette().alternateBase());
                    heading->setSizeHint(0, {0, qMax(34, fontMetrics().height() + 14)});
                }
                const auto display =
                    Locations::isUrl(item.url) ? QUrl(item.url).toDisplayString() : item.url;
                auto row = new QTreeWidgetItem(heading, {item.name, item.type, display});
                row->setFlags(Qt::ItemIsEnabled | Qt::ItemIsSelectable);
                row->setData(0, Qt::UserRole, item.url);
                row->setSizeHint(0, {0, qMax(32, fontMetrics().height() + 12)});
                row->setIcon(
                    0, QIcon::fromTheme(Network::server(item.url) ? "network-server" : "folder-remote",
                                        icon("cloud")));
                auto hint = item.url.toHtmlEscaped();
                if (discovery && discovery->failed.contains(item.url)) {
                    row->setIcon(1, QIcon::fromTheme("dialog-warning", icon("info")));
                    hint += "\nCould not list shares. Open the server to retry or sign in.";
                }
                for (int col = 0; col < 3; ++col)
                    row->setToolTip(col, hint);
                if (item.url == current)
                    tree->setCurrentItem(row);
                ++visibleCount;
            }
        };
        group("Mounted", mounted);
        group("Saved", saved);
        if (discovery) {
            QList<Network::Item> servers, shares;
            for (const auto &item : std::as_const(discovery->items))
                (Network::server(item.url) ? servers : shares) << item;
            group("Discovered Shares", shares);
            group("Servers", servers);
        }
        if (!visibleCount) {
            auto hint = new QTreeWidgetItem(tree);
            hint->setFirstColumnSpanned(true);
            hint->setFlags(Qt::NoItemFlags);
            hint->setText(0, discovery && discovery->busy() ? "Looking for network shares…"
                             : !filter.isEmpty()
                                 ? "No matching locations"
                                 : "No shares found. Use Connect to Server to enter an address.");
            hint->setSizeHint(0, {0, 64});
            hint->setTextAlignment(0, Qt::AlignCenter);
        }
        tree->verticalScrollBar()->setValue(scroll);
    }
};
