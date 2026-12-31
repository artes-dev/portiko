// The dialog collects explicit options. The worker validates identities and
// destinations again before applying either a preview or its inverse.
void batchRename() {
    if (!requireFolder())
        return;
    if (mutation || scanner || !search.isEmpty()) {
        say("Finish the current operation and exit recursive search first");
        return;
    }
    renameDelay.stop();
    const auto selected = list->selectionModel()->selectedRows();
    const bool subset = !selected.isEmpty();
    const int count = subset ? selected.size() : sorted.rowCount();
    QStringList names;
    for (int i = 0; i < count; ++i) {
        const auto index = subset ? selected.at(i) : sorted.index(i, 0);
        const auto &entry = files.rows.at(sorted.mapToSource(index).row());
        if (entry.kind == 0)
            names << entry.name.toString();
    }
    if (names.isEmpty()) {
        say("No regular files to rename");
        return;
    }
    const auto folder = path;
    const auto scope = subset ? QString("Selected files (%1)").arg(names.size())
                              : QString("All visible files (%1)").arg(names.size());
    QDialog dialog(this);
    dialog.setWindowTitle("Batch Rename");
    auto layout = column(&dialog, 14);
    layout->setSpacing(12);
    layout->addWidget(label(scope, "fieldTitle"));
    auto form = new QFormLayout;
    layout->addLayout(form);
    auto action = new QComboBox;
    action->addItem("Number before extension", "number");
    action->addItem("Add prefix", "prefix");
    action->addItem("Add suffix before extension", "suffix");
    action->addItem("Replace text", "replace");
    action->addItem("Convert to lowercase (ASCII)", "lowercase");
    form->addRow("&Operation:", action);
    auto order = new QComboBox;
    order->addItem("Name", "name");
    order->addItem("Creation date", "created");
    order->addItem("Modified date", "modified");
    order->addItem("Size", "size");
    form->addRow("Number &by:", order);
    auto descending = new QCheckBox("&Descending order");
    form->addRow(descending);
    auto text = new QLineEdit;
    auto replacement = new QLineEdit;
    form->addRow("&Text:", text);
    form->addRow("&Replace with:", replacement);
    auto buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    auto previewButton = buttons->button(QDialogButtonBox::Ok);
    previewButton->setText("&Preview");
    previewButton->setDefault(true);
    layout->addWidget(buttons);
    auto updateFields = [&] {
        const auto op = action->currentData().toString();
        const bool needsText = op == "prefix" || op == "suffix" || op == "replace";
        form->setRowVisible(order, op == "number");
        form->setRowVisible(descending, op == "number");
        form->setRowVisible(text, needsText);
        form->setRowVisible(replacement, op == "replace");
        previewButton->setEnabled(!needsText || !text->text().isEmpty());
        dialog.adjustSize();
    };
    connect(action, &QComboBox::currentIndexChanged, &dialog, updateFields);
    connect(text, &QLineEdit::textChanged, &dialog, updateFields);
    connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    updateFields();
    if (!dialog.exec() || folder != path || mutation)
        return;
    QJsonObject options{{"action", action->currentData().toString()},
                        {"text", text->text()}, {"replacement", replacement->text()}};
    if (action->currentData() == "number") {
        options.insert("order", order->currentData().toString());
        options.insert("descending", descending->isChecked());
    }
    const int gen = generation;
    job({"--plan", folder}, json({{"intent", options}, {"files", array(names)}}),
        [this, folder, scope, gen](QByteArray plan) {
            if (gen == generation)
                confirm(plan, folder, scope, false);
        });
}

// Read only the visible cells from the plan, even for a very large batch.
struct RenamePreview : QAbstractTableModel {
    QJsonArray steps;
    RenamePreview(QJsonArray steps, QObject *parent) : QAbstractTableModel(parent), steps(std::move(steps)) {}
    int rowCount(const QModelIndex &parent = {}) const override { return parent.isValid() ? 0 : steps.size(); }
    int columnCount(const QModelIndex &parent = {}) const override { return parent.isValid() ? 0 : 2; }
    QVariant headerData(int column, Qt::Orientation axis, int role) const override {
        if (role == Qt::DisplayRole && axis == Qt::Horizontal)
            return column ? "New name" : "Current name";
        return {};
    }
    QVariant data(const QModelIndex &index, int role) const override {
        if (!index.isValid())
            return {};
        if (role == Qt::ForegroundRole && index.column())
            return QColor(accent);
        if (role != Qt::DisplayRole && role != Qt::ToolTipRole)
            return {};
        auto name = steps.at(index.row()).toObject().value(index.column() ? "after" : "before").toString();
        return role == Qt::ToolTipRole ? name.toHtmlEscaped() : name;
    }
};
void undoBatch() {
    if (undo.isEmpty()) {
        say("No batch to undo");
        return;
    }
    confirm(undo, undoFolder, "Undo last batch", true);
}
void confirm(QByteArray plan, QString folder, QString scope, bool reverse) {
    if (mutation)
        return;
    auto steps = QJsonDocument::fromJson(plan).array();
    if (steps.isEmpty()) {
        say("Nothing to change");
        return;
    }
    QDialog dlg(this);
    dlg.resize(740, 480);
    dlg.setWindowTitle("Review changes");
    auto v = column(&dlg, 18);
    v->setSpacing(12);
    v->addWidget(
        label(QString("%1  ·  %2 files").arg(reverse ? "Restore names" : "Review rename").arg(steps.size()),
              "title"));
    auto l = label(folder + "   /   " + scope, "small");
    l->setWordWrap(true);
    v->addWidget(l);
    auto table = new QTableView;
    table->setModel(new RenamePreview(steps, table));
    table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    table->setShowGrid(false);
    table->verticalHeader()->hide();
    table->horizontalHeader()->setFixedHeight(34);
    table->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    v->addWidget(table, 1);
    auto line = row();
    v->addLayout(line);
    line->addWidget(label("Existing names will never be overwritten.", "small"));
    line->addStretch();
    auto buttons = new QDialogButtonBox(QDialogButtonBox::Cancel);
    auto apply = buttons->addButton(reverse ? "&Restore Names" : "&Apply Rename", QDialogButtonBox::AcceptRole);
    apply->setAutoDefault(false);
    buttons->button(QDialogButtonBox::Cancel)->setDefault(true);
    line->addWidget(buttons);
    connect(buttons, &QDialogButtonBox::accepted, &dlg, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);
    if (!dlg.exec())
        return;
    mutation = true;
    say("Applying…");
    job(
        {"--apply", folder}, plan,
        [=, this](auto out) {
            mutation = false;
            undo = reverse ? QByteArray() : out;
            undoFolder = folder;
            if (folder == path)
                load(true);
            active()->setFocus();
            say(reverse ? "Names restored" : "Renamed  ·  Ctrl+Z to undo");
        },
        [this](QString msg) {
            mutation = false;
            load(true);
            problem(msg);
        });
}
