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
    if (id == "title" || id == "section" || id == "previewTitle" || id == "fieldTitle") {
        auto font = l->font();
        font.setBold(true);
        if (id == "title" && font.pointSizeF() > 0)
            font.setPointSizeF(font.pointSizeF() * 1.3);
        l->setFont(font);
    }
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
    b->setFocusPolicy(Qt::TabFocus);
    b->setFlat(text.isEmpty() || id == "sideBtn" || id == "crumb" || id == "where");
    if (id == "sideBtn")
        b->setStyleSheet("QPushButton {text-align: left; padding-left: 6px;}");
    if (!symbol.isEmpty()) {
        b->setProperty("bfSymbol", symbol);
        b->setProperty("bfAccent", color == accent);
        b->setIcon(icon(symbol, color));
        b->setIconSize({18, 18});
    }
    if (!text.isEmpty())
        b->setText(text.replace("&", "&&"));
    b->setToolTip(hint.toHtmlEscaped());
    b->setAccessibleName(hint);
    if (f)
        QObject::connect(b, &QPushButton::clicked, b, f);
    return b;
}
static QToolButton *tool(QString symbol, QString name, QString shortcut, Fn action = {}) {
    auto b = new QToolButton;
    b->setAutoRaise(true);
    b->setText(name);
    b->setAccessibleName(name);
    b->setToolTip(shortcut.isEmpty() ? name : name + " (" + shortcut + ")");
    b->setProperty("bfSymbol", symbol);
    b->setIcon(icon(symbol));
    b->setIconSize(QSize(22, 22));
    b->setFocusPolicy(Qt::TabFocus);
    if (action)
        QObject::connect(b, &QToolButton::clicked, b, action);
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
    QFrame *crumbs = new QFrame;
    QVector<QPushButton *> crumbButtons;
    QFrame *pane = new QFrame;
    QFrame *answerBox = new QFrame;
    QLabel *answerText = label("");
    QLabel *info = label("", "statusText"), *notice = label("", "small"), *pic = nullptr,
           *details = nullptr;
    DocumentView *preview = nullptr;
    QPushButton *branch, *engine, *send;
    QToolButton *hiddenBtn, *gridBtn, *listBtn, *back, *forward, *pin, *peek, *splitButton;
    QToolButton *newButton, *terminalButton, *upButton, *refreshButton, *appMenu;
    QToolBar *navigation = new QToolBar("Navigation");
    QWidget *tabStrip = new QWidget;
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
    QAction *filterIcon = nullptr, *clearFilter = nullptr;
    Window *owner, *other = nullptr;
    bool otherActive = false, showAllPlaces = false, compact = false;
    QWidget *side = new QWidget, *surface = new QWidget;
    QSplitter *panels = new QSplitter;
    QScrollArea *placeScroll = new QScrollArea;
    SystemTheme *systemTheme = nullptr;
    Window(QString start, Window *host = nullptr) : QWidget(host), owner(host) {
        if (!owner) {
            systemTheme = new SystemTheme([this] {
                if (prefs.value("theme", "system").toString() == "system")
                    applyTheme();
            }, this);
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
        setMinimumSize(owner ? 320 : 540, 360);
        if (!owner)
            resize(1280, 800);
        if (!owner && prefs.contains("geometry"))
            restoreGeometry(prefs.value("geometry").toByteArray());
        auto root = row(this);
        root->setSpacing(0);
        root->addWidget(panels);
        panels->setChildrenCollapsible(false);
        panels->addWidget(side);
        panels->addWidget(surface);
        panels->setStretchFactor(1, 1);
        side->setObjectName("side");
        if (owner)
            side->hide();
        else {
            side->setVisible(prefs.value("sidebar/visible", true).toBool());
            lockSidebar(prefs.value("sidebar/locked", true).toBool());
            panels->setSizes({prefs.value("sidebar/width", 198).toInt(), width() - 198});
            connect(panels, &QSplitter::splitterMoved, this, [this](int, int index) {
                if (index == 1)
                    prefs.setValue("sidebar/width", side->width());
            });
        }
        auto sideLayout = column(side);
        sideLayout->setSpacing(0);
        auto nav = column(nullptr);
        nav->setContentsMargins(6, 6, 6, 6);
        sideLayout->addLayout(nav, 1);
        auto scroll = placeScroll;
        scroll->setWidgetResizable(true);
        scroll->setAccessibleName("Places");
        scroll->setFrameShape(QFrame::NoFrame);
        scroll->viewport()->setAutoFillBackground(false);
        scroll->setFocusPolicy(Qt::NoFocus);
        scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        auto inner = new QWidget;
        places = column(inner);
        places->setSpacing(1);
        scroll->setWidget(inner);
        inner->setAutoFillBackground(false);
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
        auto layout = column(surface);
        layout->setSpacing(0);
        setupNavigation(layout);
        if (!owner)
            showMenuBar(prefs.value("menuBar", false).toBool());
        auto split = new QSplitter;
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
        list->setAlternatingRowColors(true);
        list->setTextElideMode(Qt::ElideMiddle);
        list->setAccessibleName("Files in Details View");
        grid->setAccessibleName("Files in Grid View");
        list->setItemDelegate(new FileRow(list));
        list->setWordWrap(false);
        list->setIconSize({22, 22});
        auto h = list->horizontalHeader();
        h->setHighlightSections(false);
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
        pane->setMinimumWidth(230);
        split->setSizes({740, 329});
        split->setStretchFactor(0, 1);
        split->setStretchFactor(1, 0);
        auto footerBar = new QWidget;
        footerBar->setObjectName("footer");
        auto footer = column(footerBar);
        footer->setContentsMargins(6, 6, 6, 2);
        footer->setSpacing(3);
        layout->addWidget(footerBar);
        footer->addWidget(answerBox);
        answerBox->setObjectName("answer");
        answerBox->setFrameShape(QFrame::StyledPanel);
        answerBox->setBackgroundRole(QPalette::Base);
        answerBox->setAutoFillBackground(true);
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
        auto line = row();
        footer->addLayout(line);
        prompt->setPlaceholderText("Ask about files or describe a batch edit…");
        prompt->setAccessibleName("File Assistant");
        prompt->setToolTip("Ask about files or preview changes (Ctrl+K)");
        prompt->addAction(icon("spark", accent), QLineEdit::LeadingPosition);
        prompt->setMaxLength(2048);
        prompt->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
        line->addWidget(prompt, 1);
        line->addWidget(engine = button("settings", modeLabel(), "Configure File Assistant", [this] {
            settings(true);
        }));
        engine->setFlat(true);
        updateProvider();
        line->addWidget(send = button("arrow", "Send", "Ask or Preview (Enter)", [this] { askFiles(); }));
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
        terminalButton = tool("terminal", "Terminal", "F4", [this] { terminal(); });
        terminalButton->setIconSize({16, 16});
        terminalButton->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
        status->addWidget(terminalButton);
        connect(filter, &QLineEdit::textChanged, this, [this](const QString &text) {
            clearFilter->setVisible(!text.isEmpty());
        });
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
            connect(new QShortcut(QKeySequence("F3"), this), &QShortcut::activated, this, &Window::toggleSplit);
            connect(new QShortcut(QKeySequence("F9"), this), &QShortcut::activated, this, &Window::togglePlaces);
            connect(new QShortcut(QKeySequence::Quit, this), &QShortcut::activated, this, &Window::close);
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
    }
#include "navigation.hpp"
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
    QApplication app(argc, argv);
    // Preserve the KDE application ID, QSettings and installed extension paths.
    app.setApplicationName("Bloodfile");
    app.setApplicationDisplayName("Portiko");
    app.setWindowIcon(QIcon(":/portiko/portiko.svg"));
    app.setOrganizationName("Bloodfile");
    app.setDesktopFileName("bloodfile");
    syncColors(app.palette());
    QString start = QString::fromUtf8(folder);
    if (!start.isEmpty() && !Locations::isUrl(start))
        start = QFileInfo(start).absoluteFilePath();
    Window window(start);
    window.show();
    if (window.scanner)
        window.scanner->waitForFinished(0);
    return app.exec();
}
