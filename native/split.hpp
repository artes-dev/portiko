// Leave space for filenames when the browser shares its width with another pane.
// Hide optional columns only until the view can accommodate them again.
void updateColumns() {
    auto available = views->width() - 196;
    auto column = [&](int id, bool enabled) {
        int width = list->horizontalHeader()->sectionSize(id);
        const int defaults[] = {0, 62, 103, 107, 184, 184};
        if (!width)
            width = defaults[id];
        bool show = enabled && (views->width() >= 680 || width <= available);
        list->setColumnHidden(id, !show);
        if (show)
            available -= width;
    };
    column(1, !branchName.isEmpty() && search.isEmpty() && prefs.value("gitColumn", true).toBool());
    column(3, prefs.value("sizeColumn", true).toBool());
    column(4, prefs.value("modifiedColumn", true).toBool());
    column(2, prefs.value("typeColumn", true).toBool());
    column(5, prefs.value("createdColumn", false).toBool());
}
void compactHeader() {
    const int available = surface->width();
    const int unit = qMax(32, back->sizeHint().width() + 4);
    const bool narrow = available < 21 * unit;
    // Leave room for names even when a previously wide inspector is open.
    pane->setMaximumWidth(qMax(pane->minimumWidth(), available - 14 * fontMetrics().height()));
    upButton->setVisible(available >= 14 * unit);
    refreshButton->setVisible(available >= 23 * unit);
    hiddenBtn->setVisible(available >= 26 * unit);
    pin->setVisible(!narrow);
    peek->setVisible(available >= 16 * unit);
    splitButton->setVisible(available >= 17 * unit || owner);
    gridBtn->setVisible(available >= 15 * unit);
    listBtn->setVisible(available >= 15 * unit);
    filter->setMaximumWidth(narrow ? 128 : 185);
    zoomLabel->setVisible(!narrow);
    terminalButton->setVisible(!narrow);
    send->setText(available < 15 * unit ? "" : "Send");
    send->setFlat(available < 15 * unit);
    newButton->setToolButtonStyle(narrow ? Qt::ToolButtonIconOnly : Qt::ToolButtonTextBesideIcon);
    if (compact != narrow) {
        compact = narrow;
        if (!currentFolder().isEmpty())
            crumbsForPath();
    }
}

// Tiling the window must not overwrite the user's persistent sidebar choice.
// An explicit request to show Places still wins while the window is narrow.
bool revealPlaces = false;
void adaptPlaces() {
    if (owner)
        return;
    const int unit = qMax(16, fontMetrics().height());
    int required = other ? 44 : pane->isHidden() ? 21 : 32;
    const bool narrow = width() < side->width() + required * unit;
    if (!narrow)
        revealPlaces = false;
    side->setVisible(prefs.value("sidebar/visible", true).toBool() && (!narrow || revealPlaces));
}
void resizeEvent(QResizeEvent *event) override {
    QWidget::resizeEvent(event);
    adaptPlaces();
}
void togglePlaces() {
    auto host = owner ? owner : this;
    const bool show = host->side->isHidden();
    host->revealPlaces = show;
    host->prefs.setValue("sidebar/visible", show);
    host->adaptPlaces();
}
void toggleSplit() {
    auto host = owner ? owner : this;
    if (host->other)
        host->closeSplit();
    else
        host->openSplit(currentFolder(), this);
    host->splitButton->setChecked(host->other);
    if (host->other)
        host->other->splitButton->setChecked(true);
}

// Both sides use the same browser implementation, with independent tab history,
// selection, scanner and command targets. Only the host owns a visible sidebar.
Window *sidebarTarget() {
    return other && otherActive ? other : this;
}
void focusPane(bool right) {
    otherActive = right;
    for (auto pane : {this, other}) {
        bool focused = pane == sidebarTarget();
        pane->navigation->setBackgroundRole(focused ? QPalette::AlternateBase : QPalette::Window);
        pane->navigation->setAutoFillBackground(focused);
    }
    updateCaption();
    highlight();
}
void openSplit(const QString &folder, Window *from) {
    if (other) {
        (from == other ? this : other)->navigate(folder);
        return;
    }
    flushView();
    showInspector(false);
    inspect();
    splitButton->setChecked(true);
    other = new Window(folder, this);
    other->splitButton->setChecked(true);
    other->appMenu->setVisible(!prefs.value("menuBar", false).toBool());
    panels->addWidget(other);
    panels->setStretchFactor(2, 1);
    adaptPlaces();
    const int width = side->isHidden() ? 0 : side->width();
    const int available = panels->width() - width;
    panels->setSizes({width, available / 2, available / 2});
    other->show();
    other->compactHeader();
    other->active()->setFocus();
    focusPane(true);
}
void closeSplit(bool keepRight = false) {
    if (!other)
        return;
    if (other->mutation || other->thinking || (keepRight && (mutation || thinking))) {
        say("Wait for the current operation to finish");
        return;
    }
    if (!keepRight && other->pages.size() > 1 && prefs.value("confirmClose", false).toBool() &&
        QMessageBox::question(this, "Close split view",
                              QString("Close all %1 tabs in the right pane?").arg(other->pages.size()),
                              QMessageBox::Yes | QMessageBox::Cancel,
                              QMessageBox::Cancel) != QMessageBox::Yes)
        return;
    auto closing = std::exchange(other, nullptr);
    splitButton->setChecked(false);
    otherActive = false;
    navigation->setAutoFillBackground(false);
    navigation->setBackgroundRole(QPalette::Window);
    updateCaption();
    closing->cancel(closing->pdfWorker);
    closing->cancel(closing->scanner);
    closing->cancel(closing->gitStatus);
    closing->stopLocal();
    closing->hide();
    closing->deleteLater();
    if (keepRight) {
        QSignalBlocker guard(tabs);
        tabs->removeTab(0);
        pages.clear();
        for (const auto &page : closing->pages)
            addTab(page.history[page.pos].path);
        pages = closing->pages;
        tabs->setCurrentIndex(closing->tabs->currentIndex());
        activate();
    }
    showInspector(prefs.value("pane", false).toBool());
    inspect();
    active()->setFocus();
    highlight();
}
