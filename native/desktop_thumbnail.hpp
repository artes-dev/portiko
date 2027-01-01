#pragma once
#include <sys/stat.h>
#include <atomic>
#include <QThreadPool>

// Freedesktop Thumbnail Managing Standard. Only used from decoder workers
// after opening and validating the source. A cache failure is always a miss.
struct DesktopThumbnail {
    int side = 0;
    QString root, tier, file, uri, seconds, bytes, change;
    DesktopThumbnail(const QString &source, int edge, const struct stat &st) {
        if (edge < 1 || edge > 1024 || !QDir::isAbsolutePath(source))
            return;
        const auto cache = QStandardPaths::writableLocation(QStandardPaths::GenericCacheLocation);
        if (cache.isEmpty())
            return;
        root = cache + "/thumbnails";
        if (source.startsWith(root + "/"))
            return;
        side = edge <= 128 ? 128 : edge <= 256 ? 256 : edge <= 512 ? 512 : 1024;
        tier = root + (side == 128   ? "/normal"
                       : side == 256 ? "/large"
                       : side == 512 ? "/x-large"
                                     : "/xx-large");
        auto encoded = QUrl::fromLocalFile(source).toEncoded();
        uri = QString::fromLatin1(encoded);
        file = tier + "/" +
               QString::fromLatin1(QCryptographicHash::hash(encoded, QCryptographicHash::Md5).toHex()) +
               ".png";
        seconds = QString::number(st.st_mtime);
        bytes = QString::number(st.st_size);
        change = QString::number(st.st_mtim.tv_nsec) + '/' + QString::number(st.st_ctim.tv_sec) + '/' +
                 QString::number(st.st_ctim.tv_nsec);
    }
    QImage read() const {
        if (!side)
            return {};
        const int fd =
            ::open(QFile::encodeName(file).constData(), O_RDONLY | O_NOFOLLOW | O_CLOEXEC | O_NONBLOCK);
        if (fd < 0)
            return {};
        QFile input;
        if (!input.open(fd, QIODevice::ReadOnly, QFileDevice::AutoCloseHandle)) {
            ::close(fd);
            return {};
        }
        struct stat info{};
        if (::fstat(fd, &info) || info.st_uid != ::geteuid() || !S_ISREG(info.st_mode) ||
            info.st_size < 24 || info.st_size > 8 * 1024 * 1024)
            return {};
        QImageReader reader(&input, "png");
        reader.setAutoDetectImageFormat(false);
        const auto size = reader.size();
        if (size.isEmpty() || size.width() > side || size.height() > side)
            return {};
        auto image = reader.read();
        const auto length = image.text("Thumb::Size"), stamp = image.text("Portiko::Change");
        if (image.text("Thumb::URI") != uri || image.text("Thumb::MTime") != seconds ||
            (!length.isEmpty() && length != bytes) || (!stamp.isEmpty() && stamp != change))
            return {};
        return image;
    }
    static bool privateDirectory(const QString &path) {
        auto name = QFile::encodeName(path);
        if (::mkdir(name.constData(), 0700) && errno != EEXIST)
            return false;
        struct stat st{};
        return !::lstat(name.constData(), &st) && S_ISDIR(st.st_mode) && st.st_uid == ::geteuid() &&
               (st.st_mode & 0077) == 0;
    }
    // Decoders can publish immediately. Limit pending pixels and writers
    // independently, dropping optional cache writes during rapid scrolling.
    void enqueue(const QImage &image, QSize original) const {
        if (!side || image.isNull())
            return;
        struct Writers : QThreadPool {
            Writers() {
                setMaxThreadCount(2);
                setExpiryTimeout(1500);
            }
        };
        static Writers writers;
        static std::atomic<qsizetype> queued{0};
        const auto size = image.sizeInBytes();
        if (queued.fetch_add(size) + size > 4 * 1024 * 1024) {
            queued -= size;
            return;
        }
        writers.start([entry = *this, image, original, size] {
            entry.write(image, original);
            queued -= size;
        });
    }
    void write(const QImage &image, QSize original) const {
        if (!side || image.isNull() || !QDir().mkpath(QFileInfo(root).path()) || !privateDirectory(root) ||
            !privateDirectory(tier))
            return;
        QSaveFile output(file);
        if (!output.open(QIODevice::WriteOnly) ||
            !output.setPermissions(QFile::ReadOwner | QFile::WriteOwner))
            return;
        // Strip source metadata, including possible location information.
        QImage pixels(image.constBits(), image.width(), image.height(), image.bytesPerLine(),
                      image.format());
        if (image.colorCount())
            pixels.setColorTable(image.colorTable());
        pixels.setText("Thumb::URI", uri);
        pixels.setText("Thumb::MTime", seconds);
        pixels.setText("Thumb::Size", bytes);
        pixels.setText("Thumb::Image::Width", QString::number(original.width()));
        pixels.setText("Thumb::Image::Height", QString::number(original.height()));
        pixels.setText("Software", "Portiko");
        pixels.setText("Portiko::Change", change);
        if (pixels.save(&output, "PNG", 90))
            output.commit();
    }
};
