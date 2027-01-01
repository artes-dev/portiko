#pragma once
#include "thumbnail_reader.hpp"
#include "decoder_memory.hpp"
#include <QOpenGLWidget>

// Only painted grid cells request work. The shared details model stays free of
// file I/O, and sorting/filtering doesn't change the underlying source rows.
struct GridThumbnails : QObject {
    struct Preview {
        QImage image;
        int edge;
    };
    QListView *view;
    Filter &model;
    QCache<int, Preview> cache{4096}; // KiB, sized to the viewport below
    std::shared_ptr<ThumbnailReuse> reuse;
    QQueue<int> waiting;
    QSet<int> requested;
    quint64 generation = 0;
    int running = 0;
    bool enabled = true, persistent = true, network = false, repaintQueued = false;
    const int jpegWorkers = qBound(2, QThread::idealThreadCount() / 2, 4);

    GridThumbnails(QListView *view, Filter &model) : QObject(view), view(view), model(model) {
        connect(&model.files, &QAbstractItemModel::modelReset, this, &GridThumbnails::reset);
    }
    void reset() {
        ++generation;
        reuse.reset();
        waiting.clear();
        requested.clear();
        if (cache.totalCost() >= 2048)
            reclaimAfterBrowse();
        cache.clear();
    }
    void setEnabled(bool on) {
        if (on != enabled) {
            enabled = on;
            reset();
            view->viewport()->update();
        }
    }
    int pixelSize() const { return qMin(768, qCeil(view->iconSize().width() * view->devicePixelRatioF())); }
    // Keep enough room for every visible cell including partial rows at
    // fractional scale. Bound the extra scrollback to one screen or 4 MiB.
    void updateBudget() {
        const auto cell = view->gridSize();
        if (cell.isEmpty())
            return;
        const int columns = qMax(1, view->viewport()->width() / cell.width());
        const int rows = view->viewport()->height() / cell.height() + 2;
        const int edge = pixelSize();
        const qsizetype screen = qsizetype(columns) * rows * (1 + edge * edge * 4 / 1024);
        const qsizetype budget = qMax<qsizetype>(4096, screen + qMin<qsizetype>(screen, 4096));
        if (budget != cache.maxCost()) {
            if (cache.totalCost() - budget >= 2048)
                reclaimAfterBrowse();
            cache.setMaxCost(budget);
        }
    }
    QModelIndex visibleIndex(int row) const {
        if (view->isVisible()) {
            auto index = model.mapFromSource(model.files.index(row, 0));
            if (index.isValid() && view->visualRect(index).intersects(view->viewport()->rect()))
                return index;
        }
        return {};
    }
    void refresh(int row) {
        const auto index = visibleIndex(row);
        if (!index.isValid())
            return;
        if (!qobject_cast<QOpenGLWidget *>(view->viewport())) {
            view->update(index);
            return;
        }
        // GL composites the whole window. Combine completions from the
        // same frame instead of scheduling a composition per decoded tile.
        if (repaintQueued)
            return;
        repaintQueued = true;
        QTimer::singleShot(12, this, [this] {
            repaintQueued = false;
            if (view->isVisible())
                view->viewport()->update();
        });
    }
    void pump() {
        while (running < (network ? 2 : jpegWorkers) && !waiting.empty()) {
            int row = waiting.head();
            const auto index = visibleIndex(row);
            if (model.files.base.isEmpty() || !index.isValid()) {
                waiting.dequeue();
                requested.remove(row);
                continue;
            }
            const auto &entry = model.files.rows.at(row);
            const auto format = entry.ext().toLatin1();
            const int edge = pixelSize();
            // JPEG supports scaled IDCT. Keep the two-worker limit for
            // formats that can allocate a full frame for a small thumbnail.
            if (running >= 2 && ((format != "jpg" && format != "jpeg") ||
                                 entry.size > 8 * 1024 * 1024 || edge > 256))
                return;
            waiting.dequeue();
            const auto file = QDir(model.files.base).filePath(entry.name.toString());
            // A GL redraw also allocates large temporary buffers. Avoid
            // lowering the threshold for each of those paint operations.
            if (!qobject_cast<QOpenGLWidget *>(view->viewport()))
                DecoderMemory::prepare(DecoderMemory::Work::RasterGrid);
            ++running;
            auto job = new QFutureWatcher<QImage>(this);
            connect(job, &QFutureWatcherBase::finished, this, [this, job, row, edge, epoch = generation] {
                job->deleteLater();
                --running;
                if (epoch == generation) {
                    requested.remove(row);
                    auto image = job->result();
                    auto cost = 1 + image.sizeInBytes() / 1024;
                    cache.insert(row, new Preview{image, edge}, cost);
                    refresh(row);
                }
                pump();
            });
            // Leave unrelated images on the streaming path. Look only at
            // neighbouring model rows, without opening any offscreen file.
            auto sameSize = [&](int offset) {
                auto source = model.mapToSource(index.siblingAtRow(index.row() + offset));
                return source.isValid() && model.files.rows.at(source.row()).size == entry.size;
            };
            const bool possibleCopy = entry.size <= ThumbnailReuse::maxCopyBytes &&
                                      (sameSize(-1) || sameSize(1));
            if (!reuse)
                reuse = std::make_shared<ThumbnailReuse>();
            const auto storage = persistent && !network ? ThumbnailStorage::Deferred : ThumbnailStorage::Memory;
            job->setFuture(QtConcurrent::run([file, format, edge, possibleCopy, storage, shared = reuse] {
                return readThumbnail(file, format, edge, shared.get(), possibleCopy, storage);
            }));
        }
    }
    QImage get(int row, const Entry &entry) {
        if (!enabled || entry.kind != 0 || !entry.size || entry.size > maxThumbnailBytes)
            return {};
        updateBudget();
        auto cached = cache.object(row);
        if (cached && (cached->image.isNull() || cached->edge >= pixelSize()))
            return cached->image;
        if (!requested.contains(row) && imageFormats().contains(entry.ext())) {
            requested.insert(row);
            waiting.enqueue(row);
            pump();
        }
        return cached ? cached->image : QImage{};
    }
};

