#pragma once

static const QString accent = "#68dfca", muted = "#93a2b9", blue = "#91afff";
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
    {"close", "M6 6l12 12M6 18L18 6"},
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
    {"pin", "M8 3h8l-1 6 4 5H5l4-5zM12 14v7"},
    {"more", "M4 12h1M11.5 12h1M19 12h1"},
    {"down", "M6 9l6 6 6-6"}};

static QIcon icon(QString name, QString color = "#b1bfd2") {
    static QHash<QString, QIcon> cache;
    QString key = name + color;
    if (cache.contains(key))
        return cache.value(key);
    QString svg =
        QString("<svg viewBox='0 0 24 24' xmlns='http://www.w3.org/2000/svg'><path d='%1' fill='none' "
                "stroke='%2' stroke-width='1.7' stroke-linejoin='round' stroke-linecap='round'/></svg>")
            .arg(strokes.value(name), color);
    if (name == "dir")
        svg = QString("<svg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 24 24'><path fill='#628bd5' "
                      "d='M1 5Q1 3 3 3H10L13 6H21Q23 6 23 8V18H1Z'/><rect x='1' y='8' width='22' "
                      "height='12' rx='2.3' fill='%1'/></svg>")
                  .arg(color);
    if (name == "logo")
        svg =
            R"(<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 54 42"><path fill="#69e5cb" d="M2 2h17l6 6h21v9H15L2 36z"/><path fill="#49ac9f" d="M17 21h33L38 39H5z"/></svg>)";
    QSvgRenderer r(svg.toUtf8());
    QIcon result;
    for (int sz : {20, 36, 48, 96}) {
        QPixmap px(sz, sz);
        px.fill(Qt::transparent);
        QPainter p(&px);
        r.render(&p);
        p.end();
        result.addPixmap(px);
    }
    cache.insert(key, result);
    return result;
}

static QString css = R"(
* {font-family: "Inter","Noto Sans",sans-serif; font-size:14px; color:#dce3ed; outline:none; selection-background-color:#284849; selection-color:white;}
QWidget {background:#12161e;}
QWidget#side, #side QLabel, #side QScrollArea, #side QScrollArea QWidget {background:#0e1219;}
QWidget#side{border-right:1px solid #262e39;}
QWidget#top {background:#0e1219;border-bottom:1px solid #262e39;}
QLabel {background:transparent;}
QLabel#small {font-size:12px;color:#96a5b8;}
QLabel#section {font-size:11px;letter-spacing:1.4px;color:#8290a7;font-weight:600;}
QLabel#title {font-size:22px;font-weight:650;letter-spacing:-.5px;}
QLabel#brand {font-size:18px;font-weight:700;letter-spacing:-.6px;}
QLineEdit,QPlainTextEdit,QTextEdit,QComboBox,QSpinBox {background:#1a202c;border:1px solid #2c3543; border-radius:7px; padding:7px;selection-color:white;}
QLineEdit:focus,QPlainTextEdit:focus {border-color:#529e94;}
QPushButton,QToolButton {background:transparent; border:none; border-radius:6px;padding:6px;color:#c5d1e1;}
QPushButton:hover,QToolButton:hover,QPushButton:pressed,QToolButton:pressed {background:#252e3c;}
QPushButton:disabled,QToolButton:disabled{color:#626f83;}
QPushButton:checked,QToolButton:checked {color:#79e7d5;background:#193839;}
QToolButton::menu-indicator {image:none;}
QPushButton#sideBtn {text-align:left;padding:7px 9px;}
#side QPushButton#sideBtn:hover {background:#1a2330;}
#side QPushButton#sideBtn:checked {color:#79e7d5;background:#193839;}
QPushButton#primary {background:#66deca;color:#092422;padding:7px 13px;font-weight:600;}
QPushButton#primary:hover{background:#8decd9;}
QPushButton#outline,QDialog QPushButton {border:1px solid #323e4e;background:#1b222e;padding:7px 12px;}
QPushButton#outline:hover,QDialog QPushButton:hover {background:#2b3646;}
QPushButton#branch {background:#163232;color:#78dfca;font-family:"JetBrains Mono","DejaVu Sans Mono";font-size:12px;padding:5px 10px;}
QTabBar::tab {background:transparent;padding:9px 12px;color:#92a1b6;border-radius:6px;min-width:100px;max-width:200px;}
QTabBar::tab:selected {background:#222a36;color:white;}
QTabBar::tab:hover {background:#1c242f;}
QTabBar::close-button {width:14px;height:14px;}
QTabBar::close-button:hover {background:#394858;border-radius:4px;}
QTableView,QListView,QTreeView,QScrollArea{border:none; background:#12161e;selection-background-color:#203c41;alternate-background-color:#151a23;}
QTableView::item,QListView::item{border:none;padding:3px;}
QTableView::item:hover,QListView::item:hover{background:#1b2430;}
QTableView::item:selected,QListView::item:selected {background:#203c41;}
QHeaderView,QHeaderView::section {background:#171e28;color:#9eafc6;border:0;font-size:12px;padding:0px 6px;font-weight:500;}
QMenu,QToolTip {background:#202735;padding:5px;border:1px solid #344253;border-radius:7px;}
QMenu::item {padding:7px 22px 7px 12px;border-radius:4px;}
QMenu::item:selected {background:#2d4151;}
QMenu::separator{height:1px;background:#374150;margin:5px;}
QMenu::item:disabled{color:#67778c;}
QScrollBar:vertical{background:transparent;width:10px;}
QScrollBar:horizontal{background:transparent;height:10px;}
QScrollBar::handle{background:#344152;min-height:30px;min-width:30px;border-radius:4px;}
QScrollBar::handle:hover{background:#51637b;}
QScrollBar::add-line,QScrollBar::sub-line{height:0;width:0;}
QScrollBar::add-page,QScrollBar::sub-page {background:none;}
QFrame#ask {border:1px solid #335452;background:#161f27;border-radius:10px;}
QFrame#ask:focus-within {border-color:#62dfca;}
#ask QLineEdit {background:transparent;border:none;padding:5px;}
QFrame#preview{border-left:1px solid #283241;}
QSplitter::handle{background:#29323e;}
QDialog {background:#12161e;}
QCheckBox {spacing:8px;}
)";
