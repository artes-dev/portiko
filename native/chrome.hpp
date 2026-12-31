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
    bool light() const {
        if (!kdeFile.isEmpty() && QFileInfo::exists(kdeFile)) {
            QSettings kde(kdeFile, QSettings::IniFormat);
            auto rgb = kde.value("Colors:Window/BackgroundNormal").toStringList();
            if (rgb.size() >= 3)
                return qGray(rgb[0].toInt(), rgb[1].toInt(), rgb[2].toInt()) >= 128;
        }
#if QT_VERSION >= QT_VERSION_CHECK(6, 5, 0)
        return qApp->styleHints()->colorScheme() == Qt::ColorScheme::Light;
#else
        return qGray(qApp->style()->standardPalette().color(QPalette::Window).rgb()) >= 128;
#endif
    }
};

static QFrame *divider(bool vertical = false) {
    auto line = new QFrame;
    line->setObjectName("divider");
    if (vertical)
        line->setFixedSize(1, 25);
    else
        line->setFixedHeight(1);
    return line;
}
static QLabel *keycap(const QString &key, QWidget *parent = nullptr) {
    auto tag = new QLabel(key, parent);
    tag->setObjectName("key");
    tag->setAttribute(Qt::WA_TransparentForMouseEvents);
    tag->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
    return tag;
}

// Keep normal compositor move, snapping and resize behavior with custom chrome.
struct ResizeEdge : QWidget {
    Qt::Edges edges;
    ResizeEdge(QWidget *parent, Qt::Edges e, Qt::CursorShape shape) : QWidget(parent), edges(e) {
        setCursor(shape);
        setStyleSheet("background:transparent;");
        parent->installEventFilter(this);
    }
    bool eventFilter(QObject *obj, QEvent *ev) override {
        if (ev->type() == QEvent::Resize || ev->type() == QEvent::WindowStateChange ||
            ev->type() == QEvent::Show) {
            auto w = parentWidget();
            const bool horizontal = edges & (Qt::LeftEdge | Qt::RightEdge);
            const bool vertical = edges & (Qt::TopEdge | Qt::BottomEdge);
            constexpr int corner = 7;
            const int edge = horizontal && vertical ? corner : 4;
            setGeometry(edges & Qt::RightEdge ? w->width() - edge
                        : horizontal          ? 0
                                              : corner,
                        edges & Qt::BottomEdge ? w->height() - edge
                        : vertical             ? 0
                                               : corner,
                        horizontal ? edge : w->width() - 2 * corner,
                        vertical ? edge : w->height() - 2 * corner);
            setVisible(!w->isMaximized() && !w->isFullScreen());
            raise();
        }
        return QWidget::eventFilter(obj, ev);
    }
    void mousePressEvent(QMouseEvent *ev) override {
        if (ev->button() == Qt::LeftButton && window()->windowHandle())
            window()->windowHandle()->startSystemResize(edges);
    }
    static void install(QWidget *window) {
        for (auto edge : {Qt::LeftEdge, Qt::RightEdge})
            new ResizeEdge(window, edge, Qt::SizeHorCursor);
        for (auto edge : {Qt::TopEdge, Qt::BottomEdge})
            new ResizeEdge(window, edge, Qt::SizeVerCursor);
        new ResizeEdge(window, Qt::TopEdge | Qt::LeftEdge, Qt::SizeFDiagCursor);
        new ResizeEdge(window, Qt::BottomEdge | Qt::RightEdge, Qt::SizeFDiagCursor);
        new ResizeEdge(window, Qt::TopEdge | Qt::RightEdge, Qt::SizeBDiagCursor);
        new ResizeEdge(window, Qt::BottomEdge | Qt::LeftEdge, Qt::SizeBDiagCursor);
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
        rect.setHeight(qMin(28, rect.height()));
        rect.moveCenter(center);
        editor->setGeometry(rect);
    }
};

