#pragma once
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>

static const QList<int> gridSizes{32, 48, 72, 96, 128, 160, 192, 256};
static constexpr int defaultGridSize = 96;
static constexpr int maxThumbnailBytes = 64 * 1024 * 1024;

// Only ask image codecs for the first frame. Limit input and decoded dimensions
// independently since a small compressed file can describe a very large image.
static QImage readThumbnail(const QString &path, QByteArray format, int edge) {
    int fd = ::open(QFile::encodeName(path).constData(), O_RDONLY | O_NONBLOCK | O_CLOEXEC | O_NOFOLLOW);
    if (fd < 0)
        return {};
    QFile file;
    if (!file.open(fd, QIODevice::ReadOnly, QFileDevice::AutoCloseHandle)) {
        ::close(fd);
        return {};
    }
    struct stat st{};
    if (::fstat(fd, &st) || !S_ISREG(st.st_mode) || st.st_size <= 0 || st.st_size > maxThumbnailBytes)
        return {};
    if (format == "svg" && st.st_size > 4 * 1024 * 1024)
        return {};
    QImageReader reader(&file, format);
    reader.setAutoDetectImageFormat(false);
    reader.setAutoTransform(true);
    if (!reader.canRead())
        return {};
    const QSize original = reader.size();
    if (original.isEmpty() || qint64(original.width()) * original.height() > 64'000'000)
        return {};
    if (qMax(original.width(), original.height()) > edge || format == "svg")
        reader.setScaledSize(original.scaled(edge, edge, Qt::KeepAspectRatio).expandedTo({1, 1}));
    auto image = reader.read();
    if (image.width() > edge || image.height() > edge)
        image = image.scaled(edge, edge, Qt::KeepAspectRatio, Qt::SmoothTransformation);
    // Keep high bit-depth inputs within the same display cache budget.
    if (image.depth() > 32)
        image = std::move(image).convertToFormat(QImage::Format_ARGB32_Premultiplied);
    return image;
}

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
    QQueue<int> waiting;
    QSet<int> requested;
    quint64 generation = 0;
    int running = 0;
    bool enabled = true;

    GridThumbnails(QListView *view, Filter &model) : QObject(view), view(view), model(model) {
        connect(&model.files, &QAbstractItemModel::modelReset, this, &GridThumbnails::reset);
    }
    void reset() {
        ++generation;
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
    void pump() {
        while (running < 2 && !waiting.empty()) {
            int row = waiting.dequeue();
            if (model.files.base.isEmpty() || !visibleIndex(row).isValid()) {
                requested.remove(row);
                continue;
            }
            const auto &entry = model.files.rows.at(row);
            const auto file = QDir(model.files.base).filePath(entry.name.toString());
            const auto format = entry.ext().toLatin1();
            const int edge = pixelSize();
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
                    if (auto index = visibleIndex(row); index.isValid())
                        view->update(index);
                }
                pump();
            });
            job->setFuture(
                QtConcurrent::run([file, format, edge] { return readThumbnail(file, format, edge); }));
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
        p->setRenderHints(QPainter::Antialiasing | QPainter::SmoothPixmapTransform);
        if (selected || option.state & QStyle::State_MouseOver) {
            p->setPen(Qt::NoPen);
            p->setBrush(selected ? option.palette.highlight() : option.palette.alternateBase());
            p->drawRoundedRect(cell, 8, 8);
        }
        const QRect box(cell.center().x() - size / 2, cell.top() + 7, size, size);
        if (!image.isNull()) {
            QSize scaled = image.size().scaled(box.size(), Qt::KeepAspectRatio).expandedTo({1, 1});
            QRect dest(QPoint(), scaled);
            dest.moveCenter(box.center());
            p->drawImage(dest, image);
        } else {
            entry.symbol().paint(p, box, Qt::AlignCenter);
        }
        auto caption = nameRect(option.rect);
        p->setFont(option.font);
        p->setPen(selected                     ? option.palette.highlightedText().color()
                  : entry.name.startsWith('.') ? QColor(muted)
                                               : option.palette.text().color());
        p->drawText(caption, Qt::AlignCenter | Qt::TextSingleLine,
                    option.fontMetrics.elidedText(entry.name.toString(), Qt::ElideMiddle, caption.width()));
        p->restore();
    }
};
