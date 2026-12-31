#pragma once

// The desktop library serves one QApplication. Resolve colors before creating
// the first widgets and whenever the appearance preference changes.
static bool lightTheme = false;
static QString accent, muted, blue, iconInk, primaryInk;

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
    {"split", "M3 4h18v16H3zM12 4v16"},
    {"menu", "M3 6h18M3 12h18M3 18h18"},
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
    // Use the desktop icon theme, retaining scalable fallbacks for minimal
    // installations. Resolve each symbol once, never once per file.
    static const QHash<QString, QString> names{{"back", "go-previous"},
                                               {"next", "go-next"},
                                               {"up", "go-up"},
                                               {"refresh", "view-refresh"},
                                               {"home", "user-home"},
                                               {"monitor", "user-desktop"},
                                               {"download", "folder-download"},
                                               {"terminal", "utilities-terminal"},
                                               {"plus", "list-add"},
                                               {"minus", "list-remove"},
                                               {"close", "window-close"},
                                               {"copy", "edit-copy"},
                                               {"drive", "drive-harddisk"},
                                               {"cloud", "network-server"},
                                               {"folder", "folder"},
                                               {"dir", "folder"},
                                               {"file", "text-plain"},
                                               {"music", "audio-x-generic"},
                                               {"image", "image-x-generic"},
                                               {"video", "video-x-generic"},
                                               {"code", "text-x-script"},
                                               {"box", "package-x-generic"},
                                               {"git", "vcs-branch"},
                                               {"search", "edit-find"},
                                               {"star", "bookmark-new"},
                                               {"list", "view-list-details"},
                                               {"grid", "view-list-icons"},
                                               {"panel", "sidebar-expand-right"},
                                               {"plugin", "preferences-plugin"},
                                               {"settings", "configure"},
                                               {"arrow", "go-next"},
                                               {"link", "edit-link"},
                                               {"eye", "view-hidden"},
                                               {"trash", "user-trash"},
                                               {"recover", "edit-undo"},
                                               {"pin", "bookmark-new"},
                                               {"more", "view-more-symbolic"},
                                               {"external", "document-open"},
                                               {"tag", "tag"},
                                               {"archive", "application-x-archive"},
                                               {"pdf", "application-pdf"},
                                               {"sheet", "x-office-spreadsheet"},
                                               {"down", "arrow-down"},
                                               {"menu", "application-menu"},
                                               {"split", "view-split-left-right"}};
    QIcon result(new SymbolIcon(normal, checked));
    if (names.contains(name))
        result = QIcon::fromTheme(names.value(name), result);
    cache.insert(key, result);
    return result;
}

// Follow the platform style, fonts and palette by default. Optional color
// schemes only change palette roles, leaving native control rendering intact.
static QPalette desktopPalette;
static bool customPalette = false;

static void syncColors(const QPalette &palette) {
    lightTheme = palette.base().color().lightness() >= 128;
    accent = palette.link().color().name();
    muted = palette.text().color().name();
    blue = palette.highlight().color().name();
    iconInk = palette.windowText().color().name();
    primaryInk = palette.buttonText().color().name();
}

static void setApplicationTheme(const QString &theme) {
    if (!customPalette)
        desktopPalette = qApp->palette();
    if (theme == "system") {
        if (customPalette)
            qApp->setPalette(desktopPalette);
        customPalette = false;
    } else {
        customPalette = true;
        const bool light = theme == "light";
        const QColor window(light ? "#eff2f6" : "#1c2026");
        const QColor text(light ? "#202633" : "#f0f2f5");
        const QColor base(light ? "#ffffff" : "#13161b");
        const QColor button(light ? "#f9fafc" : "#2a3038");
        const QColor link(light ? "#6841a2" : "#cbaeff");
        QPalette p(button);
        p.setColor(QPalette::Window, window);
        p.setColor(QPalette::WindowText, text);
        p.setColor(QPalette::Base, base);
        p.setColor(QPalette::AlternateBase, light ? QColor("#f6f7fb") : QColor("#181c22"));
        p.setColor(QPalette::Text, text);
        p.setColor(QPalette::ButtonText, text);
        p.setColor(QPalette::Highlight, QColor(light ? "#6942ab" : "#66508b"));
        p.setColor(QPalette::HighlightedText, Qt::white);
        p.setColor(QPalette::ToolTipBase, button);
        p.setColor(QPalette::ToolTipText, text);
        p.setColor(QPalette::Link, link);
        for (auto role : {QPalette::WindowText, QPalette::ButtonText, QPalette::Text})
            p.setColor(QPalette::Disabled, role, light ? QColor("#747983") : QColor("#939ba6"));
        qApp->setPalette(p);
    }
    syncColors(qApp->palette());
}
