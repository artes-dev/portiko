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

static QFrame *divider(bool vertical = false) {
    auto line = new QFrame;
    line->setFrameShape(vertical ? QFrame::VLine : QFrame::HLine);
    line->setFrameShadow(QFrame::Sunken);
    return line;
}

// Drag a small file icon off the pointer. Qt's default drag image covers the
// entire destination row in Details, and can span the viewport for a selection.
template <class View> struct FileView : View {
    void startDrag(Qt::DropActions) override {
        const QModelIndexList rows = this->selectionModel()->selectedRows();
        if (rows.isEmpty())
            return;
        auto drag = new QDrag(this);
        drag->setMimeData(this->model()->mimeData(rows));
        drag->setPixmap(rows.first().data(Qt::DecorationRole).value<QIcon>().pixmap(32));
        drag->setHotSpot({-10, -10});
        // The receiving file manager handles the operation. Never let an item
        // view remove source rows while the filesystem worker is still running.
        drag->exec(Qt::CopyAction | Qt::MoveAction, Qt::CopyAction);
    }
};

// The cell also contains the icon or thumbnail. Keep the editor and hit area
// aligned with the caption even when the view scrolls or changes size.
struct NameDelegate : QStyledItemDelegate {
    using QStyledItemDelegate::QStyledItemDelegate;
    virtual QRect nameRect(QRect cell) const = 0;
    QWidget *createEditor(QWidget *parent, const QStyleOptionViewItem &,
                          const QModelIndex &) const override {
        auto edit = new QLineEdit(parent);
        edit->setObjectName("inlineRename");
        edit->setAccessibleName("Rename");
        return edit;
    }
    void updateEditorGeometry(QWidget *editor, const QStyleOptionViewItem &opt,
                              const QModelIndex &) const override {
        auto rect = nameRect(opt.rect);
        const auto center = rect.center();
        rect.adjust(-4, 0, 4, 0);
        rect.setHeight(qMin(editor->sizeHint().height(), rect.height()));
        rect.moveCenter(center);
        editor->setGeometry(rect);
    }
};

struct FileRow : NameDelegate {
    using NameDelegate::NameDelegate;
    QRect nameRect(QRect cell) const override {
        auto view = static_cast<QTableView *>(parent());
        QStyleOptionViewItem opt;
        opt.initFrom(view);
        opt.rect = cell;
        opt.decorationSize = view->iconSize();
        opt.features = QStyleOptionViewItem::HasDecoration | QStyleOptionViewItem::HasDisplay;
        // Qt 6.4 can return only the padding around an empty text option.
        // Keep the style's icon inset, then use the rest of the row for the
        // editor. nameAtPress narrows clicks to the actual filename.
        const auto text = view->style()->subElementRect(QStyle::SE_ItemViewItemText, &opt, view);
        if (opt.direction == Qt::RightToLeft)
            cell.setRight(text.right());
        else
            cell.setLeft(text.left());
        return cell;
    }
};

struct StorageMeter : QWidget {
    double used;
    QString summary;
    StorageMeter(qint64 free, qint64 total) : used(1.0 - double(free) / total) {
        const double gib = 1024. * 1024. * 1024.;
        const auto unit = total >= 1024 * gib ? "TiB" : "GiB";
        const double scale = total >= 1024 * gib ? 1024 * gib : gib;
        summary = QString("%1 %3 free of %2 %3")
                      .arg(free / scale, 0, 'f', 1)
                      .arg(total / scale, 0, 'f', 1)
                      .arg(unit);
        setToolTip(summary);
        setAccessibleName(summary);
        setFixedHeight(fontMetrics().height() + 12);
        setAttribute(Qt::WA_TransparentForMouseEvents);
    }
    void paintEvent(QPaintEvent *) override {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        p.setPen(Qt::NoPen);
        const int start = 12;
        const int length = qMax(1, width() - 2 * start);
        p.setBrush(palette().mid());
        p.drawRoundedRect(start, 0, length, 4, 2, 2);
        p.setBrush(palette().highlight());
        p.drawRoundedRect(start, 0, qRound(length * used), 4, 2, 2);
        p.setPen(palette().windowText().color());
        p.drawText(start, 6, length, fontMetrics().height(), Qt::AlignLeading | Qt::AlignVCenter,
                   fontMetrics().elidedText(summary, Qt::ElideRight, length));
    }
};
