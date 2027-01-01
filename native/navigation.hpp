// This is client content only. The window manager owns the frame, caption,
// system menu, borders and window actions, including in split view.
void setupNavigation(QVBoxLayout *layout) {
    navigation->setObjectName("navigation");
    navigation->setMovable(false);
    navigation->setFloatable(false);
    layout->addWidget(navigation);
    auto controls = new QWidget;
    controls->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
    navigation->addWidget(controls);
    auto tools = row(controls, 4);
    tools->setSpacing(4);
    tools->addWidget(back = tool("back", "Back", "Alt+Left", [this] { travel(-1); }));
    tools->addWidget(forward = tool("next", "Forward", "Alt+Right", [this] { travel(1); }));
    tools->addWidget(upButton = tool("up", "Up", "Alt+Up", [this] { up(); }));
    tools->addWidget(refreshButton = tool("refresh", "Reload", "F5", [this] { load(true); }));

    location->setAccessibleName("Location");
    address->addWidget(crumbs);
    address->addWidget(location);
    address->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
    crumbRefresh.setSingleShot(true);
    crumbRefresh.setInterval(60);
    connect(&crumbRefresh, &QTimer::timeout, this, [this] { crumbsForPath(); });
    crumbs->setObjectName("crumbs");
    crumbs->setFrameShape(QFrame::StyledPanel);
    crumbs->setBackgroundRole(QPalette::Base);
    crumbs->setAutoFillBackground(true);
    crumbs->setToolTip("Edit Location (Ctrl+L)");
    crumbs->installEventFilter(this);
    row(crumbs, 2)->setSpacing(0);
    tools->addWidget(address, 5);
    tools->addWidget(pin = tool("star", "Pin Folder to Places", "Ctrl+D", [this] { favorite(); }));
    pin->setCheckable(true);
    filter->setMaximumWidth(185);
    filter->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
    filter->setAccessibleName("Filter Files");
    filter->setPlaceholderText("Filter…");
    filterIcon = filter->addAction(icon("search"), QLineEdit::LeadingPosition);
    clearFilter = filter->addAction(icon("close"), QLineEdit::TrailingPosition);
    clearFilter->setText("Clear Filter");
    clearFilter->setVisible(false);
    connect(clearFilter, &QAction::triggered, filter, &QLineEdit::clear);
    // KDE resolves the clear icon lazily. Give Qt a chance to put it in
    // the theme cache between focusing the filter and typing the first key.
    connect(qApp, &QApplication::focusChanged, filter, [this](QWidget *, QWidget *now) {
        if (now != filter)
            return;
        QTimer::singleShot(0, filter, [this] {
            if (!filter->hasFocus() || !filter->text().isEmpty())
                return;
            const int edge = filter->style()->pixelMetric(QStyle::PM_SmallIconSize, nullptr, filter);
            clearFilter->icon().pixmap(QSize(edge, edge), filter->devicePixelRatioF());
        });
    });
    filter->setToolTip("Filter files (Ctrl+F)\nPress Enter to search subfolders or Esc to clear.");
    tools->addWidget(filter, 3);
    tools->addWidget(listBtn = tool("list", "Details", "Ctrl+1", [this] { view(false); }));
    tools->addWidget(gridBtn = tool("grid", "Grid", "Ctrl+2", [this] { view(true); }));
    tools->addWidget(hiddenBtn = tool("eye", "Show Hidden Files", "Ctrl+H", [this] { toggleHidden(); }));
    tools->addWidget(peek = tool("panel", "Show Inspector", "F11", [this] { togglePane(); }));
    tools->addWidget(splitButton = tool("split", "Split View", "F3", [this] { toggleSplit(); }));
    for (auto b : {listBtn, gridBtn, hiddenBtn, peek, splitButton})
        b->setCheckable(true);
    tools->addWidget(newButton = tool("plus", "New", ""));
    newButton->setToolTip("Create a File or Folder");
    newButton->setPopupMode(QToolButton::InstantPopup);
    newButton->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    auto create = new QMenu(newButton);
    newButton->setMenu(create);
    connect(create, &QMenu::aboutToShow, this, [this, create] {
        resetMenu(*create);
        fillNewMenu(*create, extensionContext());
    });
    tools->addWidget(appMenu = tool("menu", "Main Menu", "Ctrl+Shift+P"));
    appMenu->setPopupMode(QToolButton::InstantPopup);
    auto menu = new QMenu(appMenu);
    appMenu->setMenu(menu);
    connect(menu, &QMenu::aboutToShow, this, [this, menu] {
        resetMenu(*menu);
        populateMainMenu(*menu);
    });
    layout->addWidget(tabStrip);
    auto strip = row(tabStrip);
    tabs->setTabsClosable(true);
    tabs->setExpanding(false);
    tabs->setDocumentMode(true);
    tabs->setUsesScrollButtons(true);
    tabs->setElideMode(Qt::ElideMiddle);
    tabs->setIconSize({16, 16});
    tabs->setAccessibleName("Folders");
    strip->addWidget(tabs, 1);
    strip->addWidget(tool("plus", "New Tab", "Ctrl+T", [this] { addTab(currentFolder()); }));
    tabStrip->hide();
}

void changeEvent(QEvent *event) override {
    QWidget::changeEvent(event);
    if (event->type() == QEvent::FontChange && navigation->parentWidget()) {
        updateRowHeight();
        adaptPlaces();
        resizePlaces();
        configureGridSize(grid->iconSize().width());
    }
    if (systemTheme && event->type() == QEvent::PaletteChange && qApp->palette() != appliedPalette)
        systemTheme->debounce.start();
}

QPalette appliedPalette;
void applyTheme() {
    if (!owner) {
        const auto mode = prefs.value("theme", "system").toString();
        setApplicationTheme(mode);
        if (mode == "system") {
            auto p = systemTheme->palette();
            if (p != qApp->palette())
                qApp->setPalette(p);
            syncColors(p);
        }
    }
    if (appliedPalette == qApp->palette() && !path.isEmpty())
        return;
    appliedPalette = qApp->palette();
    for (auto b : surface->findChildren<QAbstractButton *>() + side->findChildren<QAbstractButton *>()) {
        const auto symbol = b->property("bfSymbol").toString();
        if (!symbol.isEmpty())
            b->setIcon(icon(symbol, b->property("bfAccent").toBool() ? accent : iconInk));
    }
    zoomOut->setIcon(QIcon::fromTheme("zoom-out", icon("minus")));
    zoomIn->setIcon(QIcon::fromTheme("zoom-in", icon("plus")));
    filterIcon->setIcon(icon("search"));
    clearFilter->setIcon(icon("close"));
    if (preview) {
        preview->setTheme(lightTheme);
        auto index = inspectedIndex();
        if (index.isValid())
            pic->setPixmap(files.rows.at(sorted.mapToSource(index).row()).symbol().pixmap(22, 22));
    }
    active()->viewport()->update();
    if (other)
        other->applyTheme();
}
