#pragma once

// KDE writes kdeglobals by atomic replacement. Watch its directory as well as
// the file, so appearance changes survive a new inode and first-time setup.
struct SystemTheme : QObject {
    QFileSystemWatcher watcher;
    QTimer debounce;
    QString kdeFile;
    SystemTheme(std::function<void()> changed, QObject *parent) : QObject(parent) {
        debounce.setSingleShot(true);
        debounce.setInterval(120);
        if (qEnvironmentVariable("XDG_CURRENT_DESKTOP").contains("KDE", Qt::CaseInsensitive)) {
            const auto config = QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation);
            kdeFile = config + "/kdeglobals";
            watcher.addPath(config);
            watchFile();
            connect(&watcher, &QFileSystemWatcher::fileChanged, this, [this] { debounce.start(); });
            connect(&watcher, &QFileSystemWatcher::directoryChanged, this, [this] { debounce.start(); });
        }
#if QT_VERSION >= QT_VERSION_CHECK(6, 5, 0)
        connect(qApp->styleHints(), &QStyleHints::colorSchemeChanged, this, [this] { debounce.start(); });
#endif
        connect(&debounce, &QTimer::timeout, this, [this, changed] {
            watchFile();
            changed();
        });
    }
    void watchFile() {
        if (!kdeFile.isEmpty() && !watcher.files().contains(kdeFile) && QFileInfo::exists(kdeFile))
            watcher.addPath(kdeFile);
    }
    // Without the Plasma platform plugin Qt may still use its built-in
    // palette. Pick up exported KDE roles in that case as well.
    QPalette palette() const {
        QPalette p = qApp->palette();
        if (kdeFile.isEmpty() || !QFileInfo::exists(kdeFile))
            return p;
        QSettings kde(kdeFile, QSettings::IniFormat);
        auto read = [&](const QString &key, QPalette::ColorRole role) {
            auto rgb = kde.value("Colors:" + key).toStringList();
            if (rgb.size() >= 3) {
                QColor color(rgb[0].toInt(), rgb[1].toInt(), rgb[2].toInt());
                if (color.isValid() && p.color(QPalette::Active, role) != color) {
                    p.setColor(QPalette::Active, role, color);
                    p.setColor(QPalette::Inactive, role, color);
                }
            }
        };
        read("Window/BackgroundNormal", QPalette::Window);
        read("Window/ForegroundNormal", QPalette::WindowText);
        read("View/BackgroundNormal", QPalette::Base);
        read("View/BackgroundAlternate", QPalette::AlternateBase);
        read("View/ForegroundNormal", QPalette::Text);
        read("View/ForegroundLink", QPalette::Link);
        read("Button/BackgroundNormal", QPalette::Button);
        read("Button/ForegroundNormal", QPalette::ButtonText);
        read("Selection/BackgroundNormal", QPalette::Highlight);
        read("Selection/ForegroundNormal", QPalette::HighlightedText);
        return p;
    }
};
