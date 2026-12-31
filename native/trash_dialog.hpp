#pragma once
#include "trash_store.hpp"

struct TrashModel : QAbstractTableModel {
    QList<Trash::Item> items;
    int rowCount(const QModelIndex &parent = {}) const override {
        return parent.isValid() ? 0 : items.size();
    }
    int columnCount(const QModelIndex &parent = {}) const override { return parent.isValid() ? 0 : 4; }
    QVariant headerData(int column, Qt::Orientation direction, int role) const override {
        static const QStringList titles{"Name", "Original location", "Size", "Deleted"};
        if (direction == Qt::Horizontal && role == Qt::DisplayRole)
            return titles.value(column);
        return {};
    }
    QVariant data(const QModelIndex &idx, int role) const override {
        if (!idx.isValid())
            return {};
        const auto &item = items.at(idx.row());
        const int col = idx.column();
        if (role == Qt::DecorationRole && col == 0)
            return Entry{item.name(), 0, 0, 0, item.kind}.symbol();
        if (role == Qt::ToolTipRole)
            return item.original.isEmpty() ? "Original location unavailable"
                                           : item.original.toHtmlEscaped();
        if (role == Qt::UserRole && col == 2)
            return item.kind ? -1LL : item.size;
        if (role == Qt::UserRole && col == 3)
            return item.deleted;
        if (role != Qt::DisplayRole && role != Qt::UserRole)
            return {};
        if (col == 0)
            return item.name();
        if (col == 1)
            return item.original.isEmpty() ? QString("Unknown") : QFileInfo(item.original).path();
        if (col == 2)
            return item.kind ? QString("—") : bytes(item.size);
        return item.deleted.isValid() ? item.deleted.toString("MMM d, yyyy   HH:mm") : QString("—");
    }
    void replace(QList<Trash::Item> next) {
        beginResetModel();
        items = std::move(next);
        endResetModel();
    }
};

// A dedicated view keeps normal file operations, previews and extensions away
// from Trash internals. All disk access happens off the GUI thread.
struct TrashDialog : QDialog {
    QStringList volumes;
    TrashModel model;
    QSortFilterProxyModel proxy;
    QTreeView *view = new QTreeView;
    QLineEdit *filter = new QLineEdit;
    QLabel *summary = label("", "meta"), *message = label("", "meta"),
           *placeholder = label("", "fieldTitle");
    QStackedWidget *pages = new QStackedWidget;
    QPushButton *refresh, *restore, *empty, *doneButton;
    bool busy = false, writing = false;

    explicit TrashDialog(QWidget *parent, QStringList drives, bool emptyOnOpen = false)
        : QDialog(parent), volumes(std::move(drives)) {
        setWindowTitle("Trash");
        setObjectName("trashDialog");
        resize(910, 534);
        setMinimumSize(650, 350);
        auto layout = column(this, 20);
        layout->setSpacing(15);
        auto heading = row();
        auto mark = label("");
        mark->setPixmap(icon("trash", accent).pixmap(25, 25));
        heading->addWidget(mark);
        heading->addWidget(label("Trash", "title"));
        heading->addSpacing(8);
        heading->addWidget(summary, 1);
        filter->addAction(icon("search", muted), QLineEdit::LeadingPosition);
        filter->setPlaceholderText("Filter by name or location");
        filter->setClearButtonEnabled(true);
        filter->setFixedWidth(245);
        heading->addWidget(filter);
        refresh = button("refresh", "", "Refresh Trash  F5", [this] { load(); });
        heading->addWidget(refresh);
        layout->addLayout(heading);

        proxy.setSourceModel(&model);
        proxy.setFilterKeyColumn(-1);
        proxy.setFilterCaseSensitivity(Qt::CaseInsensitive);
        proxy.setSortRole(Qt::UserRole);
        proxy.setSortCaseSensitivity(Qt::CaseInsensitive);
        view->setModel(&proxy);
        view->setRootIsDecorated(false);
        view->setUniformRowHeights(true);
        view->setSelectionMode(QAbstractItemView::ExtendedSelection);
        view->setSelectionBehavior(QAbstractItemView::SelectRows);
        view->setTextElideMode(Qt::ElideMiddle);
        view->setIconSize({20, 20});
        view->setAccessibleName("Trashed items");
        view->header()->setStretchLastSection(false);
        view->header()->setMinimumSectionSize(80);
        view->setColumnWidth(0, 248);
        view->header()->setSectionResizeMode(1, QHeaderView::Stretch);
        view->setColumnWidth(2, 105);
        view->setColumnWidth(3, 180);
        view->sortByColumn(3, Qt::DescendingOrder);
        view->setSortingEnabled(true);
        pages->addWidget(view);
        auto blank = new QWidget;
        auto center = column(blank);
        center->addStretch();
        auto bin = label("");
        bin->setPixmap(icon("trash", muted).pixmap(44, 44));
        center->addWidget(bin, 0, Qt::AlignCenter);
        center->addSpacing(6);
        center->addWidget(placeholder, 0, Qt::AlignCenter);
        center->addStretch();
        pages->addWidget(blank);
        layout->addWidget(pages, 1);
        message->setWordWrap(true);
        message->hide();
        layout->addWidget(message);

        auto controls = row();
        empty = button(
            "trash", "Empty Trash…", "Permanently delete all items in Trash", [this] { emptyTrash(); },
            "emptyTrash", lightTheme ? "#ad2536" : "#ff9398");
        restore = button("recover", "Restore", "Return selected items to their original locations",
                         [this] { restoreSelected(); });
        doneButton = button("", "Close", "Close Trash", [this] { reject(); }, "primary");
        controls->addWidget(empty);
        controls->addStretch();
        controls->addWidget(restore);
        controls->addWidget(doneButton);
        layout->addLayout(controls);
        for (auto b : {refresh, empty, restore, doneButton}) {
            b->setFocusPolicy(Qt::StrongFocus);
            b->setAutoDefault(false);
        }
        connect(filter, &QLineEdit::textChanged, this, [this](const QString &text) {
            proxy.setFilterFixedString(text);
            updateControls();
        });
        connect(view->selectionModel(), &QItemSelectionModel::selectionChanged, this,
                [this] { updateControls(); });
        connect(new QShortcut(QKeySequence::Refresh, this), &QShortcut::activated, this,
                [this] { load(); });
        connect(new QShortcut(QKeySequence::Find, this), &QShortcut::activated, filter, [this] {
            filter->setFocus();
            filter->selectAll();
        });
        load(emptyOnOpen);
    }

