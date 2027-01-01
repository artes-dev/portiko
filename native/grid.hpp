// Swap only the painting surface. The same view, selection model, delegate,
// drag and drop handlers and keyboard actions remain in use.
void gridSurface(bool icons) {
    const bool accelerated = icons && Acceleration::graphics();
    if (bool(qobject_cast<QOpenGLWidget *>(grid->viewport())) == accelerated)
        return;
    clearDropTarget();
    QWidget *surface;
    if (accelerated) {
        auto gl = new QOpenGLWidget;
        gl->setUpdateBehavior(QOpenGLWidget::PartialUpdate);
        surface = gl;
    } else {
        surface = new QWidget;
    }
    grid->setViewport(surface);
    surface->setMouseTracking(true);
    surface->setAcceptDrops(true);
    surface->installEventFilter(this);
}

// Window methods shared by the toolbar, shortcuts and preference dialog.
void configureGridSize(int size) {
    if (!gridSizes.contains(size))
        size = defaultGridSize;
    if (size < grid->iconSize().width())
        thumbnails->reset();
    grid->setIconSize({size, size});
    grid->setGridSize({qMax(116, size + 36), size + qMax(46, grid->fontMetrics().height() + 21)});
    zoomLabel->setText(QString::number(size) + " px");
    zoomOut->setEnabled(size > gridSizes.first());
    zoomIn->setEnabled(size < gridSizes.last());
}

void setGridSize(int size) {
    if (size == grid->iconSize().width())
        return;
    auto focus = grid->currentIndex();
    if (!focus.isValid() || !grid->visualRect(focus).intersects(grid->viewport()->rect()))
        focus = grid->indexAt(grid->viewport()->rect().center());
    configureGridSize(size);
    prefs.setValue("iconSize", grid->iconSize().width());
    if (focus.isValid())
        grid->scrollTo(focus, QAbstractItemView::EnsureVisible);
}

void zoomGrid(int steps) {
    auto index = gridSizes.indexOf(grid->iconSize().width());
    setGridSize(gridSizes.at(qBound<qsizetype>(0, index + steps, gridSizes.size() - 1)));
}

void gridSizeMenu() {
    QMenu menu(this);
    for (int size : gridSizes) {
        auto action =
            menu.addAction(QString::number(size) + " px", this, [this, size] { setGridSize(size); });
        action->setCheckable(true);
        action->setChecked(grid->iconSize().width() == size);
    }
    menu.addSeparator();
    auto toggle = menu.addAction("Show image thumbnails");
    toggle->setCheckable(true);
    toggle->setChecked(thumbnails->enabled);
    connect(toggle, &QAction::toggled, this, [this](bool enabled) {
        prefs.setValue("gridThumbnails", enabled);
        thumbnails->setEnabled(enabled);
    });
    menu.exec(zoomLabel->mapToGlobal(QPoint(0, zoomLabel->height())));
}

void setupGrid() {
    grid->setItemDelegate(new GridDelegate(*thumbnails));
    auto controls = row(zoomBar);
    controls->setSpacing(0);
    controls->addWidget(zoomOut =
                            button("minus", "", "Smaller thumbnails  Ctrl+−", [this] { zoomGrid(-1); }));
    controls->addWidget(zoomLabel =
                            button("down", "", "Thumbnail size and previews", [this] { gridSizeMenu(); }));
    controls->addWidget(zoomIn = button("plus", "", "Larger thumbnails  Ctrl++", [this] { zoomGrid(1); }));
    zoomLabel->setLayoutDirection(Qt::RightToLeft);
    zoomLabel->setMinimumWidth(zoomLabel->fontMetrics().horizontalAdvance("256 px") + 38);
    zoomLabel->setObjectName("gridSize");
    zoomBar->setObjectName("zoomBar");
}
