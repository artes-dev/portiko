#pragma once

// The desktop library serves one QApplication. Resolve colors before creating
// the first widgets and whenever the appearance preference changes.
static bool lightTheme = false;
static QString accent, muted, blue, iconInk, primaryInk;

#include "strokes.hpp"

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
                                               {"network", "network-workgroup"},
                                               {"folder", "folder"},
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
                                               {"recent", "document-open-recent"},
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
    if (name == "dir") {
        // Some themes paint the generic folder face white when the view
        // uses a light palette. Qt may also shorten "folder-blue" to "folder".
        const auto preferred = lightTheme ? QStringLiteral("folder-blue") : QStringLiteral("folder");
        auto themed = QIcon::fromTheme(preferred);
        if (!themed.isNull() && themed.name() == preferred)
            result = themed;
    } else if (names.contains(name))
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
    blue = lightTheme ? "#387ed6" : "#619ff0";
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