    void reject() override {
        if (!writing)
            QDialog::reject();
    }
    QList<Trash::Item> selected() const {
        QList<Trash::Item> result;
        for (const auto &idx : view->selectionModel()->selectedRows())
            result << model.items.at(proxy.mapToSource(idx).row());
        return result;
    }
    void updateControls() {
        const auto total = model.rowCount();
        auto rows = selected();
        refresh->setEnabled(!busy);
        empty->setEnabled(!busy && total > 0);
        restore->setEnabled(!busy && !rows.isEmpty() &&
                            std::all_of(rows.begin(), rows.end(),
                                        [](const auto &item) { return !item.original.isEmpty(); }));
        doneButton->setEnabled(!writing);
        if (busy)
            return;
        auto info = total == 1 ? QString("1 item") : QString("%1 items").arg(total);
        if (!rows.isEmpty())
            info += QString("  ·  %1 selected").arg(rows.size());
        summary->setText(info);
        pages->setCurrentIndex(proxy.rowCount() ? 0 : 1);
        placeholder->setText(total                 ? "No matching items"
                             : message->isHidden() ? "Trash is empty"
                                                   : "No items to show");
    }
    void emptyTrash() {
        if (busy || model.items.isEmpty())
            return;
        const int n = model.rowCount();
        QMessageBox box(QMessageBox::Warning, "Empty Trash",
                        n == 1 ? "Permanently delete the item in Trash?"
                               : QString("Permanently delete all %1 items in Trash?").arg(n),
                        QMessageBox::Cancel, this);
        box.setInformativeText(
            proxy.rowCount() < n
                ? "This includes items hidden by the filter and all folder contents. This cannot be undone."
                : "This includes the contents of any trashed folders. This cannot be undone.");
        auto confirm = box.addButton("Empty Trash", QMessageBox::DestructiveRole);
        box.setDefaultButton(QMessageBox::Cancel);
        box.exec();
        if (box.clickedButton() == confirm)
            load(false, model.items, Trash::Operation::Empty);
    }
    void restoreSelected() {
        if (!restore->isEnabled())
            return;
        load(false, selected(), Trash::Operation::Restore);
    }
    void load(bool emptyOnOpen = false, QList<Trash::Item> batch = {},
              Trash::Operation op = Trash::Operation::Empty) {
        if (busy)
            return;
        busy = true;
        writing = !batch.isEmpty();
        message->hide();
        auto progress = !writing                        ? "Reading Trash…"
                        : op == Trash::Operation::Empty ? "Emptying Trash…"
                                                        : "Restoring…";
        summary->setText(progress);
        placeholder->setText(progress);
        if (!model.rowCount())
            pages->setCurrentIndex(1);
        updateControls();
        struct Result {
            Trash::Listing listing;
            int failures = 0;
        };
        auto watcher = new QFutureWatcher<Result>(this);
        connect(watcher, &QFutureWatcherBase::finished, this, [this, watcher, emptyOnOpen, op] {
            watcher->deleteLater();
            auto result = watcher->result();
            model.replace(std::move(result.listing.items));
            QStringList warnings;
            if (result.failures) {
                warnings
                    << (op == Trash::Operation::Restore
                            ? QString("Could not restore %1 item(s). Check that the original folders exist "
                                      "and the names are available.")
                                  .arg(result.failures)
                            : QString(
                                  "Could not remove %1 item(s). They may have changed or be inaccessible.")
                                  .arg(result.failures));
            }
            if (!result.listing.problems.isEmpty())
                warnings << "Could not read Trash in " + result.listing.problems.join(", ") + ".";
            message->setText(warnings.join("\n"));
            message->setVisible(!warnings.isEmpty());
            busy = writing = false;
            updateControls();
            if (emptyOnOpen)
                emptyTrash();
        });
        watcher->setFuture(QtConcurrent::run([paths = volumes, batch = std::move(batch), op] {
            Result result;
            for (const auto &item : batch)
                if (!Trash::apply(item, op))
                    ++result.failures;
            result.listing = Trash::scan(paths);
            return result;
        }));
    }
};
