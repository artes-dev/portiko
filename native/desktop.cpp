#include <QtWidgets>
#include <sys/prctl.h>
#include <csignal>
#include <QtConcurrent>
#include <QtNetwork>
#include <QSvgRenderer>
#include <QtEndian>
#include "style.hpp"
#include "model.hpp"
#include "thumbnails.hpp"
#include "inspector.hpp"
using Fn = std::function<void()>;
using Reply = std::function<void(QByteArray)>;
static QString home() {
    return QDir::homePath();
}
static QString labelOf(QString path) {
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
    QString path, search, branchName, undoFolder;
    QByteArray undo;
    QLineEdit *location = new QLineEdit, *filter = new QLineEdit, *prompt = new QLineEdit;
    QStackedWidget *address = new QStackedWidget;
    QWidget *crumbs = new QWidget;
    QFrame *pane = new QFrame;
    QFrame *answerBox = new QFrame;
    QLabel *answerText = label("");
    QLabel *heading = label("", "title"), *info = label("", "small"), *notice = label("", "small"),
           *pic = label(""), *details = label("");
    DocumentView *preview = new DocumentView;
    const QList<InspectorExtension> inspectors = InspectorExtension::bundled();
    QPushButton *branch, *hiddenBtn, *gridBtn, *listBtn, *back, *forward, *pin, *engine, *peek, *send;
    QVBoxLayout *places;
    QFileSystemWatcher watcher;
    QTimer reload, previewDelay;
    QProcess *scanner = nullptr, *gitStatus = nullptr, *local = nullptr;
    QNetworkAccessManager network;
    int generation = 0, previewId = 0, requestGeneration = 0;
    bool hidden = false, singleClick = false, mutation = false, thinking = false;
    QStringList selectedAfter;
    QString key, serverSecret, envKey;
    QTimer retire;
    quint16 localPort = 0;
    QString bin = QCoreApplication::applicationFilePath();
    QString pluginPath = QStandardPaths::writableLocation(QStandardPaths::AppConfigLocation) + "/plugins";
    QLabel *logo = label(""), *sparkle = label("");
    QAction *filterIcon = nullptr;
    Window *owner, *other = nullptr;
    bool otherActive = false, showAllPlaces = false, compact = false;
    QWidget *side = new QWidget, *surface = new QWidget, *top = new QWidget;
    QSplitter *panels = new QSplitter;
    QScrollArea *placeScroll = new QScrollArea;
    Window(QString start, Window *host = nullptr) : QWidget(host), owner(host) {
        envKey = owner ? owner->envKey : qEnvironmentVariable("BLOODFILE_API_KEY");
        if (owner)
            key = owner->key;
        else
            qunsetenv("BLOODFILE_API_KEY");
        retire.setSingleShot(true);
        connect(&retire, &QTimer::timeout, this, [this] {
            if (!thinking)
                stopLocal();
        });
        network.setProxy(QNetworkProxy::NoProxy);
        setMinimumSize(owner ? 400 : 870, 540);
        if (!owner)
            resize(1220, 780);
        setWindowIcon(icon("logo"));
        if (!owner && prefs.contains("geometry"))
            restoreGeometry(prefs.value("geometry").toByteArray());
        auto root = row(this);
        root->setSpacing(0);
        root->addWidget(panels);
        panels->setChildrenCollapsible(false);
        panels->setHandleWidth(3);
        panels->addWidget(side);
        panels->addWidget(surface);
        panels->setStretchFactor(1, 1);
        side->setObjectName("side");
        if (owner)
            side->hide();
        else {
            lockSidebar(prefs.value("sidebar/locked", true).toBool());
            panels->setSizes({prefs.value("sidebar/width", 207).toInt(), width() - 207});
            connect(panels, &QSplitter::splitterMoved, this, [this](int, int index) {
                if (index == 1)
                    prefs.setValue("sidebar/width", side->width());
            });
        }
        auto nav = column(side, 13);
        auto brand = row(nullptr, 8);
        logo->setPixmap(icon("logo").pixmap(30, 30));
        brand->addWidget(logo);
        brand->addSpacing(3);
        brand->addWidget(label("Bloodfile", "brand"));
        brand->addStretch();
        nav->addLayout(brand);
        nav->addSpacing(16);
        auto scroll = placeScroll;
        scroll->setWidgetResizable(true);
        scroll->setFocusPolicy(Qt::NoFocus);
        scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        auto inner = new QWidget;
        places = column(inner);
        places->setSpacing(2);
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
        nav->addWidget(
            button("plugin", "Extensions", "Run or manage plugins", [this] { plugins(); }, "sideBtn"));
        nav->addWidget(button(
            "settings", "Settings", "Configure Bloodfile  Ctrl+,", [this] { settings(); }, "sideBtn"));
        auto layout = column(surface);
        layout->setSpacing(0);
        top->setFixedHeight(54);
        top->setObjectName("top");
        layout->addWidget(top);
        auto strip = row(top, 13);
        tabs->setTabsClosable(true);
        tabs->setExpanding(false);
        tabs->setDrawBase(false);
        tabs->setElideMode(Qt::ElideMiddle);
        strip->addWidget(tabs);
        strip->addWidget(button("plus", "", "New tab  Ctrl+T", [this] { addTab(path); }));
        strip->addStretch();
        strip->addWidget(button("terminal", "", "Terminal here  F4", [this] { terminal(); }));
        strip->addWidget(hiddenBtn = button("eye", "", "Hidden files  Ctrl+H", [this] { toggleHidden(); }));
        hiddenBtn->setCheckable(true);
        strip->addWidget(peek = button("panel", "", "Inspector  F11", [this] { togglePane(); }));
        peek->setCheckable(true);
        strip->addWidget(button("more", "", "Actions and shortcuts  Ctrl+Shift+P",
                                [this] { menu(mapToGlobal(QPoint(width() - 210, 49)), true); }));
        if (owner)
            strip->addWidget(button("close", "", "Close split view  F3", [this] { owner->closeSplit(); }));
        auto tools = row(nullptr, 18);
        tools->setSpacing(3);
        layout->addSpacing(14);
        layout->addLayout(tools);
        tools->addWidget(back = button("back", "", "Back  Alt+Left", [this] { travel(-1); }));
        tools->addWidget(forward = button("next", "", "Forward  Alt+Right", [this] { travel(1); }));
        tools->addWidget(button("up", "", "Parent folder  Alt+Up", [this] { up(); }));
        tools->addWidget(button("refresh", "", "Refresh  F5", [this] { load(true); }));
        tools->addSpacing(6);
        address->addWidget(crumbs);
        address->addWidget(location);
        address->setFixedHeight(39);
        address->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
        crumbs->setObjectName("crumbs");
        crumbs->installEventFilter(this);
        row(crumbs, 6)->setSpacing(0);
        tools->addWidget(address, 1);
        tools->addSpacing(7);
        tools->addWidget(pin = button("star", "", "Pin this folder", [this] { favorite(); }));
        pin->setCheckable(true);
        tools->addSpacing(6);
        filter->setFixedHeight(38);
        filter->setMaximumWidth(238);
        filter->setPlaceholderText("Filter     Ctrl+F");
        filter->setClearButtonEnabled(true);
        filterIcon = filter->addAction(icon("search", muted), QLineEdit::LeadingPosition);
        filter->setToolTip("Filter this view · Enter searches subfolders · Esc clears");
        tools->addWidget(filter);
        auto header = row(nullptr, 22);
        layout->addSpacing(17);
        layout->addLayout(header);
        layout->addSpacing(14);
        heading->setMinimumWidth(55);
        heading->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Preferred);
        header->addWidget(heading);
        header->addSpacing(4);
        header->addWidget(branch = button("git", "", "Git", [this] { gitMenu(); }, "branch", accent));
        branch->setMinimumWidth(60);
        branch->hide();
        header->addStretch();
        header->addWidget(zoomBar);
        header->addWidget(listBtn = button("list", "", "Details  Ctrl+1", [this] { view(false); }));
        header->addWidget(gridBtn = button("grid", "", "Grid  Ctrl+2", [this] { view(true); }));
        gridBtn->setCheckable(true);
        listBtn->setCheckable(true);
        header->addSpacing(6);
        header->addWidget(
            button("plus", "New", "New file or folder", [this] { newMenu(); }, "outline", accent));
        auto split = new QSplitter;
        layout->addWidget(split, 1);
        split->addWidget(views);
        views->addWidget(list);
        views->addWidget(grid);
        list->setModel(&sorted);
        grid->setModel(&sorted);
        grid->setSelectionModel(list->selectionModel());
        list->verticalHeader()->hide();
        list->setShowGrid(false);
        list->setWordWrap(false);
        list->setIconSize({21, 21});
        auto h = list->horizontalHeader();
        h->setFixedHeight(35);
        h->setSectionResizeMode(0, QHeaderView::Stretch);
        h->setMinimumSectionSize(42);
        h->resizeSection(1, 62);
        h->resizeSection(2, 103);
        h->resizeSection(3, 107);
        h->resizeSection(4, 184);
        list->setSortingEnabled(true);
        h->resizeSection(5, 184);
        connect(h, &QHeaderView::sortIndicatorChanged, this, [this](int col, Qt::SortOrder order) {
            prefs.setValue("sortColumn", col);
            prefs.setValue("descending", order == Qt::DescendingOrder);
        });
        grid->setViewMode(QListView::IconMode);
        grid->setResizeMode(QListView::Adjust);
        grid->setMovement(QListView::Static);
        grid->setUniformItemSizes(true);
        grid->setWordWrap(false);
        setupGrid();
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
                if (!singleClick)
                    open(idx);
            });
            connect(v, &QAbstractItemView::clicked, this, [this](auto idx) {
                if (singleClick && QApplication::keyboardModifiers() == Qt::NoModifier)
                    open(idx);
            });
            v->installEventFilter(this);
        }
        split->addWidget(pane);
        pane->setObjectName("preview");
        pane->setMinimumWidth(230);
        auto inspector = column(pane, 14);
        auto caption = row();
        inspector->addLayout(caption);
        caption->addWidget(label("INSPECTOR", "section"));
        caption->addStretch();
        caption->addWidget(button("close", "", "Close", [this] { togglePane(); }));
        inspector->addSpacing(13);
        pic->setAlignment(Qt::AlignCenter);
        inspector->addWidget(pic);
        details->setWordWrap(true);
        details->setTextInteractionFlags(Qt::TextSelectableByMouse);
        inspector->addWidget(details);
        inspector->addSpacing(10);
        inspector->addWidget(preview, 1);
        preview->setTheme(lightTheme);
        preview->wordWrap->setChecked(prefs.value("inspectorWordWrap", true).toBool());
        connect(preview->wordWrap, &QCheckBox::toggled, this,
                [this](bool wrap) { prefs.setValue("inspectorWordWrap", wrap); });
        split->setSizes({810, 290});
        split->setChildrenCollapsible(false);
        auto footer = column(nullptr);
        footer->setContentsMargins(18, 10, 18, 10);
        layout->addLayout(footer);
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
        ask->setFixedHeight(49);
        footer->addWidget(ask);
        auto line = row(ask, 9);
        sparkle->setPixmap(icon("spark", accent).pixmap(23, 23));
        line->addWidget(sparkle);
        prompt->setPlaceholderText("Ask about files or describe a batch edit…    Ctrl+K");
        prompt->setMaxLength(2048);
        line->addWidget(prompt, 1);
        line->addWidget(engine =
                            button("down", modeLabel(), "Assistant provider", [this] { settings(true); }));
        line->addWidget(
            send = button(
                "arrow", "", "Ask or preview  Enter", [this] { askFiles(); }, "primary", primaryInk));
        auto status = row(nullptr, 3);
        footer->addSpacing(3);
        footer->addLayout(status);
        status->addWidget(info);
        status->addStretch();
        notice->setMinimumWidth(18);
        status->addWidget(notice);
        connect(location, &QLineEdit::returnPressed, this, [this] { navigate(location->text()); });
        connect(location, &QLineEdit::editingFinished, this, [this] {
            location->setText(path);
            address->setCurrentIndex(prefs.value("editablePath", false).toBool());
        });
        connect(prompt, &QLineEdit::returnPressed, this, [this] { askFiles(); });
        connect(filter, &QLineEdit::textChanged, this, [this](QString v) {
            if (!search.isEmpty()) {
                search.clear();
                load();
            }
            sorted.setFilterFixedString(v);
            counts();
        });
        connect(filter, &QLineEdit::returnPressed, this, [this] {
            if (!filter->text().trimmed().isEmpty()) {
                search = filter->text();
                sorted.setFilterFixedString("");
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
                    openSplit(path, this);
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
    }
    void applyTheme(bool light) {
        if (light == lightTheme && !owner)
            return;
        if (!owner)
            setApplicationTheme(light);
        // Existing raster icons and rich text are independent of the Qt palette.
        for (auto button : findChildren<QPushButton *>()) {
            const auto symbol = button->property("bfSymbol").toString();
            if (!symbol.isEmpty()) {
                auto color = button->property("bfAccent").toBool() ? accent : iconInk;
                button->setIcon(icon(symbol, button == send ? primaryInk : color));
            }
        }
        for (int i = 0; i < tabs->count(); ++i)
            tabs->setTabIcon(i, icon("folder", accent));
        filterIcon->setIcon(icon("search", muted));
        setWindowIcon(icon("logo"));
        logo->setPixmap(icon("logo").pixmap(30, 30));
        sparkle->setPixmap(icon("spark", accent).pixmap(23, 23));
        preview->setTheme(light);
        const auto ids = list->selectionModel()->selectedRows();
        if (!pane->isHidden() && ids.size() == 1 && pic->pixmap().size() == QSize(68, 68))
            pic->setPixmap(files.rows.at(sorted.mapToSource(ids.first()).row()).symbol().pixmap(68, 68));
        active()->viewport()->update();
    }
#include "grid.hpp"
#include "browser.hpp"
#include "sidebar.hpp"
#include "split.hpp"
#include "commands.hpp"
#include "assistant.hpp"
#include "preferences.hpp"
};
extern "C" __attribute__((visibility("default"))) int bf_run(const char *folder) {
    int argc = 1;
    char name[] = "bloodfile";
    char *argv[] = {name, nullptr};
    QApplication app(argc, argv);
    app.setApplicationName("Bloodfile");
    app.setOrganizationName("Bloodfile");
    app.setDesktopFileName("bloodfile");
    app.setStyle(new BloodfileStyle);
    setApplicationTheme(QSettings().value("theme").toString() == "light");
    Window window(*folder ? QFileInfo(QString::fromUtf8(folder)).absoluteFilePath() : QString());
    window.show();
    return app.exec();
}
