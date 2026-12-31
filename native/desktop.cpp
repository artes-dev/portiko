#include <QtWidgets>
#include <optional>
#include <sys/prctl.h>
#include <sys/xattr.h>
#include <csignal>
#include <QtConcurrent>
#include <QtNetwork>
#include <QSvgRenderer>
#include <QtEndian>
#include "style.hpp"
#include "chrome.hpp"
#include "model.hpp"
#include "thumbnails.hpp"
#include "inspector.hpp"
#include "locations.hpp"
#include "devices.hpp"
using Fn = std::function<void()>;
using Reply = std::function<void(QByteArray)>;
static QString home() {
    return QDir::homePath();
}
static QString labelOf(QString path) {
    if (Locations::isUrl(path))
        return Locations::title(path);
    return path == "/" ? path : QFileInfo(path).fileName();
}
static QByteArray json(QJsonObject o) {
    return QJsonDocument(o).toJson(QJsonDocument::Compact);
}
static QJsonArray array(QStringList a) {
    return QJsonArray::fromStringList(a);
}
static QLabel *label(QString text, QString id = "") {
    auto l = new QLabel(text);
    l->setTextFormat(Qt::PlainText);
    l->setObjectName(id);
    return l;
}
static QHBoxLayout *row(QWidget *w = nullptr, int margin = 0) {
    auto h = new QHBoxLayout(w);
    h->setContentsMargins(margin, 0, margin, 0);
    h->setSpacing(6);
    return h;
}
static QVBoxLayout *column(QWidget *w, int m = 0) {
    auto v = new QVBoxLayout(w);
    v->setContentsMargins(m, m, m, m);
    v->setSpacing(5);
    return v;
}
static QPushButton *button(QString symbol, QString text, QString hint, Fn f, QString id = "",
                           QString color = iconInk) {
    auto b = new QPushButton;
    b->setObjectName(id);
    b->setFocusPolicy(Qt::NoFocus);
    if (!symbol.isEmpty()) {
        b->setProperty("bfSymbol", symbol);
        b->setProperty("bfAccent", color == accent);
        b->setIcon(icon(symbol, color));
        b->setIconSize({18, 18});
    }
    if (!text.isEmpty())
        b->setText((symbol.isEmpty() ? "" : "  ") + text.replace("&", "&&"));
    b->setCursor(Qt::PointingHandCursor);
    b->setToolTip(hint.toHtmlEscaped());
    b->setAccessibleName(hint);
    if (f)
        QObject::connect(b, &QPushButton::clicked, b, f);
    return b;
}
#include "extension_dialogs.hpp"
#include "extension_manager.hpp"
#include "trash_dialog.hpp"

