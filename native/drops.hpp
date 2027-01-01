// Window methods. Only a drag from one of our own writable panes can move
// files. A foreign URL list (including a clipboard cut marker) is copy-only.
Window *dragSource(QObject *source) {
    auto host = owner ? owner : this;
    for (auto pane : {host, host->other})
        if (pane && (source == pane->list || source == pane->grid))
            return pane;
    return nullptr;
}

void clearDropTarget() {
    if (dropTarget)
        dropTarget->hide();
}

void highlightDrop(QAbstractItemView *view, const QModelIndex &idx) {
    auto viewport = view->viewport();
    if (!dropTarget)
        dropTarget = new QRubberBand(QRubberBand::Rectangle, viewport);
    else if (dropTarget->parentWidget() != viewport)
        dropTarget->setParent(viewport);
    auto rect = idx.isValid() ? view->visualRect(idx) : viewport->rect();
    if (view == list) {
        rect.setLeft(0);
        rect.setRight(viewport->width() - 1);
    }
    dropTarget->setGeometry(rect);
    dropTarget->show();
}

void dropMenu(QPoint pos, const QStringList &names, const QString &dest) {
    auto menu = new QMenu(this);
    connect(menu, &QMenu::aboutToHide, menu, &QObject::deleteLater);
    // Choosing Move Here explicitly confirms this drop.
    menu->addAction(QIcon::fromTheme("go-jump"), "&Move Here", this,
                    [=, this] { perform("move", names, {}, dest); });
    menu->addAction(QIcon::fromTheme("edit-copy"), "&Copy Here", this,
                    [=, this] { perform("copy", names, {}, dest); });
    menu->addSeparator();
    menu->addAction(QIcon::fromTheme("dialog-cancel"), "Cancel");
    menu->popup(pos);
}

// Only resolve symlinks on release. Pointer motion must not issue filesystem
// requests, especially when the target is on a network mount.
QString dropFolder(const QModelIndex &idx) const {
    if (!idx.isValid())
        return path;
    const auto &entry = files.rows.at(sorted.mapToSource(idx).row());
    const auto dest = QDir(path).filePath(entry.name.toString());
    if (entry.kind == 1)
        return dest;
    QFileInfo link(dest);
    return link.isDir() ? link.canonicalFilePath() : QString{};
}

void fileDrop(QDropEvent *event) {
    const bool dropping = event->type() == QEvent::Drop;
    event->ignore();
    if (dropping)
        clearDropTarget();
    if (mutation || readOnlyLocation() || !event->mimeData()->hasUrls() ||
        !(event->possibleActions() & Qt::CopyAction)) {
        clearDropTarget();
        return;
    }
    // Enter may be over the dragged item itself. Accept the format here so
    // subsequent motion can reach a different row or grid cell.
    if (event->type() == QEvent::DragEnter) {
        renameDelay.stop();
        event->setDropAction(Qt::CopyAction);
        event->accept();
        return;
    }

    auto view = active();
    const auto source = dragSource(event->source());
    const auto pos = event->position().toPoint();
    const auto idx = view->indexAt(pos);
    if (idx.isValid()) {
        const auto &entry = files.rows.at(sorted.mapToSource(idx).row());
        if ((entry.kind != 1 && entry.kind != 2) ||
            (source == this && view->selectionModel()->isRowSelected(idx.row()))) {
            clearDropTarget();
            return;
        }
    } else if (source && source->path == path && source->search.isEmpty()) {
        clearDropTarget();
        return;
    }

    const bool internal =
        source && !source->readOnlyLocation() && (event->possibleActions() & Qt::MoveAction);
    const bool copy = !internal || (event->modifiers() & Qt::ControlModifier);
    const bool move = !copy && (event->modifiers() & Qt::ShiftModifier);
    if (dropping) {
        const auto dest = dropFolder(idx);
        auto names = localFiles(event->mimeData());
        if (dest.isEmpty() || names.isEmpty())
            return;
        for (auto &name : names) {
            if (name.endsWith('/'))
                name.chop(1);
            if (name.isEmpty() || dest == name || dest.startsWith(name + '/') ||
                QFileInfo(name).path() == dest) {
                say("Choose a different destination folder");
                return;
            }
        }
        // Release the native drag before presenting a menu or move confirmation.
        const auto global = view->viewport()->mapToGlobal(pos);
        QTimer::singleShot(0, this, [=, this] {
            if (copy || move)
                transferFiles(names, dest, move);
            else
                dropMenu(global, names, dest);
        });
    } else {
        highlightDrop(view, idx);
    }
    event->setDropAction(move ? Qt::MoveAction : Qt::CopyAction);
    event->accept();
}
