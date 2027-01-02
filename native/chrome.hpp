#pragma once
#include "system_theme.hpp"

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
    // Keep the style's full delegate for focus, selection, editing, Git
    // badges and elision. Repeated plain cells can share their glyph layout.
    mutable QCache<QString, QStaticText> labels{384};
    mutable QFont labelFont;
    // KDE's icon engine can create a fresh pixmap on each paint. Reuse
    // the last decoration while drawing a run of files of the same type.
    // Discard it on the next event loop pass so theme changes take effect.
    mutable QPixmap decoration;
    mutable qint64 decorationKey = 0;
    void drawIcon(QPainter *p, const QRect &box, const QIcon &icon) const {
        const auto scale = p->device()->devicePixelRatioF();
        if (box.isEmpty() || scale != qRound(scale)) {
            icon.paint(p, box);
            return;
        }
        const auto size = box.size() * scale;
        if (decoration.isNull() || icon.cacheKey() != decorationKey || size != decoration.size() ||
            scale != decoration.devicePixelRatio()) {
            if (decoration.isNull())
                QTimer::singleShot(0, this, [this] { decoration = QPixmap(); });
            decorationKey = icon.cacheKey();
            decoration = QPixmap(size);
            decoration.setDevicePixelRatio(scale);
            decoration.fill(Qt::transparent);
            QPainter buffer(&decoration);
            icon.paint(&buffer, QRect(QPoint(), box.size()));
        }
        p->drawPixmap(box.topLeft(), decoration);
    }
    void paint(QPainter *p, const QStyleOptionViewItem &option, const QModelIndex &index) const override {
        const auto state = option.state;
        const auto col = index.column();
        if (!(state & QStyle::State_Enabled) || option.direction != Qt::LeftToRight || col == 1 ||
            (state & (QStyle::State_HasFocus | QStyle::State_MouseOver | QStyle::State_Selected)) || !option.widget) {
            NameDelegate::paint(p, option, index);
            return;
        }
        const auto text = index.data().toString();
        if (text.size() > 120 || text.contains('\n') || text.contains('\r') || text.contains('\t') ||
            text.isRightToLeft()) {
            NameDelegate::paint(p, option, index);
            return;
        }
        if (labelFont != option.font) {
            labels.clear();
            labelFont = option.font;
        }
        auto layout = labels.object(text);
        if (!layout) {
            layout = new QStaticText(text);
            layout->setTextFormat(Qt::PlainText);
            layout->prepare(QTransform(), option.font);
            labels.insert(text, layout);
        }
        auto *style = option.widget->style();
        const int padding = style->pixelMetric(QStyle::PM_FocusFrameHMargin, &option, option.widget) + 1;
        const int inset = col == 0 ? option.decorationSize.width() + padding * 4 : padding + 2;
        const auto size = layout->size();
        const auto rect = option.rect;
        if (size.width() + inset + padding + 2 > rect.width() || size.height() > rect.height()) {
            NameDelegate::paint(p, option, index);
            return;
        }
        p->save();
        if (option.features & QStyleOptionViewItem::Alternate)
            style->drawPrimitive(QStyle::PE_PanelItemViewItem, &option, p, option.widget);
        if (col == 0) {
            drawIcon(p, QRect(rect.x() + padding + 2, rect.y(), option.decorationSize.width(), rect.height()),
                     index.data(Qt::DecorationRole).value<QIcon>());
        }
        const qreal x = col == 3 ? rect.right() + 1 - inset - size.width() : rect.left() + inset;
        p->setFont(option.font);
        p->setPen(option.palette.text().color());
        p->drawStaticText(QPointF(x, rect.top() + qFloor((rect.height() - size.height()) / 2)), *layout);
        p->restore();
    }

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
    double used = 0;
    QString summary;
    StorageMeter() {
        auto small = font();
        if (small.pointSizeF() > 0)
            small.setPointSizeF(small.pointSizeF() * .9);
        setFont(small);
        setFixedHeight(fontMetrics().height() + 12);
        setAttribute(Qt::WA_TransparentForMouseEvents);
        setSummary("Checking space…");
    }
    void setSummary(QString text, double fraction = 0) {
        used = fraction;
        summary = std::move(text);
        setToolTip(summary);
        setAccessibleName(summary);
        update();
    }
    void setSpace(quint64 available, quint64 total, quint64 unit) {
        if (!total || !unit || available > total || total > quint64(INT64_MAX) / unit)
            return setSummary("Space unavailable");
        const QLocale locale;
        setSummary(locale.formattedDataSize(available * unit, 1) + " free of " +
                       locale.formattedDataSize(total * unit, 1),
                   1.0 - double(available) / total);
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