struct Location {
    QString path;
    int scroll = 0;
};
struct Tab {
    QVector<Location> history;
    int pos = -1;
};
struct Window : QWidget {
    QSettings prefs;
    QTimer saveView;
    QVariantMap pendingView;
    Files files;
    Filter sorted{files};
    QTableView *list = new QTableView;
    QListView *grid = new QListView;
    GridThumbnails *thumbnails = new GridThumbnails(grid, sorted);
    QWidget *zoomBar = new QWidget;
    QPushButton *zoomIn, *zoomOut, *zoomLabel;
    int wheelDelta = 0;
    QStackedWidget *views = new QStackedWidget;
    QTabBar *tabs = new QTabBar;
    QVector<Tab> pages;
    QString path, remote, search, branchName, undoFolder;
    bool connecting = false;
    QByteArray undo;
    QLineEdit *location = new QLineEdit, *filter = new QLineEdit, *prompt = new QLineEdit;
    QStackedWidget *address = new QStackedWidget;
    QWidget *crumbs = new QWidget;
    QVector<QPushButton *> crumbButtons;
    QFrame *pane = new QFrame;
    QFrame *answerBox = new QFrame;
    QLabel *answerText = label("");
    QLabel *info = label("", "statusText"), *notice = label("", "small"), *pic = nullptr,
           *details = nullptr;
    DocumentView *preview = nullptr;
    QPushButton *branch, *hiddenBtn, *gridBtn, *listBtn, *back, *forward, *pin, *engine, *peek, *send;
    QVBoxLayout *places;
    QFileSystemWatcher watcher;
    QTimer reload, previewDelay, crumbRefresh;
    QTimer renameDelay;
    QPersistentModelIndex pressedName;
    bool nameWasSelected = false;
    QProcess *scanner = nullptr, *gitStatus = nullptr, *local = nullptr;
    std::optional<QNetworkAccessManager> manager;
    int generation = 0, previewId = 0, requestGeneration = 0;
    bool hidden = false, singleClick = false, mutation = false, thinking = false;
    QStringList selectedAfter;
    QString key, serverSecret, envKey;
    QTimer retire;
    quint16 localPort = 0;
    QString bin = QCoreApplication::applicationFilePath();
    QString pluginPath = QStandardPaths::writableLocation(QStandardPaths::AppConfigLocation) + "/plugins";
    QList<Extension> inspectors = Extension::inspectors(pluginPath, prefs);
    std::optional<QList<Extension>> actionCache;
    QMenuBar *menuBar = nullptr;
    PortikoWordmark *logo = new PortikoWordmark;
    QLabel *sparkle = label("");
    QAction *filterIcon = nullptr, *clearFilter = nullptr;
    Window *owner, *other = nullptr;
    bool otherActive = false, showAllPlaces = false, compact = false;
    QWidget *side = new QWidget, *surface = new QWidget, *top = new QWidget;
    QSplitter *panels = new QSplitter;
    QScrollArea *placeScroll = new QScrollArea;
    QWidget *identity = new QWidget, *windowButtons = new QWidget;
    QPushButton *maximize = nullptr, *newButton, *terminalButton, *upButton, *refreshButton;
    QLabel *filterKey = keycap("Ctrl+F", filter), *askKey = keycap("Ctrl+K", prompt),
           *providerDot = label("");
    SystemTheme *systemTheme = nullptr;
    bool appliedLight = lightTheme;
    Window(QString start, Window *host = nullptr) : QWidget(host), owner(host) {
        if (!owner) {
            setWindowFlag(Qt::FramelessWindowHint);
            systemTheme = new SystemTheme(
                [this] {
                    if (prefs.value("theme").toString() == "system") {
                        applyTheme(systemTheme->light());
                        if (other)
                            other->applyTheme(lightTheme);
                    }
                },
                this);
        }
        envKey = owner ? owner->envKey : qEnvironmentVariable("BLOODFILE_API_KEY");
        if (owner)
            key = owner->key;
        else
            qunsetenv("BLOODFILE_API_KEY");
        saveView.setSingleShot(true);
        connect(&saveView, &QTimer::timeout, this, &Window::flushView);
        retire.setSingleShot(true);
        connect(&retire, &QTimer::timeout, this, [this] {
            if (!thinking)
                stopLocal();
        });
        setMinimumSize(owner ? 400 : 870, 540);
        if (!owner)
            resize(1280, 800);
        if (!owner && prefs.contains("geometry"))
            restoreGeometry(prefs.value("geometry").toByteArray());
        auto root = row(this);
        root->setSpacing(0);
        root->addWidget(panels);
        panels->setChildrenCollapsible(false);
        panels->setHandleWidth(1);
        panels->addWidget(side);
        panels->addWidget(surface);
        panels->setStretchFactor(1, 1);
        side->setObjectName("side");
        if (owner)
            side->hide();
        else {
            lockSidebar(prefs.value("sidebar/locked", true).toBool());
            panels->setSizes({prefs.value("sidebar/width", 198).toInt(), width() - 198});
            connect(panels, &QSplitter::splitterMoved, this, [this](int, int index) {
                if (index == 1)
                    prefs.setValue("sidebar/width", side->width());
            });
        }
        auto sideLayout = column(side);
        sideLayout->setSpacing(0);
        identity->setObjectName("identity");
        identity->setFixedHeight(46);
        identity->installEventFilter(this);
        auto brand = row(identity, 18);
        brand->addWidget(logo);
        brand->addStretch();
        sideLayout->addWidget(identity);
        auto nav = column(nullptr, 11);
        nav->setContentsMargins(11, 16, 11, 12);
        sideLayout->addLayout(nav, 1);
        auto scroll = placeScroll;
        scroll->setWidgetResizable(true);
        scroll->setFocusPolicy(Qt::NoFocus);
        scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        auto inner = new QWidget;
        places = column(inner);
        places->setSpacing(4);
        scroll->setWidget(inner);
        if (!owner) {
            scroll->viewport()->installEventFilter(this);
            inner->setContextMenuPolicy(Qt::CustomContextMenu);
            connect(inner, &QWidget::customContextMenuRequested, this,
                    [this, inner](QPoint pos) { sidebarMenu(inner->mapToGlobal(pos), {}); });
            side->setContextMenuPolicy(Qt::CustomContextMenu);
            connect(side, &QWidget::customContextMenuRequested, this,
                    [this](QPoint pos) { sidebarMenu(side->mapToGlobal(pos), {}); });
        }
        nav->addWidget(scroll, 1);
        nav->addWidget(button(
            "plugin", "Extensions", "Manage extensions  Ctrl+Shift+E",
            [this] { sidebarTarget()->plugins(); }, "sideBtn"));
        nav->addWidget(
            button("settings", "Settings", "Configure Portiko  Ctrl+,", [this] { settings(); }, "sideBtn"));
        auto layout = column(surface);
        layout->setSpacing(0);
        top->setFixedHeight(46);
        top->setObjectName("top");
        top->installEventFilter(this);
        layout->addWidget(top);
        showMenuBar(prefs.value("menuBar", false).toBool());
        auto strip = row(top);
        strip->setContentsMargins(4, 0, 0, 0);
        strip->setSpacing(3);
        tabs->setTabsClosable(true);
        tabs->setExpanding(false);
        tabs->setDrawBase(false);
        tabs->setIconSize({19, 19});
        tabs->setElideMode(Qt::ElideMiddle);
        tabs->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Fixed);
        strip->addWidget(tabs);
        strip->addWidget(button("plus", "", "New tab  Ctrl+T", [this] { addTab(currentFolder()); }));
        strip->addStretch();
        strip->addWidget(terminalButton =
                             button("terminal", "", "Terminal here  F4", [this] { terminal(); }));
        strip->addWidget(hiddenBtn = button("eye", "", "Hidden files  Ctrl+H", [this] { toggleHidden(); }));
        hiddenBtn->setCheckable(true);
        strip->addWidget(peek = button("panel", "", "Inspector  F11", [this] { togglePane(); }));
        peek->setCheckable(true);
        auto more = button("more", "", "Actions and shortcuts  Ctrl+Shift+P", {});
        connect(more, &QPushButton::clicked, this,
                [this, more] { menu(more->mapToGlobal(QPoint(0, more->height())), true); });
        strip->addWidget(more);
        if (owner)
            strip->addWidget(button("close", "", "Close split view  F3", [this] { owner->closeSplit(); }));
        strip->addWidget(windowButtons);
        setupWindowButtons();
        auto navigation = new QWidget;
        navigation->setObjectName("navigation");
        navigation->setFixedHeight(56);
        layout->addWidget(navigation);
        auto tools = row(navigation, 13);
        tools->setSpacing(4);
        tools->addWidget(back = button("back", "", "Back  Alt+Left", [this] { travel(-1); }));
        tools->addWidget(forward = button("next", "", "Forward  Alt+Right", [this] { travel(1); }));
        tools->addWidget(upButton = button("up", "", "Parent folder  Alt+Up", [this] { up(); }));
        tools->addWidget(refreshButton = button("refresh", "", "Refresh  F5", [this] { load(true); }));
        address->addWidget(crumbs);
        address->addWidget(location);
        address->setFixedHeight(34);
        address->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
        crumbRefresh.setSingleShot(true);
        crumbRefresh.setInterval(60);
        connect(&crumbRefresh, &QTimer::timeout, this, [this] { crumbsForPath(); });
        crumbs->setObjectName("crumbs");
        crumbs->installEventFilter(this);
        row(crumbs, 6)->setSpacing(1);
        tools->addWidget(address, 5);
        tools->addWidget(pin = button("star", "", "Pin this folder", [this] { favorite(); }));
        pin->setCheckable(true);
        filter->setFixedHeight(34);
        filter->setMaximumWidth(216);
        filter->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
        filter->setPlaceholderText("Filter");
        filterIcon = filter->addAction(icon("search", muted), QLineEdit::LeadingPosition);
        clearFilter = filter->addAction(icon("close", muted), QLineEdit::TrailingPosition);
        clearFilter->setText("Clear filter");
        clearFilter->setVisible(false);
        connect(clearFilter, &QAction::triggered, filter, &QLineEdit::clear);
        filter->setToolTip("Filter this view · Enter searches subfolders · Esc clears");
        filter->installEventFilter(this);
        tools->addWidget(filter, 3);
        tools->addSpacing(6);
        tools->addWidget(listBtn = button("list", "", "Details  Ctrl+1", [this] { view(false); }));
        tools->addWidget(gridBtn = button("grid", "", "Grid  Ctrl+2", [this] { view(true); }));
        gridBtn->setCheckable(true);
        listBtn->setCheckable(true);
        tools->addSpacing(5);
        tools->addWidget(
            newButton =
                button("plus", "New", "New file or folder", [this] { newMenu(); }, "primary", primaryInk));
        auto chevron = label("");
        chevron->setObjectName("newChevron");
        chevron->setAttribute(Qt::WA_TransparentForMouseEvents);
        chevron->setPixmap(icon("down", primaryInk).pixmap(16, 16));
        chevron->setParent(newButton);
        chevron->setStyleSheet("padding:0;border:0;background:transparent;");
        chevron->setGeometry(84, 8, 16, 16);
        newButton->setStyleSheet("padding:5px 27px 5px 8px;");
        newButton->setFixedSize(110, 34);
        for (auto *b : {back, forward, upButton, refreshButton, pin, terminalButton, hiddenBtn, peek, more,
                        listBtn, gridBtn}) {
            b->setFixedSize(34, 34);
            b->setIconSize({20, 20});
        }
        auto split = new QSplitter;
        split->setHandleWidth(1);
        split->setChildrenCollapsible(false);
        layout->addWidget(split, 1);
        split->addWidget(views);
        views->addWidget(list);
        views->addWidget(grid);
        list->setModel(&sorted);
        grid->setModel(&sorted);
        grid->setSelectionModel(list->selectionModel());
        list->verticalHeader()->hide();
        list->setShowGrid(false);
        list->setItemDelegate(new FileRow(list));
        list->setWordWrap(false);
        list->setIconSize({21, 21});
        list->setHorizontalHeader(new FileHeader(list));
        auto h = list->horizontalHeader();
        h->setFixedHeight(35);
        h->setSectionResizeMode(0, QHeaderView::Stretch);
        h->setMinimumSectionSize(42);
        h->resizeSection(1, 62);
        h->resizeSection(2, 91);
        h->resizeSection(3, 109);
        h->resizeSection(4, 179);
        list->setSortingEnabled(true);
        h->resizeSection(5, 184);
        connect(h, &QHeaderView::sortIndicatorChanged, this, [this](int col, Qt::SortOrder order) {
            if (!path.isEmpty()) {
                rememberView("sortColumn", col);
                rememberView("descending", order == Qt::DescendingOrder);
            }
        });
        grid->setViewMode(QListView::IconMode);
        grid->setResizeMode(QListView::Adjust);
        grid->setMovement(QListView::Static);
        grid->setUniformItemSizes(true);
        grid->setWordWrap(false);
        setupGrid();
        setupRename();
        for (auto *v : {(QAbstractItemView *)list, (QAbstractItemView *)grid}) {
            v->setSelectionMode(QAbstractItemView::ExtendedSelection);
            v->setSelectionBehavior(QAbstractItemView::SelectRows);
            v->setEditTriggers(QAbstractItemView::NoEditTriggers);
            v->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
            v->setMouseTracking(true);
            v->setContextMenuPolicy(Qt::CustomContextMenu);
            v->setDragEnabled(true);
            v->setDragDropMode(QAbstractItemView::DragDrop);
            v->setDefaultDropAction(Qt::CopyAction);
            v->viewport()->setAcceptDrops(true);
            v->viewport()->installEventFilter(this);
            connect(v, &QWidget::customContextMenuRequested, this, [this, v](QPoint pt) {
                const auto idx = v->indexAt(pt);
                if (!idx.isValid())
                    v->clearSelection();
                else if (!v->selectionModel()->isSelected(idx))
                    v->selectionModel()->setCurrentIndex(idx, QItemSelectionModel::ClearAndSelect |
                                                                  QItemSelectionModel::Rows);
                menu(v->viewport()->mapToGlobal(pt));
            });
            connect(v, &QAbstractItemView::doubleClicked, this, [this](auto idx) {
                if (!singleClick || pressedName == idx)
                    open(idx);
            });
            connect(v, &QAbstractItemView::clicked, this, [this](auto idx) {
                if (pressedName == idx) {
                    if (nameWasSelected)
                        renameDelay.start(QApplication::doubleClickInterval());
                } else if (singleClick && QApplication::keyboardModifiers() == Qt::NoModifier)
                    open(idx);
            });
            v->installEventFilter(this);
        }
        split->addWidget(pane);
        pane->setObjectName("preview");
        pane->setMinimumWidth(252);
        split->setSizes({740, 329});
        split->setStretchFactor(0, 1);
        split->setStretchFactor(1, 0);
        auto footerBar = new QWidget;
        footerBar->setObjectName("footer");
        auto footer = column(footerBar);
        footer->setContentsMargins(14, 11, 14, 6);
        footer->setSpacing(8);
        layout->addWidget(footerBar);
        footer->addWidget(answerBox);
        answerBox->setObjectName("answer");
        answerBox->hide();
        auto response = row(answerBox);
        response->setContentsMargins(14, 7, 8, 7);
        answerText->setWordWrap(true);
        answerText->setTextInteractionFlags(Qt::TextSelectableByMouse | Qt::TextSelectableByKeyboard);
        answerText->setAccessibleName("Assistant reply");
        response->addWidget(answerText, 1);
        auto copyAnswer = button("copy", "", "Copy reply", [this] {
            QApplication::clipboard()->setText(answerText->text());
            say("Reply copied");
        });
        auto dismiss = button("close", "", "Dismiss reply  Esc", [this] { answerBox->hide(); });
        for (auto control : {copyAnswer, dismiss}) {
            control->setFocusPolicy(Qt::TabFocus);
            response->addWidget(control);
        }
        auto ask = new QFrame;
        ask->setObjectName("ask");
        ask->setFixedHeight(45);
        footer->addWidget(ask);
        auto line = row(ask);
        line->setContentsMargins(11, 0, 5, 0);
        sparkle->setPixmap(icon("spark", accent).pixmap(23, 23));
        line->addWidget(sparkle);
        prompt->setPlaceholderText("Ask about files or describe a batch edit…");
        prompt->setMaxLength(2048);
        prompt->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
        line->addWidget(prompt, 1);
        prompt->installEventFilter(this);
        line->addWidget(providerDot);
        providerDot->setFixedSize(9, 9);
        line->addWidget(engine =
                            button("down", modeLabel(), "Assistant provider", [this] { settings(true); }));
        engine->setLayoutDirection(Qt::RightToLeft);
        updateProvider();
        line->addSpacing(5);
        line->addWidget(
            send = button(
                "arrow", "", "Ask or preview  Enter", [this] { askFiles(); }, "primary", primaryInk));
        send->setFixedSize(46, 33);
        footer->addWidget(divider());
        auto statusBar = new QWidget;
        statusBar->setObjectName("status");
        auto status = row(statusBar, 4);
        footer->addWidget(statusBar);
        status->addWidget(info);
        info->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Preferred);
        info->setMinimumWidth(35);
        status->addWidget(branch = button("git", "", "Git", [this] { gitMenu(); }, "branch", accent));
        branch->setMinimumWidth(55);
        branch->hide();
        notice->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
        notice->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
        status->addWidget(notice, 1);
        status->addWidget(zoomBar);
        auto f4 = keycap("F4");
        f4->setObjectName("terminalKey");
        status->addWidget(f4);
        auto terminalHint = button("", "Terminal", "Terminal here  F4", [this] { terminal(); });
        terminalHint->setObjectName("terminalHint");
        terminalHint->setStyleSheet("padding:3px 1px; font-size:13px;");
        status->addWidget(terminalHint);
        connect(filter, &QLineEdit::textChanged, this, [this] { positionKeycaps(); });
        connect(prompt, &QLineEdit::textChanged, this, [this] { positionKeycaps(); });
        connect(location, &QLineEdit::returnPressed, this, [this] { navigate(location->text()); });
        connect(location, &QLineEdit::editingFinished, this, [this] {
            location->setText(currentFolder());
            address->setCurrentIndex(prefs.value("editablePath", false).toBool());
        });
        connect(prompt, &QLineEdit::returnPressed, this, [this] { askFiles(); });
        connect(filter, &QLineEdit::textChanged, this, [this](QString v) {
            if (!search.isEmpty()) {
                search.clear();
                load();
            }
            refilter(v);
        });
        connect(filter, &QLineEdit::returnPressed, this, [this] {
            if (!filter->text().trimmed().isEmpty()) {
                search = filter->text();
                sorted.filter("", hidden);
                load();
            }
        });
        connect(tabs, &QTabBar::currentChanged, this, [this](int n) {
            if (n >= 0 && n < pages.size())
                activate();
        });
        connect(tabs, &QTabBar::tabCloseRequested, this, &Window::closeTab);
        reload.setSingleShot(true);
        reload.setInterval(160);
        connect(qApp, &QGuiApplication::applicationStateChanged, this, [this](Qt::ApplicationState state) {
            if (state == Qt::ApplicationActive && !path.isEmpty() && !gitStatus && !mutation)
                refreshGit();
        });
        connect(&watcher, &QFileSystemWatcher::directoryChanged, this, [this] { reload.start(); });
        connect(&reload, &QTimer::timeout, this, [this] {
            if (!mutation)
                load(true);
        });
        previewDelay.setSingleShot(true);
        previewDelay.setInterval(80);
        connect(&previewDelay, &QTimer::timeout, this, [this] { inspect(); });
        connect(list->selectionModel(), &QItemSelectionModel::selectionChanged, this, [this] {
            ++previewId;
            counts();
            previewDelay.start();
        });
        views->installEventFilter(this);
        surface->installEventFilter(this);
        shortcuts();
        if (!owner) {
            connect(new QShortcut(QKeySequence("F3"), this), &QShortcut::activated, this, [this] {
                if (other)
                    closeSplit();
                else
                    openSplit(currentFolder(), this);
            });
            connect(qApp, &QApplication::focusChanged, this, [this](QWidget *, QWidget *now) {
                if (!other || !now)
                    return;
                if (other->surface->isAncestorOf(now))
                    focusPane(true);
                else if (surface->isAncestorOf(now))
                    focusPane(false);
            });
        }
        applyPreferences();
        sidebar();
        startSession(start);
        if (!owner)
            QTimer::singleShot(300, this, [this] { watchDrives(); });
        if (!owner)
            ResizeEdge::install(this);
    }
    void applyTheme(bool light) {
        if (light == lightTheme && appliedLight == light)
            return;
        appliedLight = light;
        if (!owner && lightTheme != light)
            setApplicationTheme(light);
        // Existing raster icons and rich text are independent of the Qt palette.
        for (auto button : findChildren<QPushButton *>()) {
            const auto symbol = button->property("bfSymbol").toString();
            if (!symbol.isEmpty()) {
                auto color = button->property("bfAccent").toBool() ? accent : iconInk;
                button->setIcon(icon(symbol, (button == send || button == newButton) ? primaryInk : color));
            }
        }
        for (int i = 0; i < tabs->count(); ++i)
            tabs->setTabIcon(i, icon("folder", i == tabs->currentIndex() ? accent : iconInk));
        filterIcon->setIcon(icon("search", muted));
        clearFilter->setIcon(icon("close", muted));
        logo->setTheme(light);
        sparkle->setPixmap(icon("spark", accent).pixmap(23, 23));
        newButton->findChild<QLabel *>("newChevron")->setPixmap(icon("down", primaryInk).pixmap(16, 16));
        updateProvider();
        if (preview)
            preview->setTheme(light);
        const auto ids = list->selectionModel()->selectedRows();
        if (!pane->isHidden() && ids.size() == 1)
            pic->setPixmap(files.rows.at(sorted.mapToSource(ids.first()).row()).symbol().pixmap(22, 22));
        active()->viewport()->update();
    }
