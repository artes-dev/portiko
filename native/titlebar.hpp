void updateProvider() {
    engine->setText(modeLabel() + "  ");
    const auto color = mode() == 0 ? muted : mode() == 3 ? blue : lightTheme ? "#138637" : "#69ee60";
    providerDot->setStyleSheet(QString("background:%1;border-radius:4px;").arg(color));
    providerDot->setToolTip(mode() == 0   ? "Offline commands"
                            : mode() == 3 ? "Cloud provider"
                                          : "Local provider");
}
void positionKeycaps() {
    clearFilter->setVisible(!filter->text().isEmpty());
    filterKey->setVisible(filter->text().isEmpty() && filter->width() > 148);
    filterKey->adjustSize();
    filterKey->move(filter->width() - filterKey->width() - 8, (filter->height() - filterKey->height()) / 2);
    askKey->adjustSize();
    auto x = prompt->fontMetrics().horizontalAdvance(prompt->placeholderText()) + 26;
    askKey->setVisible(prompt->text().isEmpty() && prompt->width() > x + askKey->width() + 8);
    askKey->move(x, (prompt->height() - askKey->height()) / 2);
}
void toggleMaximized() {
    auto host = window();
    if (host->isMaximized())
        host->showNormal();
    else
        host->showMaximized();
}
void updateMaximizeButton() {
    const bool restore = window()->isMaximized();
    const auto symbol = restore ? "restore" : "maximize";
    maximize->setProperty("bfSymbol", symbol);
    maximize->setIcon(icon(symbol));
    maximize->setToolTip(restore ? "Restore" : "Maximize");
    maximize->setAccessibleName(maximize->toolTip());
}
void setupWindowButtons() {
    windowButtons->setObjectName("windowButtons");
    auto group = row(windowButtons);
    group->setSpacing(0);
    group->addWidget(divider(true));
    auto minimize = button("minus", "", "Minimize", [this] { window()->showMinimized(); }, "windowControl");
    maximize = button("maximize", "", "Maximize", [this] { toggleMaximized(); }, "windowControl");
    auto closeWindow = button("close", "", "Close window", [this] { window()->close(); }, "windowClose");
    for (auto btn : {minimize, maximize, closeWindow}) {
        btn->setFixedSize(42, 44);
        group->addWidget(btn);
    }
    updateMaximizeButton();
}
void changeEvent(QEvent *e) override {
    QWidget::changeEvent(e);
    if (e->type() == QEvent::WindowStateChange && maximize) {
        updateMaximizeButton();
        if (other)
            other->updateMaximizeButton();
    }
}
bool titleEvent(QEvent *e) {
    if (e->type() == QEvent::MouseButtonDblClick &&
        static_cast<QMouseEvent *>(e)->button() == Qt::LeftButton) {
        toggleMaximized();
        return true;
    }
    if (e->type() == QEvent::MouseButtonPress &&
        static_cast<QMouseEvent *>(e)->button() == Qt::LeftButton) {
        if (auto handle = window()->windowHandle())
            handle->startSystemMove();
        return true;
    }
    if (e->type() == QEvent::ContextMenu) {
        QMenu menu(this);
        menu.addAction("Minimize", this, [this] { window()->showMinimized(); });
        menu.addAction(maximize->toolTip(), this, [this] { toggleMaximized(); });
        menu.addSeparator();
        menu.addAction("Close window", this, [this] { window()->close(); });
        menu.exec(static_cast<QContextMenuEvent *>(e)->globalPos());
        return true;
    }
    return false;
}
