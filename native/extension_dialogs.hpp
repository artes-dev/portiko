#pragma once

// Collect command-specific inputs and approval in one native dialog. A manifest
// may request fields, never executable code, HTML or an arbitrary widget.
static bool extensionForm(QWidget *parent, const Extension &e, const ExtensionCommand &cmd,
                          const QString &permission, QJsonObject &values) {
    QDialog dialog(parent);
    dialog.setObjectName("extensionForm");
    dialog.setWindowTitle(e.name);
    dialog.setMinimumWidth(520);
    auto layout = column(&dialog, 20);
    layout->setSpacing(16);
    auto heading = row();
    auto mark = label("");
    mark->setPixmap(icon(cmd.icon, accent).pixmap(24));
    heading->addWidget(mark);
    heading->addWidget(label(cmd.label.chopped(cmd.label.endsWith("…") ? 1 : 0), "title"), 1);
    layout->addLayout(heading);
    auto fields = new QFormLayout;
    fields->setSpacing(10);
    layout->addLayout(fields);
    QList<std::function<void()>> read;
    for (const auto &field : cmd.inputs) {
        auto spec = field.toObject();
        auto id = spec["id"].toString(), type = spec["type"].toString();
        QWidget *editor;
        if (type == "integer") {
            auto n = new QSpinBox;
            n->setButtonSymbols(QAbstractSpinBox::NoButtons);
            n->setRange(spec["min"].toInt(), spec["max"].toInt());
            n->setValue(spec["default"].toInt());
            editor = n;
            read << [n, id, &values] { values[id] = n->value(); };
        } else if (type == "choice") {
            auto choice = new PreferenceChoice;
            for (const auto &option : spec["options"].toArray())
                choice->addItem(option.toString());
            choice->setCurrentText(spec["default"].toString());
            editor = choice;
            read << [choice, id, &values] { values[id] = choice->currentText(); };
        } else {
            auto text = new QLineEdit(spec["default"].toString());
            text->setMaxLength(256);
            editor = text;
            read << [text, id, &values] { values[id] = text->text(); };
        }
        auto caption = spec["label"].toString();
        editor->setAccessibleName(caption);
        editor->setObjectName("input-" + id);
        if (auto number = qobject_cast<QSpinBox *>(editor)) {
            auto stepper = row();
            stepper->addWidget(number, 1);
            auto down = button("minus", "", "Decrease " + caption, [number] { number->stepDown(); });
            auto up = button("plus", "", "Increase " + caption, [number] { number->stepUp(); });
            down->setAutoRepeat(true);
            up->setAutoRepeat(true);
            stepper->addWidget(down);
            stepper->addWidget(up);
            fields->addRow(label(caption), stepper);
        } else {
            fields->addRow(label(caption), editor);
        }
    }
    auto note = label(permission, "meta");
    note->setWordWrap(true);
    note->setObjectName("permission");
    note->setTextInteractionFlags(Qt::TextSelectableByMouse);
    layout->addWidget(note);
    auto buttons = new QDialogButtonBox(QDialogButtonBox::Cancel);
    auto run = buttons->addButton("Run", QDialogButtonBox::AcceptRole);
    run->setObjectName("primary");
    buttons->button(QDialogButtonBox::Cancel)->setDefault(true);
    layout->addWidget(buttons);
    dialog.ensurePolished();
    note->setMinimumHeight(note->heightForWidth(462) + 6);
    dialog.resize(520, layout->totalHeightForWidth(520));
    QObject::connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
    QObject::connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    if (dialog.exec() != QDialog::Accepted)
        return false;
    for (auto &get : read)
        get();
    return true;
}