#include "titlebar.hpp"
#include "grid.hpp"
#include "inspection.hpp"
#include "browser.hpp"
#include "sidebar.hpp"
#include "split.hpp"
#include "commands.hpp"
#include "extension_actions.hpp"
#include "menu_bar.hpp"
#include "assistant.hpp"
#include "preferences.hpp"
};
extern "C" __attribute__((visibility("default"))) int bf_run(const char *folder) {
    int argc = 1;
    char name[] = "bloodfile";
    char *argv[] = {name, nullptr};
    QApplication::setStyle(new PortikoStyle);
    QApplication app(argc, argv);
    // Preserve the KDE application ID, QSettings and installed extension paths.
    app.setApplicationName("Bloodfile");
    app.setApplicationDisplayName("Portiko");
    app.setWindowIcon(QIcon(":/portiko/portiko.svg"));
    app.setOrganizationName("Bloodfile");
    app.setDesktopFileName("bloodfile");
    setApplicationTheme(QSettings().value("theme").toString() == "light");
    QString start = QString::fromUtf8(folder);
    if (!start.isEmpty() && !Locations::isUrl(start))
        start = QFileInfo(start).absoluteFilePath();
    Window window(start);
    window.show();
    if (window.scanner)
        window.scanner->waitForFinished(0);
    return app.exec();
}