struct GridDelegate : NameDelegate {
    GridThumbnails &thumbnails;
    mutable QCache<QString, QStaticText> captions{256};
    mutable int captionWidth = 0;
    mutable QFont captionFont;
    GridDelegate(GridThumbnails &thumbnails) : NameDelegate(thumbnails.view), thumbnails(thumbnails) {}

    QRect nameRect(QRect cell) const override {
        return cell.adjusted(8, thumbnails.view->iconSize().width() + 13, -8, -6);
    }

    QSize sizeHint(const QStyleOptionViewItem &, const QModelIndex &) const override {
        return thumbnails.view->gridSize();
    }
    void paint(QPainter *p, const QStyleOptionViewItem &option, const QModelIndex &index) const override {
        auto source = thumbnails.model.mapToSource(index);
        if (!source.isValid())
            return;
        const auto &entry = thumbnails.model.files.rows.at(source.row());
        const auto image = thumbnails.get(source.row(), entry);
        const int size = thumbnails.view->iconSize().width();
        const auto cell = option.rect.adjusted(3, 3, -3, -3);
        const bool selected = option.state & QStyle::State_Selected;
        p->save();
        if (selected || option.state & QStyle::State_MouseOver) {
            p->setRenderHint(QPainter::Antialiasing);
            p->setPen(Qt::NoPen);
            p->setBrush(selected ? option.palette.highlight() : option.palette.alternateBase());
            p->drawRoundedRect(cell, 8, 8);
        }
        const QRect box(cell.center().x() - size / 2, cell.top() + 7, size, size);
        if (!image.isNull()) {
            QSize scaled = image.size().scaled(box.size(), Qt::KeepAspectRatio).expandedTo({1, 1});
            QRect dest(QPoint(), scaled);
            dest.moveCenter(box.center());
            if (dest.size() * p->device()->devicePixelRatioF() != image.size())
                p->setRenderHint(QPainter::SmoothPixmapTransform);
            p->drawImage(dest, image);
        } else {
            entry.symbol().paint(p, box, Qt::AlignCenter);
        }
        auto caption = nameRect(option.rect);
        p->setFont(option.font);
        p->setPen(selected                     ? option.palette.highlightedText().color()
                  : entry.dotfile() ? QColor(muted)
                                               : option.palette.text().color());
        if (captionWidth != caption.width() || captionFont != option.font) {
            captions.clear();
            captionWidth = caption.width();
            captionFont = option.font;
        }
        const auto label = entry.name.toString();
        auto text = captions.object(label);
        if (!text) {
            auto line = label;
            line.replace('\n', ' ').replace('\r', ' ');
            text = new QStaticText(option.fontMetrics.elidedText(line, Qt::ElideMiddle, captionWidth));
            text->setTextFormat(Qt::PlainText);
            text->prepare(QTransform(), captionFont);
            captions.insert(label, text);
        }
        p->drawStaticText(caption.x() + (caption.width() - text->size().width()) / 2,
                          caption.y() + (caption.height() - text->size().height()) / 2, *text);
        p->restore();
    }
};