struct ExtensionChoices : QDialog {
    QTreeWidget *list = new QTreeWidget;
    QLabel *count = label("", "meta");
    QPushButton *apply;
    static bool valid(const QJsonObject &result, bool continuation) {
        const auto items = result["items"].toArray();
        const auto title = result["title"].toString();
        if (!result["items"].isArray() || items.size() > 10000 || title.trimmed().isEmpty() ||
            title.size() > 120 || result["summary"].toString().size() > 1024 ||
            (continuation && !Extension::validLabel(result["action"].toString())))
            return false;
        QSet<QString> keys;
        for (const auto &value : items) {
            const auto item = value.toObject();
            auto id = item["id"].toString(), name = item["label"].toString();
            if (id.isEmpty() || id.size() > 4096 || id.contains(QChar::Null) || keys.contains(id) ||
                name.isEmpty() || name.size() > 4096 || item["detail"].toString().size() > 256 ||
                (item.contains("checked") && !item["checked"].isBool()))
                return false;
            keys.insert(id);
        }
        return true;
    }
    ExtensionChoices(QWidget *parent, const QJsonObject &result, const Extension &e, bool continuation)
        : QDialog(parent) {
        setWindowTitle(result["title"].toString());
        setObjectName("extensionChoices");
        auto layout = column(this, 20);
        layout->setSpacing(14);
        auto heading = row();
        heading->addWidget(label(windowTitle(), "title"), 1);
        heading->addWidget(count);
        layout->addLayout(heading);
        auto summary = label(result["summary"].toString(), "meta");
        summary->setWordWrap(true);
        layout->addWidget(summary);
        auto items = result["items"].toArray();
        auto controls = row();
        auto filter = new QLineEdit;
        filter->setAccessibleName("Filter results");
        filter->setPlaceholderText("Filter by name");
        filter->addAction(icon("search", muted), QLineEdit::LeadingPosition);
        filter->setClearButtonEnabled(true);
        controls->addWidget(filter, 1);
        auto setVisibleChecks = [&](Qt::CheckState state) {
            QSignalBlocker block(list);
            for (int i = 0; i < list->topLevelItemCount(); ++i) {
                auto it = list->topLevelItem(i);
                if (!it->isHidden())
                    it->setCheckState(0, state);
            }
            updateCount();
        };
        controls->addWidget(
            button("", "Check visible", "Check all visible items", [=] { setVisibleChecks(Qt::Checked); }));
        controls->addWidget(button("", "Uncheck visible", "Uncheck all visible items",
                                   [=] { setVisibleChecks(Qt::Unchecked); }));
        layout->addLayout(controls);
        list->setAccessibleName("Results");
        list->setRootIsDecorated(false);
        list->setUniformRowHeights(true);
        list->setHeaderLabels({"Name", "Details"});
        list->header()->setStretchLastSection(false);
        list->header()->setSectionResizeMode(0, QHeaderView::Stretch);
        list->setColumnWidth(1, 195);
        list->setTextElideMode(Qt::ElideMiddle);
        for (const auto &value : items) {
            const auto item = value.toObject();
            const auto name = item["label"].toString().replace('\n', "\\n").replace('\r', "\\r");
            auto it = new QTreeWidgetItem(list, {name, item["detail"].toString()});
            it->setData(0, Qt::UserRole, item["id"].toString());
            it->setToolTip(0, name.toHtmlEscaped());
            it->setCheckState(0, item["checked"].toBool() ? Qt::Checked : Qt::Unchecked);
        }
        layout->addWidget(list, 1);
        if (items.isEmpty()) {
            for (int i = 0; i < controls->count(); ++i)
                controls->itemAt(i)->widget()->hide();
            list->hide();
            count->hide();
            resize(480, 160);
        } else {
            resize(760, 510);
            if (continuation) {
                auto note = label("Continuing runs " + e.program +
                                      " again with the checked items. It can change files.",
                                  "small");
                note->setWordWrap(true);
                layout->addWidget(note);
            }
        }
        auto buttons =
            new QDialogButtonBox(items.isEmpty() ? QDialogButtonBox::Close : QDialogButtonBox::Cancel);
        QString action = continuation ? result["action"].toString() : QString("Select checked files");
        apply = buttons->addButton(action.replace("&", "&&"), QDialogButtonBox::AcceptRole);
        apply->setObjectName("primary");
        apply->setVisible(!items.isEmpty());
        buttons->button(items.isEmpty() ? QDialogButtonBox::Close : QDialogButtonBox::Cancel)
            ->setDefault(true);
        layout->addWidget(buttons);
        connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
        connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
        connect(filter, &QLineEdit::textChanged, this, [this](const QString &text) {
            for (int i = 0; i < list->topLevelItemCount(); ++i) {
                auto it = list->topLevelItem(i);
                it->setHidden(!it->text(0).contains(text, Qt::CaseInsensitive));
            }
            updateCount();
        });
        connect(list, &QTreeWidget::itemChanged, this, [this] { updateCount(); });
        updateCount();
    }
    QStringList checked() const {
        QStringList result;
        for (int i = 0; i < list->topLevelItemCount(); ++i) {
            auto it = list->topLevelItem(i);
            if (it->checkState(0) == Qt::Checked)
                result << it->data(0, Qt::UserRole).toString();
        }
        return result;
    }
    void updateCount() {
        int selected = 0, hidden = 0;
        for (int i = 0; i < list->topLevelItemCount(); ++i) {
            auto it = list->topLevelItem(i);
            if (it->checkState(0) == Qt::Checked) {
                ++selected;
                hidden += it->isHidden();
            }
        }
        auto message = QString("%1 of %2 checked").arg(selected).arg(list->topLevelItemCount());
        if (hidden)
            message += QString("  ·  %1 hidden").arg(hidden);
        count->setText(message);
        apply->setEnabled(selected > 0);
    }
};
