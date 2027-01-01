#pragma once
#include <QBuffer>
#include <fcntl.h>
#include <optional>
#include <sys/stat.h>
#include <unistd.h>
#include "desktop_thumbnail.hpp"

static const QList<int> gridSizes{32, 48, 72, 96, 128, 160, 192, 256};
static constexpr int defaultGridSize = 96;
static constexpr int maxThumbnailBytes = 64 * 1024 * 1024;

// One entry per grid, released on folder change or when leaving the grid.
// Always open and validate each descriptor, including hard links.
struct ThumbnailReuse {
    static constexpr int maxCopyBytes = 512 * 1024;
    struct Key {
        dev_t dev;
        ino_t ino;
        off_t bytes;
        qint64 mtime, mtimeNs, ctime, ctimeNs;
        int edge;
        QByteArray format;
        bool operator==(const Key &) const = default;
    };
    QMutex mutex;
    Key key{};
    QByteArray encoded;
    QImage image;

    bool matches(const Key &other, const QByteArray &data) const {
        if (data.isEmpty())
            return encoded.isEmpty() && key == other;
        // A matching size is only a hint. Compare the entire encoded file,
        // including orientation, colour profile and any trailing bytes.
        return key.edge == other.edge && key.format == other.format && data == encoded;
    }
};

enum class ThumbnailStorage { Memory, Desktop, Deferred };

// Only ask image codecs for the first frame. Limit input and decoded dimensions
// independently since a small compressed file can describe a very large image.
inline QImage readThumbnail(const QString &path, QByteArray format, int edge,
                            ThumbnailReuse *previous = nullptr, bool possibleCopy = false,
                            ThumbnailStorage storage = ThumbnailStorage::Memory) {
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
    const auto fit = [edge](QImage image) {
        if (image.width() > edge || image.height() > edge)
            return image.scaled(edge, edge, Qt::KeepAspectRatio, Qt::SmoothTransformation);
        return image;
    };
    std::optional<DesktopThumbnail> disk;
    if (storage != ThumbnailStorage::Memory) {
        disk.emplace(path, edge, st);
        if (auto cached = disk->read(); !cached.isNull())
            return fit(std::move(cached));
    }
    ThumbnailReuse::Key key{};
    QByteArray encoded;
    QIODevice *input = &file;
    std::optional<QBuffer> buffer;
    if (previous && st.st_nlink == 1 && possibleCopy && st.st_size <= ThumbnailReuse::maxCopyBytes &&
        (format == "png" || format == "jpg" || format == "jpeg")) {
        // Decode this snapshot on a miss, avoiding a second read or a race
        // between comparing one version and decoding another.
        encoded = file.read(st.st_size + 1);
        if (encoded.size() != st.st_size)
            return {};
    }
    if (previous && (st.st_nlink > 1 || !encoded.isEmpty())) {
        key = {st.st_dev,
               st.st_ino,
               st.st_size,
               st.st_mtim.tv_sec,
               st.st_mtim.tv_nsec,
               st.st_ctim.tv_sec,
               st.st_ctim.tv_nsec,
               edge,
               format};
        QMutexLocker lock(&previous->mutex);
        if (previous->matches(key, encoded))
            return previous->image;
    } else {
        previous = nullptr;
    }
    if (!encoded.isEmpty()) {
        input = &buffer.emplace(&encoded);
        if (!input->open(QIODevice::ReadOnly))
            return {};
    }
    QImageReader reader(input, format);
    reader.setAutoDetectImageFormat(false);
    reader.setAutoTransform(true);
    if (!reader.canRead())
        return {};
    const QSize original = reader.size();
    if (original.isEmpty() || qint64(original.width()) * original.height() > 64'000'000)
        return {};
    const int size = disk && disk->side ? disk->side : edge;
    if (qMax(original.width(), original.height()) > size || format == "svg")
        reader.setScaledSize(original.scaled(size, size, Qt::KeepAspectRatio).expandedTo({1, 1}));
    auto image = reader.read();
    if (image.width() > size || image.height() > size)
        image = image.scaled(size, size, Qt::KeepAspectRatio, Qt::SmoothTransformation);
    // Keep high bit-depth inputs within the same display cache budget.
    if (image.depth() > 32)
        image = std::move(image).convertToFormat(QImage::Format_ARGB32_Premultiplied);
    if (storage == ThumbnailStorage::Deferred)
        disk->enqueue(image, original);
    else if (disk)
        disk->write(image, original);
    image = fit(std::move(image));
    if (previous && !image.isNull()) {
        QMutexLocker lock(&previous->mutex);
        // Other workers can finish the same image while this one decodes.
        // Share the first result without holding a lock across file I/O.
        if (previous->matches(key, encoded))
            return previous->image;
        previous->key = std::move(key);
        previous->encoded = std::move(encoded);
        previous->image = image;
    }
    return image;
}