struct FileRow : NameDelegate {
    using NameDelegate::NameDelegate;
    QRect nameRect(QRect cell) const override { return cell.adjusted(43, 0, -10, 0); }
    void paint(QPainter *p, const QStyleOptionViewItem &options, const QModelIndex &i) const override {
        QStyleOptionViewItem opt(options);
        initStyleOption(&opt, i);
        bool selected = opt.state & QStyle::State_Selected;
        auto rect = opt.rect;
        p->save();
        p->setClipRect(rect);
        if (selected || (opt.state & QStyle::State_MouseOver)) {
            QRect pill(3, rect.y() + 1,
                       static_cast<const QTableView *>(parent())->horizontalHeader()->length() - 10,
                       rect.height() - 2);
            p->setRenderHint(QPainter::Antialiasing);
            p->setPen(Qt::NoPen);
            p->setBrush(selected ? (lightTheme ? QColor("#eee6fb") : QColor("#322b45"))
                                 : (lightTheme ? QColor("#f4f1fa") : QColor("#24252e")));
            p->drawRoundedRect(pill, 6, 6);
            if (selected)
                p->fillRect(QRect(3, pill.top(), 3, pill.height()), QColor(accent));
        }
        if (!opt.icon.isNull()) {
            opt.icon.paint(p, rect.left() + 11, rect.center().y() - 11, 22, 22);
            rect = nameRect(rect);
        } else
            rect.adjust(11, 0, -10, 0);
        p->setFont(opt.font);
        p->setPen(selected && i.column() != 1 ? QColor(lightTheme ? "#1c112c" : "#fcfaff")
                                              : opt.palette.color(QPalette::Text));
        p->drawText(rect, opt.displayAlignment | Qt::TextSingleLine,
                    QFontMetrics(opt.font).elidedText(opt.text, Qt::ElideMiddle, rect.width()));
        p->restore();
    }
};

struct FileHeader : QHeaderView {
    FileHeader(QWidget *parent) : QHeaderView(Qt::Horizontal, parent) {
        setSectionsClickable(true);
        setHighlightSections(false);
    }
    void paintSection(QPainter *p, const QRect &rect, int column) const override {
        p->save();
        p->setClipRect(rect);
        p->fillRect(rect, QColor(lightTheme ? "#f5f7f9" : "#191d22"));
        p->fillRect(rect.left(), rect.bottom(), rect.width(), 1,
                    QColor(lightTheme ? "#e3e7ec" : "#454951"));
        auto title = model()->headerData(column, Qt::Horizontal).toString();
        bool sorted = isSortIndicatorShown() && sortIndicatorSection() == column;
        bool right = column == 3;
        auto text = rect.adjusted(11, 0, -10, 0);
        int space = sorted ? 21 : 0;
        if (right)
            text.adjust(space, 0, 0, 0);
        else
            text.adjust(0, 0, -space, 0);
        auto fg = lightTheme ? "#283447" : "#e5e6ec";
        p->setPen(QColor(fg));
        title = fontMetrics().elidedText(title, Qt::ElideRight, text.width());
        p->drawText(text, Qt::AlignVCenter | (right ? Qt::AlignRight : Qt::AlignLeft), title);
        if (sorted) {
            int width = fontMetrics().horizontalAdvance(title);
            p->translate(right ? text.right() - width - 11 : text.left() + width + 11, text.center().y());
            if (sortIndicatorOrder() == Qt::DescendingOrder)
                p->rotate(180);
            icon("up", fg).paint(p, -8, -8, 16, 16);
        }
        p->restore();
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
        setFixedHeight(30);
        setAttribute(Qt::WA_TransparentForMouseEvents);
    }
    void paintEvent(QPaintEvent *) override {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        p.setPen(Qt::NoPen);
        auto width = this->width() - 50;
        p.setBrush(QColor(lightTheme ? "#d4dee4" : "#45505a"));
        p.drawRoundedRect(41, 0, width, 6, 3, 3);
        p.setBrush(QColor(accent));
        p.drawRoundedRect(41, 0, qRound(width * used), 6, 3, 3);
        auto face = font();
        face.setPixelSize(10);
        p.setFont(face);
        p.setPen(QColor(muted));
        p.drawText(41, 9, width, 15, Qt::AlignLeft | Qt::AlignVCenter,
                   QFontMetrics(face).elidedText(summary, Qt::ElideRight, width));
    }
};
