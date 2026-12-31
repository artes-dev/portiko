#pragma once

// The desktop library serves one QApplication. Resolve colors before creating
// the first widgets and whenever the appearance preference changes.
static bool lightTheme = false;
static QString accent, muted, blue, iconInk, primaryInk;

// Fusion's native checkbox border disappears on pure white backgrounds.
// Keep native sizing and hit targets, painting only the indicator.
struct PortikoStyle : QProxyStyle {
    PortikoStyle() : QProxyStyle("Fusion") {}
    void drawPrimitive(PrimitiveElement element, const QStyleOption *option, QPainter *p,
                       const QWidget *widget = nullptr) const override {
        if (element != PE_IndicatorCheckBox && element != PE_IndicatorItemViewItemCheck)
            return QProxyStyle::drawPrimitive(element, option, p, widget);
        const bool checked = option->state & (State_On | State_NoChange);
        const bool hover = option->state & (State_HasFocus | State_MouseOver);
        p->save();
        p->setRenderHint(QPainter::Antialiasing);
        p->translate(option->rect.topLeft());
        p->scale(option->rect.width() / 16., option->rect.height() / 16.);
        if (!(option->state & State_Enabled))
            p->setOpacity(.5);
        p->setPen(QPen(QColor(checked || hover ? accent : muted), 1.25));
        p->setBrush(checked ? QBrush(QColor(accent)) : QBrush(Qt::NoBrush));
        p->drawRoundedRect(QRectF(1, 1, 14, 14), 3, 3);
        if (checked) {
            p->setPen(QPen(QColor(primaryInk), 2, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
            if (option->state & State_NoChange)
                p->drawLine(4, 8, 12, 8);
            else
                p->drawPolyline(QPolygonF{{4, 8}, {7, 11}, {12, 5}});
        }
        p->restore();
    }
    int styleHint(StyleHint hint, const QStyleOption *option, const QWidget *widget,
                  QStyleHintReturn *data) const override {
        if (hint == SH_Menu_Scrollable)
            return 1;
        if (hint == SH_DialogButtonBox_ButtonsHaveIcons)
            return 0;
        return QProxyStyle::styleHint(hint, option, widget, data);
    }
};

static const QHash<QString, QString> strokes = {
    {"back", "M15 5l-7 7 7 7"},
    {"next", "M9 5l7 7-7 7"},
    {"up", "M5 11l7-7 7 7M12 4v16"},
    {"refresh", "M20 11a8 8 0 10-2 7M20 4v7h-7"},
    {"home", "M3 11l9-8 9 8M5 10v10h5v-6h4v6h5V10"},
    {"monitor", "M3 4h18v13H3zM12 17v3m-4 0h8"},
    {"download", "M12 3v12m-5-5 5 5 5-5M4 16v4h16v-4"},
    {"terminal", "M4 6l6 6-6 6m9 0h7"},
    {"plus", "M5 12h14M12 5v14"},
    {"minus", "M5 12h14"},
    {"close", "M6 6l12 12M6 18L18 6"},
    {"copy", "M8 8h12v13H8zM5 16H3V3h12v2"},
    {"drive", "M3 13l3-9h12l3 9v7H3zM3 13h18M16 16.5h1"},
    {"cloud", "M7 19a5 5 0 01-1-10 6 6 0 0112 1 4.5 4.5 0 010 9Z"},
    {"folder", "M3 6q0-2 2-2h5l3 3h6q2 0 2 2v9q0 2-2 2H5q-2 0-2-2zM3 10h18"},
    {"file", "M5 3h9l5 5v13H5zM14 3v6h5M9 13h6M9 17h4"},
    {"music", "M9 17V5l11-2v12M9 17a3 3 0 11-6 0 3 3 0 016 0M20 15a3 3 0 11-6 0 3 3 0 016 0"},
    {"image", "M3 4h18v16H3zM3 17l5-5 4 4 4-6 5 6M9 8h.1"},
    {"video", "M3 5h13v14H3zM16 10l5-3v10l-5-3"},
    {"code", "M7 7l-5 5 5 5M17 7l5 5-5 5M14 4l-4 16"},
    {"box", "M3 7l9-5 9 5v10l-9 5-9-5zM3 7l9 5 9-5M12 12v10M7 5l9 5"},
    {"git", "M6 8v8M18 8q0 5-6 5t-6 4M9 5a3 3 0 11-6 0 3 3 0 016 0M21 5a3 3 0 11-6 0 3 3 0 016 0M9 19a3 3 "
            "0 11-6 0 3 3 0 016 0"},
    {"search", "M16 10a6.5 6.5 0 11-13 0 6.5 6.5 0 0113 0M15 15l6 6"},
    {"star", "M12 3l3 6 6 1-4.5 4.5 1 6-5.5-3-5.5 3 1-6L3 10l6-1z"},
    {"list", "M4 6h1m4 0h11M4 12h1m4 0h11M4 18h1m4 0h11"},
    {"grid", "M4 4h6v6H4zM14 4h6v6h-6zM4 14h6v6H4zM14 14h6v6h-6z"},
    {"panel", "M3 4h18v16H3zM15 4v16"},
    {"plugin", "M4 4h6a2.6 2.6 0 115 0h5v6a2.6 2.6 0 100 5v5h-6a2.6 2.6 0 10-5 0H4v-5a2.6 2.6 0 110-5z"},
    {"settings", "M4 6h3m4 0h9M4 12h9m4 0h3M4 18h3m4 0h9M11 6a2 2 0 11-4 0 2 2 0 014 0M17 12a2 2 0 11-4 0 "
                 "2 2 0 014 0M11 18a2 2 0 11-4 0 2 2 0 014 0"},
    {"spark", "M10 3Q10 12 19 12Q10 12 10 21Q10 12 1 12Q10 12 10 3ZM19 2v6M16 5h6"},
    {"arrow", "M4 12h16m-6-6 6 6-6 6"},
    {"link", "M10 7l2-2a5 5 0 017 7l-2 2M14 17l-2 2a5 5 0 01-7-7l2-2M8 16l8-8"},
    {"eye", "M2 12q10-16 20 0-10 16-20 0M15 12a3 3 0 11-6 0 3 3 0 016 0"},
    {"trash", "M3 6h18M9 6V3h6v3M6 6l1 15h10l1-15M10 10v7m4-7v7"},
    {"recover", "M3 10l5-5m-5 5 5 5M3 10h11a6 6 0 0 1 6 6v3"},
    {"pin", "M8 3h8l-1 6 4 5H5l4-5zM12 14v7"},
    {"more", "M4 12h1M11.5 12h1M19 12h1"},
    {"maximize", "M5 5h14v14H5z"},
    {"restore", "M8 7V4h12v12h-3 M4 8h12v12H4z"},
    {"external", "M14 4h6v6m0-6L10 14M10 5H5q-1 0-1 1v13q0 1 1 1h13q1 0 1-1v-6"},
    {"tag", "M3 4h8l10 10-7 7L3 11zM7 8h.1"},
    {"archive", "M5 2h12l3 3v17H5zM11 2v7h2V2M10 11h4v4h-4zM12 15v3"},
    {"pdf", "M5 2h10l5 5v15H5zM14 2v6h6M8 18q6-10 3-10t6 8q-9-3-9 2"},
    {"sheet", "M4 2h11l5 5v15H4zM4 10h16M4 16h16M10 10v12M14 2v5h6"},
    {"down", "M6 9l6 6 6-6"}};

// Render only requested sizes. A high-DPI screen gets a fresh vector raster
// at device resolution, and repeated rows share the result through Qt's cache.
struct SymbolIcon final : QIconEngine {
    QByteArray normal, checked;
    QHash<quint64, QPixmapCache::Key> sizes;

    SymbolIcon(QByteArray normal, QByteArray checked)
        : normal(std::move(normal)), checked(std::move(checked)) {}
    QIconEngine *clone() const override { return new SymbolIcon(normal, checked); }
    QPixmap pixmap(const QSize &size, QIcon::Mode mode, QIcon::State state) override {
        if (size.isEmpty())
            return {};
        const bool on = state == QIcon::On && !checked.isEmpty();
        const bool disabled = mode == QIcon::Disabled;
        const quint64 id =
            (quint64(size.width()) << 32) | (quint64(size.height()) << 2) | (on ? 2 : 0) | disabled;
        QPixmap image;
        auto &entry = sizes[id];
        if (QPixmapCache::find(entry, &image))
            return image;
        image = QPixmap(size);
        image.fill(Qt::transparent);
        QPainter p(&image);
        if (disabled)
            p.setOpacity(.48);
        QSvgRenderer renderer(on ? checked : normal);
        renderer.render(&p);
        p.end();
        entry = QPixmapCache::insert(image);
        return image;
    }
    QPixmap scaledPixmap(const QSize &size, QIcon::Mode mode, QIcon::State state, qreal scale) override {
        auto image = pixmap(size * scale, mode, state);
        image.setDevicePixelRatio(scale);
        return image;
    }
    void paint(QPainter *p, const QRect &rect, QIcon::Mode mode, QIcon::State state) override {
        p->drawPixmap(rect, scaledPixmap(rect.size(), mode, state, p->device()->devicePixelRatioF()));
    }
};

static QIcon icon(QString name, QString color = iconInk) {
    static QHash<QString, QIcon> cache;
    QString key = name + color + (lightTheme ? "L" : "D");
    if (cache.contains(key))
        return cache.value(key);
    QString svg =
        QString("<svg viewBox='0 0 24 24' xmlns='http://www.w3.org/2000/svg'><path d='%1' fill='none' "
                "stroke='%2' stroke-width='1.65' stroke-linejoin='round' stroke-linecap='round'/></svg>")
            .arg(strokes.value(name), color);
    if (name == "dir")
        svg = QString("<svg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 24 24'><path fill='#2365cf' "
                      "d='M1 5Q1 3 3 3H10L13 6H21Q23 6 23 8V18H1Z'/><rect x='1' y='8' width='22' "
                      "height='12' rx='2.3' fill='%1'/></svg>")
                  .arg(color);
    if (name == "dir" && lightTheme)
        svg.replace("#2365cf", "#245fc6");
    const auto normal = svg.toUtf8();
    QByteArray checked;
    if (name != "dir" && color == iconInk)
        checked = svg.replace(iconInk, accent).toUtf8();
    QIcon result(new SymbolIcon(normal, checked));
    cache.insert(key, result);
    return result;
}

// The supplied marks include outlined lettering. Render at the display's
// device resolution and use the variant made for the title bar background.
struct PortikoWordmark : QWidget {
    QSvgRenderer mark;
    PortikoWordmark() {
        setAccessibleName("Portiko");
        setAttribute(Qt::WA_TransparentForMouseEvents);
        setFixedSize(144, 42);
        setTheme(lightTheme);
    }
    void setTheme(bool light) {
        mark.load(light ? QStringLiteral(":/portiko/on-light.svg")
                        : QStringLiteral(":/portiko/on-dark.svg"));
        update();
    }
    void paintEvent(QPaintEvent *) override {
        QPainter painter(this);
        mark.render(&painter, rect());
    }
};

struct PreferenceChoice : QComboBox {
    void paintEvent(QPaintEvent *event) override {
        QComboBox::paintEvent(event);
        QPainter p(this);
        icon("down", muted).paint(&p, width() - 25, (height() - 16) / 2, 16, 16);
    }
};

// One set of layout rules for both palettes. Use named roles independent of
// their hex values because equal dark colors can differ on white surfaces.
static QString styleSheet(bool light) {
    static constexpr struct {
        const char *key, *dark, *light;
    } colors[] = {
        {"top", "#181c21", "#e9eef3"},          {"surface", "#191d22", "#fafbfd"},
        {"path", "#1e2329", "#f7f8fa"},         {"nav", "#181c21", "#ffffff"},
        {"canvas", "#14171b", "#ffffff"},       {"rail", "#1a1e23", "#f1f5f8"},
        {"border", "#454951", "#d7dfe7"},       {"ink", "#f4f5f7", "#101828"},
        {"title", "#f7f9fc", "#0c1320"},        {"hint", "#d5d8e0", "#435369"},
        {"section", "#e2e3eb", "#576b83"},      {"field", "#1e2329", "#f8fafc"},
        {"fieldBorder", "#535960", "#cbd6e2"},  {"focus", "#c7a8ff", "#7150b4"},
        {"button", "#f2f3f6", "#324761"},       {"hover", "#292d36", "#e5ecf4"},
        {"disabled", "#738096", "#8695a9"},     {"active", "#d9bcff", "#5f328e"},
        {"activeBg", "#373047", "#ede4fc"},     {"primary", "#c7a8ff", "#6d42ac"},
        {"primaryHover", "#dac5ff", "#57318c"}, {"primaryInk", "#16101f", "#ffffff"},
        {"tab", "#292d33", "#ffffff"},          {"tabBorder", "#545963", "#d4dfea"},
        {"rowHover", "#24252e", "#f2effa"},     {"selection", "#322b45", "#eee6fb"},
        {"selectedInk", "#fcfaff", "#1c112c"},  {"alternate", "#15191e", "#f7f9fc"},
        {"header", "#191d22", "#f4f7fb"},       {"popup", "#202329", "#ffffff"},
        {"popupHover", "#3b3150", "#eee5fd"},   {"scroll", "#49515a", "#bdcbdc"},
        {"scrollHover", "#66717b", "#8a9fb7"},  {"askBorder", "#b89adc", "#a484d9"},
        {"askBg", "#1e2028", "#ffffff"},
    };
    QString sheet = R"(
* {font-family:"Inter","Noto Sans",sans-serif; font-size:14px; color:@ink@; outline:none; selection-background-color:@selection@; selection-color:@selectedInk@;}
QWidget {background:@canvas@;}
QWidget#side, #side QLabel, #side QScrollArea, #side QScrollArea QWidget {background:@rail@;}
QWidget#side{border:none;}
QWidget#top, QWidget#identity {background:@top@;border-bottom:1px solid @border@;}
#identity QWidget {background:transparent;border:none;}
#windowButtons, #footer #status, #ask #provider {background:transparent;}
QPushButton#windowControl,QPushButton#windowClose {border-radius:0;padding:0;}
QPushButton#windowClose:hover {background:#cf4049;}
QFrame#divider {background:@border@;border:none;}
QWidget#navigation {background:@nav@;border-bottom:1px solid @border@;}
QWidget#footer {background:@surface@;border-top:1px solid @border@;}
#footer QLabel {background:transparent;}
#footer #statusText {font-size:13px;}
QLabel#key {font-size:12px;color:@button@;padding:1px 5px;border-radius:4px;border:1px solid @fieldBorder@;background:@tab@;}
#navigation #key,#footer #key {background:@path@;}
QPushButton#currentCrumb {font-weight:650;color:@title@;}
QPushButton#crumb {padding:4px;}
QLabel#fieldTitle {font-size:15px;color:@title@;font-weight:650;}
QLabel#meta {color:@hint@;font-size:13px;}
QPushButton#where {color:@active@;text-align:left;padding:2px 0;}
QPushButton#chip {font-size:12px;border:1px solid @fieldBorder@;border-radius:11px;padding:3px 8px;}

QWidget#top[focusedPane="true"] {border-bottom:2px solid @active@;}
#navigation QLineEdit {padding:4px 7px;}
QWidget#crumbs, #navigation QLineEdit {background:@path@;border:1px solid @fieldBorder@;border-radius:7px;}
QLabel {background:transparent;}
QLabel#small {font-size:12px;color:@hint@;}
QLabel#section {font-size:11px;letter-spacing:1.4px;color:@section@;font-weight:600;}
QLabel#title {color:@title@;font-size:22px;font-weight:650;letter-spacing:-.5px;}
QLineEdit,QPlainTextEdit,QTextEdit,QComboBox,QSpinBox {background:@field@;border:1px solid @fieldBorder@;border-radius:7px;padding:7px;}
QLineEdit:focus,QPlainTextEdit:focus,QComboBox:focus,QSpinBox:focus {border-color:@focus@;}
QLineEdit#inlineRename {padding:0 2px;border-radius:4px;selection-background-color:@primary@;selection-color:@primaryInk@;}
QComboBox::drop-down {width:24px;}
QComboBox::drop-down {border:none;background:transparent;width:26px;}
QComboBox QAbstractItemView {border:1px solid @fieldBorder@;background:@popup@;selection-background-color:@selection@;selection-color:@selectedInk@;}
QSpinBox QLineEdit {border:none;background:transparent;padding:0;}
QPushButton,QToolButton {background:transparent; border:none; border-radius:6px;padding:6px;color:@button@;}
QPushButton:hover,QToolButton:hover,QPushButton:pressed,QToolButton:pressed {background:@hover@;}
QPushButton:disabled,QToolButton:disabled,QLabel:disabled,QComboBox:disabled,QLineEdit:disabled,QSpinBox:disabled,QCheckBox:disabled {color:@disabled@;}
QPushButton:checked,QToolButton:checked {color:@active@;background:@activeBg@;}
#top QPushButton:checked, #navigation QPushButton:checked {border:1px solid @tabBorder@;padding:5px;}
QToolButton::menu-indicator {image:none;}
QWidget#zoomBar {background:@field@;border:1px solid @fieldBorder@;border-radius:7px;}
QPushButton#gridSize {font-size:12px;font-weight:600;}
QPushButton#sideBtn {text-align:left;padding:5px 10px;font-size:15px;}
#side QPushButton#sideBtn:hover {background:@hover@;}
#side QPushButton#sideBtn:checked {color:@active@;background:@activeBg@;font-weight:600;}
QPushButton#primary {background:@primary@;color:@primaryInk@;padding:7px 13px;font-weight:600;}
QPushButton#primary:hover{background:@primaryHover@;}
QPushButton#outline,QDialog QPushButton {border:1px solid @fieldBorder@;background:@field@;padding:7px 12px;}
QPushButton#outline:hover,QDialog QPushButton:hover {background:@hover@;}
QPushButton#branch {background:@activeBg@;color:@active@;font-family:"JetBrains Mono","DejaVu Sans Mono";font-size:12px;padding:5px 10px;}
QTabBar {background:transparent;}
QTabBar::tab {background:transparent;padding:4px 10px;color:@button@;border:1px solid transparent;border-radius:6px;min-width:100px;max-width:200px;}
QTabBar::tab:hover {background:@hover@;}
QTabBar::tab:selected {font-weight:600;background:@tab@;border-color:@tabBorder@;color:@title@;}
QTabBar::close-button {width:14px;height:14px;}
QTabBar::close-button:hover {background:@hover@;border-radius:4px;}
QTableView,QListView,QTreeView,QScrollArea {border:none;background:@canvas@;selection-background-color:@selection@;alternate-background-color:@alternate@;}
QTableView::item,QListView::item {border:none;padding:3px;}
QTableView {selection-background-color:transparent;}
QListView::item:hover {background:@rowHover@;}
QListView::item:selected {background:@selection@;color:@selectedInk@;}
QHeaderView,QHeaderView::section {background:@header@;color:@button@;border:0;font-size:13px;font-weight:500;}
QMenuBar {background:@nav@;border-bottom:1px solid @border@;padding:2px 8px;spacing:2px;}
QMenuBar::item {background:transparent;color:@button@;padding:4px 9px;border-radius:5px;}
QMenuBar::item:selected {background:@activeBg@;color:@active@;}
QMenu,QToolTip {background:@popup@;padding:5px;border:1px solid @fieldBorder@;border-radius:7px;}
QMenu::item {padding:7px 22px 7px 12px;border-radius:4px;}
QMenu::item:selected {background:@popupHover@;}
QMenu::separator {height:1px;background:@fieldBorder@;margin:5px;}
QMenu::item:disabled {color:@disabled@;}
QScrollBar:vertical{background:transparent;width:10px;}
QScrollBar:horizontal{background:transparent;height:10px;}
QScrollBar::handle {background:@scroll@;min-height:30px;min-width:30px;border-radius:4px;}
QScrollBar::handle:hover {background:@scrollHover@;}
QScrollBar::add-line,QScrollBar::sub-line{height:0;width:0;}
QScrollBar::add-page,QScrollBar::sub-page {background:none;}
QFrame#ask {border:1px solid @askBorder@;background:@askBg@;border-radius:8px;}
QFrame#answer {border-left:3px solid @primary@;background:@askBg@;border-radius:6px;}
#ask QLineEdit {background:transparent;border:none;padding:5px;}
QFrame#preview, #preview QWidget#inspectorBody, #preview QScrollArea, #preview #propertiesBox, #preview #tagBar {background:@surface@;}
#preview QLabel {background:transparent;}
#preview #paper, #preview #mediaControls, #preview #docView, #preview #docTools {background:transparent;}
#preview #docView QCheckBox {font-size:12px; background:transparent;}
#preview QScrollBar::handle {background:@scroll@;}
QFrame#preview {border:none;}
#preview QPlainTextEdit {background:@canvas@;border:1px solid @fieldBorder@;border-radius:7px;}
#preview #divider {background:@fieldBorder@;}
#preview #previewTitle {font-weight:650;font-size:15px;}
QSplitter::handle:horizontal {background:@border@;}
QSplitter::handle {background:@border@;}
QDialog {background:@canvas@;border:1px solid @border@;}
#trashDialog QTreeView,#extensionChoices QTreeView {border:1px solid @border@;border-radius:7px;}
#trashDialog QHeaderView::section,#extensionChoices QHeaderView::section {padding:7px;}
#trashDialog QTreeView::item,#extensionChoices QTreeView::item {height:33px;padding:0 6px;}
#trashDialog QTreeView::item:hover,#extensionChoices QTreeView::item:hover {background:@rowHover@;}
#trashDialog QTreeView::item:selected,#extensionChoices QTreeView::item:selected {background:@selection@;color:@selectedInk@;}
#trashDialog QPushButton:focus {border:1px solid @focus@;}
#trashDialog QPushButton:disabled {color:@disabled@;}
QCheckBox {spacing:8px;}
QCheckBox::indicator {width:16px;height:16px;}
QListWidget#settingsNav {background:@rail@;border:1px solid @border@;border-radius:9px;padding:6px;}
QListWidget#settingsNav::item {min-height:32px;padding:2px 8px;margin:2px 0;color:@button@;border-radius:6px;}
QListWidget#settingsNav::item:hover {background:@hover@;}
QListWidget#settingsNav::item:selected {background:@activeBg@;color:@active@;font-weight:600;}
QListWidget#extensionList {background:@rail@;border:1px solid @border@;border-radius:9px;padding:6px;}
QListWidget#extensionList QWidget {background:transparent;}
QListWidget#extensionList::item {border-radius:6px;padding:0;margin:1px 0;}
QListWidget#extensionList::item:selected {background:@activeBg@;}
#extensionList QLabel#extensionOn {background:@active@;border-radius:4px;}
#extensionList QLabel#extensionOff {border:1px solid @disabled@;border-radius:4px;}
QLabel#extensionBadge {background:@activeBg@;border-radius:10px;}
#extensionManager QPushButton:focus,#extensionChoices QPushButton:focus,#extensionForm QPushButton:focus {border:1px solid @focus@;}
#extensionManager QPushButton#primary:disabled,#extensionChoices QPushButton#primary:disabled {background:@hover@;color:@disabled@;}
)";
#if QT_VERSION >= QT_VERSION_CHECK(6, 5, 0)
    sheet += "QLineEdit {placeholder-text-color:@hint@;}";
#endif
    for (const auto &role : colors)
        sheet.replace(QString("@%1@").arg(role.key), light ? role.light : role.dark);
    return sheet;
}

static void setApplicationTheme(bool light) {
    lightTheme = light;
    accent = light ? "#6940ac" : "#c7a8ff";
    muted = light ? "#4a5970" : "#dde0e6";
    blue = light ? "#3982f2" : "#428dea";
    iconInk = light ? "#40516a" : "#f5f5fa";
    primaryInk = light ? "#ffffff" : "#16101f";

    // Set the native palette too. Fusion draws checkbox indicators, arrows,
    // disabled controls, and dialog internals using these roles.
    QPalette palette(QColor(light ? "#f1f5f8" : "#242b38"));
    auto role = [&](QPalette::ColorRole key, const char *dark, const char *bright) {
        palette.setColor(key, QColor(light ? bright : dark));
    };
    role(QPalette::Window, "#14171b", "#ffffff");
    role(QPalette::WindowText, "#f4f5f7", "#101828");
    role(QPalette::Base, "#1e2329", "#f8fafc");
    role(QPalette::AlternateBase, "#15191e", "#f7f9fc");
    role(QPalette::Text, "#f4f5f7", "#101828");
    role(QPalette::ButtonText, "#f4f5f7", "#101828");
    role(QPalette::Highlight, "#574076", "#6d42ac");
    role(QPalette::HighlightedText, "#ffffff", "#ffffff");
    role(QPalette::ToolTipBase, "#202329", "#ffffff");
    role(QPalette::ToolTipText, "#f4f5f7", "#101828");
    role(QPalette::PlaceholderText, "#dadbe3", "#536176");
    palette.setColor(QPalette::Link, QColor(accent));
    qApp->setPalette(palette);
    qApp->setStyleSheet(styleSheet(light));
}
