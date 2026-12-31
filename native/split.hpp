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
    const bool narrow = available < 715;
    const bool tiny = available < 560;
    upButton->setVisible(!tiny);
    hiddenBtn->setVisible(!tiny);
    positionKeycaps();
    if (compact == narrow)
        return;
    filter->setMaximumWidth(narrow ? 115 : 216);
    zoomLabel->setVisible(!narrow);
    pin->setVisible(!narrow);
    refreshButton->setVisible(!narrow);
    terminalButton->setVisible(!narrow);
    newButton->setText(narrow ? "" : "  New");
    newButton->findChild<QLabel *>("newChevron")->setVisible(!narrow);
    newButton->setFixedWidth(narrow ? 36 : 110);
    newButton->setStyleSheet(narrow ? "padding:5px;" : "padding:5px 27px 5px 8px;");
    for (auto control : windowButtons->findChildren<QPushButton *>())
        control->setFixedWidth(narrow ? 30 : 42);
    surface->findChild<QWidget *>("terminalKey")->setVisible(!narrow);
    surface->findChild<QWidget *>("terminalHint")->setVisible(!narrow);
    compact = narrow;
    if (!path.isEmpty())
        crumbsForPath();
}

// Both sides use the same browser implementation, with independent tab history,
// selection, scanner and command targets. Only the host owns a visible sidebar.
Window *sidebarTarget() {
    return other && otherActive ? other : this;
}
void markPane(bool focused) {
    if (top->property("focusedPane").toBool() == focused)
        return;
    top->setProperty("focusedPane", focused);
    top->style()->unpolish(top);
    top->style()->polish(top);
    top->update();
}
void focusPane(bool right) {
    otherActive = right;
    markPane(!right);
    other->markPane(right);
    highlight();
}
void openSplit(const QString &folder, Window *from) {
    if (other) {
        (from == other ? this : other)->navigate(folder);
        return;
    }
    const int width = side->width();
    pane->hide();
    peek->setChecked(false);
    inspect();
    windowButtons->hide();
    other = new Window(folder, this);
    panels->addWidget(other);
    panels->setStretchFactor(2, 1);
    const int available = panels->width() - width;
    panels->setSizes({width, available / 2, available / 2});
    other->show();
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
    windowButtons->show();
    otherActive = false;
    markPane(false);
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
    pane->setVisible(prefs.value("pane", false).toBool());
    peek->setChecked(!pane->isHidden());
    inspect();
    active()->setFocus();
    highlight();
}
