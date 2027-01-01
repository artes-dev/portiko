#pragma once
#include <cstring>
#include <numeric>
#include <optional>
#include <QStringConverter>
#if defined(__GLIBC__)
#include <malloc.h>
#endif

// Large clears can leave many non-contiguous allocations in glibc arenas.
// Coalesce bursts (e.g. navigation) and release free pages after painting.
inline void reclaimAfterBrowse() {
#if defined(__GLIBC__)
    static QTimer *timer = [] {
        auto t = new QTimer(qApp);
        t->setSingleShot(true);
        QObject::connect(t, &QTimer::timeout, t, [] { malloc_trim(0); });
        return t;
    }();
    timer->start(350);
#endif
}

inline QString bytes(qint64 n) {
    return QLocale().formattedDataSize(n, n > 1023 ? 1 : 0, QLocale::DataSizeIecFormat);
}
inline const QSet<QString> &imageFormats() {
    static const auto formats = QSet<QString>{"jpg",  "jpeg", "png",  "webp", "gif",  "bmp", "ico",
                                              "avif", "heic", "heif", "tif",  "tiff", "jxl", "svg"};
    return formats;
}
inline const QSet<QString> &videoFormats() {
    static const QSet<QString> formats{"mp4", "m4v", "mov", "mkv",  "avi", "webm", "mpg", "mpeg", "ogv",
                                       "wmv", "flv", "3gp", "m2ts", "mts", "vob",  "mxf", "qt"};
    return formats;
}
inline const QSet<QString> &audioFormats() {
    static const QSet<QString> formats{"mp3", "wav", "wave", "flac", "ogg",  "oga",  "opus", "m4a",
                                       "m4b", "aac", "alac", "aif",  "aiff", "aifc", "wma",  "ape",
                                       "wv",  "ac3", "mka",  "amr",  "au",   "caf",  "mp2",  "weba"};
    return formats;
}
// Qt collation and full Unicode case folding need a UTF-16 view. An
// indexed ASCII name fits on the stack, even inside a sort comparison.
template<typename View, typename F> inline auto withUtf16Name(View text, F operation) {
    if constexpr (std::is_same_v<View, QStringView>) {
        return operation(text);
    } else if constexpr (std::is_same_v<View, QLatin1StringView>) {
        QVarLengthArray<QChar, 128> buffer(text.size());
        for (qsizetype i = 0; i < text.size(); ++i)
            buffer[i] = text.at(i);
        return operation(QStringView(buffer.constData(), buffer.size()));
    } else {
        return operation(QStringView(text.toString()));
    }
}

// Equal-width ASCII names can share the same leading and trailing bytes.
// The middle is always part of the directory's own packed storage.
struct CommonName {
    static constexpr int maxLength = 128;
    QByteArray prefix, suffix;
    void write(char *dest, QAnyStringView middle) const {
        Q_ASSERT(prefix.size() + middle.size() + suffix.size() <= maxLength);
        memcpy(dest, prefix.constData(), prefix.size());
        memcpy(dest + prefix.size(), middle.data(), middle.size());
        memcpy(dest + prefix.size() + middle.size(), suffix.constData(), suffix.size());
    }
};

// Valid until the next model reset. Copy names before handing them to Qt
// model clients, delayed callbacks or worker jobs. A reconstructed view
// exists only during the callback and never needs a heap allocation.
struct EntryName {
    QAnyStringView text;
    const CommonName *common = nullptr;
    qsizetype size() const {
        return text.size() + (common ? common->prefix.size() + common->suffix.size() : 0);
    }
    template <typename F> auto visit(F operation) const {
        if (!common)
            return text.visit([&](auto view) {
                if constexpr (std::is_same_v<decltype(view), QUtf8StringView>)
                    return operation(QStringView(view.toString()));
                else
                    return operation(view);
            });
        char full[CommonName::maxLength];
        common->write(full, text);
        return operation(QLatin1StringView(full, size()));
    }
    QString toString() const {
        return visit([](auto view) { return view.toString(); });
    }
    int compare(EntryName other, Qt::CaseSensitivity cs = Qt::CaseSensitive) const {
        if (common == other.common)
            return QAnyStringView::compare(text, other.text, cs);
        return visit([&](QAnyStringView a) {
            return other.visit([&](QAnyStringView b) { return QAnyStringView::compare(a, b, cs); });
        });
    }
    bool operator==(QAnyStringView other) const { return compare({other}) == 0; }
    bool operator==(EntryName other) const { return compare(other) == 0; }
    bool operator<(EntryName other) const { return compare(other) < 0; }
};

struct Entry {
    EntryName name;
    quint64 size, modified, created;
    int kind;
    // DirectoryRows stores either ASCII or decoded UTF-16. Keep slices
    // as views until a caller needs the extension as an owning string.
    template<typename F> auto withName(F operation) const { return name.visit(operation); }
    template<typename F> auto withUtf16(F operation) const {
        return name.visit([&](auto text) { return withUtf16Name(text, operation); });
    }
    QString gitMark(const QJsonObject &marks) const {
        return withName([&](auto s) { return marks.value(s).toString(); });
    }
    bool dotfile() const { return withName([](auto s) { return s.startsWith('.'); }); }
    QString renameSuffix() const {
        return withName([&](auto s) {
            const auto dot = s.lastIndexOf('.');
            return kind != 1 && dot > 0 ? s.mid(dot).toString() : QString{};
        });
    }
    QString ext() const {
        return withName([](auto s) {
            const auto dot = s.lastIndexOf('.');
            return dot > s.lastIndexOf('/') + 1 ? s.mid(dot + 1).toString().toLower() : QString();
        });
    }
    QString type() const {
        if (kind == 1)
            return "Folder";
        if (kind == 2)
            return "Link";
        if (kind == 3)
            return "Device";
        if (kind == 4)
            return "KIO item";
        auto e = ext();
        if (withName([&](auto s) { return s.endsWith(".tar." + e, Qt::CaseInsensitive); }))
            return "TAR." + e.left(8).toUpper();
        return e.isEmpty() ? "File" : e.left(14).toUpper();
    }
    QIcon symbol() const;
};
// Store filenames back-to-back, avoiding one heap allocation per row.
// Offsets survive growth, moves and copies of the two backing arrays.
class DirectoryRows {
    // Equal-length names have regularly spaced offsets. Batch exports can
    // also repeat sizes or advance timestamps at a fixed interval. Keep a
    // first value and step per block until the first irregular entry.
    class Column {
        static constexpr int blockSize = 256;
        struct Block {
            quint32 first, step;
            qsizetype offset;
            // Unsigned arithmetic also reconstructs descending sequences
            // and changes across the 32-bit boundary without signed overflow.
            quint32 value(quint32 index) const { return first + step * index; }
        };
        QVector<Block> blocks;
        QVector<quint32> values;

      public:
        qsizetype storageBytes() const {
            return blocks.capacity() * sizeof(Block) + values.capacity() * sizeof(quint32);
        }
        void append(qsizetype row, quint32 value) {
            const int index = row % blockSize;
            if (!index) {
                blocks.append({value, 0, -1});
                return;
            }
            const auto block = blocks.constLast();
            if (block.offset < 0) {
                if (index == 1) {
                    blocks.last().step = value - block.first;
                    return;
                }
                if (block.value(index) == value)
                    return;
                blocks.last().offset = values.size();
                for (int i = 0; i < index; ++i)
                    values.append(block.value(i));
            }
            values.append(value);
        }
        quint32 at(qsizetype row) const {
            const auto &block = blocks.at(row / blockSize);
            const auto index = row % blockSize;
            return block.offset < 0 ? block.value(index) : values.at(block.offset + index);
        }
    };
    struct Wide {
        qsizetype start;
        quint64 size, modified, created;
        int kind;
    };
    static constexpr quint32 offsetMask = (1U << 29) - 1;
    static constexpr quint32 extended = UINT32_MAX;
    // Name sorting needs just the offset and kind. For wide records the size
    // column holds an index into the lossless table instead of a byte count.
    Column records, sizes, modifications, creations;
    qsizetype count = 0;
    QVector<Wide> wide;
    // One bit per ASCII letter, plus a dotfile flag. Limit the index to
    // 256 KiB. Unicode names and larger directories keep the general path.
    static constexpr qsizetype maskLimit = (256 * 1024 - 64) / sizeof(quint32);
    static constexpr quint32 dotfile = 1u << 31;
    QVector<quint32> masks;
    friend struct NameMatch;
    QByteArray ascii;
    QString names;
    std::optional<CommonName> common;
    bool hidden = false, simple = true, hasFolders = false;
    qsizetype shortest = CommonName::maxLength, longest = 0;
    const Wide &wideRecord(qsizetype row) const { return wide.at(sizes.at(row)); }
    qsizetype offset(qsizetype row) const {
        const auto r = records.at(row);
        return r == extended ? wideRecord(row).start : r & offsetMask;
    }
    qsizetype length() const { return simple ? ascii.size() : names.size(); }
    template<typename View> View slice(View all, qsizetype row) const {
        const auto first = offset(row);
        const auto end = row + 1 < size() ? offset(row + 1) : all.size();
        return all.mid(first, end - first);
    }
    QLatin1StringView letters(qsizetype row) const {
        if (shortest == longest)
            return QLatin1StringView(ascii.constData() + row * shortest, shortest);
        return slice(QLatin1StringView(ascii.constData(), ascii.size()), row);
    }
    EntryName name(qsizetype row) const {
        if (simple)
            return {letters(row), common ? &*common : nullptr};
        return {slice(QStringView(names), row)};
    }
    void expandNames() {
        const auto width = shortest + common->prefix.size() + common->suffix.size();
        QByteArray full(width * count, Qt::Uninitialized);
        auto *out = full.data();
        for (qsizetype i = 0; i < count; ++i)
            common->write(out + i * width, letters(i));
        ascii = std::move(full);
        shortest = longest = width;
        common.reset();
    }

  public:
    qsizetype storageBytes() const {
        return records.storageBytes() + sizes.storageBytes() + modifications.storageBytes() +
               creations.storageBytes() + wide.capacity() * sizeof(Wide) + masks.capacity() * sizeof(quint32) +
               ascii.capacity() + names.capacity() * sizeof(QChar) +
               (common ? common->prefix.capacity() + common->suffix.capacity() : 0);
    }
    // Do this once at publication, after the scan has established the
    // final width. Variable-width names and Unicode keep direct slices.
    bool packNames() {
        if (!simple || common || count < 4096 || shortest != longest || shortest < 5)
            return false;
        const auto width = shortest;
        const auto *data = ascii.constData();
        qsizetype front = width - 1, back = width - 1;
        for (qsizetype i = 1; i < count; ++i) {
            const auto *s = data + i * width;
            if (memcmp(data, s, front)) {
                qsizetype n = 0;
                while (n < front && s[n] == data[n])
                    ++n;
                front = n;
            }
            if (memcmp(data + width - back, s + width - back, back)) {
                qsizetype n = 0;
                while (n < back && s[width - 1 - n] == data[width - 1 - n])
                    ++n;
                back = n;
            }
            if (front + back < 4)
                return false;
        }
        // Retain at least one byte per row, even for identical names.
        back = qMin(back, width - front - 1);
        const auto middle = width - front - back;
        QByteArray packed(middle * count, Qt::Uninitialized);
        auto *out = packed.data();
        for (qsizetype i = 0; i < count; ++i)
            memcpy(out + i * middle, data + i * width + front, middle);
        common.emplace(CommonName{QByteArray(data, front), QByteArray(data + width - back, back)});
        ascii = std::move(packed);
        shortest = longest = middle;
        return true;
    }
    void reserve(qsizetype bytes) {
        if (simple)
            ascii.reserve(bytes / 2);
        else
            names.reserve(bytes / 2);
    }
    void append(QByteArrayView utf8, quint64 size, quint64 modified, quint64 created, int kind) {
        if (common)
            expandNames();
        const auto start = length();
        const auto row = count++;
        hasFolders |= kind == 1;
        modifications.append(row, quint32(modified));
        creations.append(row, quint32(created));
        if (start <= offsetMask && unsigned(kind) < 7 && (size | modified | created) <= UINT32_MAX) {
            sizes.append(row, quint32(size));
            records.append(row, quint32(start) | quint32(kind) << 29);
        } else {
            sizes.append(row, quint32(wide.size()));
            records.append(row, extended);
            wide.append({start, size, modified, created, kind});
        }
        if (simple) {
            const bool indexed = count <= maskLimit;
            const bool dot = utf8.startsWith('.');
            quint32 mask = dot ? dotfile : 0;
            bool plain = utf8.size() <= CommonName::maxLength;
            if (plain && indexed) {
                for (uchar c : utf8) {
                    if (c >= 128) {
                        plain = false;
                        break;
                    }
                    auto letter = unsigned((c | 32) - 'a');
                    if (letter < 26)
                        mask |= 1u << letter;
                }
            } else if (plain) {
                plain = std::all_of(utf8.begin(), utf8.end(), [](uchar c) { return c < 128; });
            }
            if ((!indexed || !plain) && !masks.isEmpty())
                masks = QVector<quint32>();
            if (plain) {
                shortest = qMin(shortest, utf8.size());
                longest = qMax(longest, utf8.size());
                if (indexed)
                    masks.append(mask);
                ascii.append(utf8.data(), utf8.size());
                hidden |= dot;
                return;
            }
            // ASCII has one UTF-16 code unit per byte. Promote once, leaving
            // offsets (including wide records) intact for a mixed folder.
            names = QString::fromLatin1(ascii);
            ascii = QByteArray();
            simple = false;
        }
        QStringDecoder decoder(QStringDecoder::Utf8, QStringConverter::Flag::Stateless);
        names += decoder(utf8);
        hidden |= start < names.size() && names.at(start) == '.';
    }
    bool asciiNames() const { return simple; }
    bool hasHidden() const { return hidden; }
    bool isEmpty() const { return !count; }
    qsizetype size() const { return count; }
    Entry at(qsizetype row) const {
        const auto r = records.at(row);
        if (r == extended) {
            const auto &w = wideRecord(row);
            return {name(row), w.size, w.modified, w.created, w.kind};
        }
        return {name(row), sizes.at(row), modifications.at(row), creations.at(row), int(r >> 29)};
    }
    // Stable MSD radix sort. Stop as soon as a prefix identifies one row.
    // Non-ASCII, natural ordering and metadata sorts use the Qt comparator.
    bool orderNames(QVector<int> &order, bool descending, bool foldersFirst, bool hiddenLast,
                    bool breakTies) const {
        if (!simple || order.size() < 128)
            return false;
        QVector<int> scratch(order.size());
        // Reuse each digit during distribution instead of decoding two
        // offsets and reading the same filename again in sorted order.
        QVector<uchar> keys(order.size());
        auto *ids = order.data();
        auto *work = scratch.data();
        auto *digits = keys.data();
        auto digit = [&](int row, int depth) {
            if (depth < 0) {
                // A shared prefix puts all rows in the same dotfile group.
                const auto group =
                    hiddenLast && (!common || common->prefix.isEmpty()) && letters(row).startsWith('.') ? 2
                                                                                                        : 0;
                const auto r = records.at(row);
                const auto kind = r == extended ? wideRecord(row).kind : int(r >> 29);
                return group + int(foldersFirst && kind != 1);
            }
            // Before the shortest name ends, only its start is needed.
            // Reserve zero for a name ending before the current character.
            const auto start = shortest == longest ? row * shortest : offset(row);
            if (depth >= shortest && (shortest == longest ||
                                      start + depth >= (row + 1 < size() ? offset(row + 1) : ascii.size())))
                return descending ? 128 : 0;
            const auto c = ascii.at(start + depth);
            const int key = (c >= 'A' && c <= 'Z' ? c + ('a' - 'A') : c) + 1;
            return descending ? 128 - key : key;
        };
        auto sort = [&](auto &self, int lo, int hi, int depth) -> void {
            if (hi - lo <= 1)
                return;
            int counts[129]{}, next[129];
            int low = 128, high = 0;
            for (int i = lo; i < hi; ++i) {
                auto key = digit(ids[i], depth);
                digits[i] = uchar(key);
                ++counts[key];
                low = std::min(low, key);
                high = std::max(high, key);
            }
            if (low != high) {
                int start = lo;
                for (int k = low; k <= high; ++k) {
                    next[k] = start;
                    start += counts[k];
                }
                for (int i = lo; i < hi; ++i)
                    work[next[digits[i]]++] = ids[i];
                std::copy(work + lo, work + hi, ids + lo);
            }
            for (int k = low; k <= high; ++k) {
                const auto end = lo + counts[k];
                if (counts[k] > 1) {
                    if (depth < 0 || k != (descending ? 128 : 0)) {
                        self(self, lo, end, depth + 1);
                    } else if (breakTies) {
                        std::sort(ids + lo, ids + end, [&](int a, int b) {
                            return descending ? letters(b) < letters(a) : letters(a) < letters(b);
                        });
                    }
                }
                lo = end;
            }
        };
        sort(sort, 0, order.size(), ((foldersFirst && hasFolders) || (hiddenLast && hidden)) ? -1 : 0);
        return true;
    }
};

// A single-letter filter can use the index directly. A longer query must
// still match the exact substring, but need only check plausible names.
struct NameMatch {
    const DirectoryRows &rows;
    const QString &query;
    quint32 required = 0;
    bool unicodeQuery = false;
    const bool single;
    const QChar lower, upper;
    NameMatch(const DirectoryRows &rows, const QString &text)
        : rows(rows), query(text), single(rows.asciiNames() && text.size() == 1 && text.front().unicode() < 128),
          lower(single ? text.front().toLower() : QChar{}), upper(single ? text.front().toUpper() : QChar{}) {
        if (!rows.asciiNames())
            return;
        for (auto c : text) {
            if (c.unicode() >= 128)
                unicodeQuery = true;
            auto letter = unsigned((c.unicode() | 32) - 'a');
            if (letter < 26)
                required |= 1u << letter;
        }
    }
    bool accepts(int row, bool showHidden) const {
        if (!rows.masks.isEmpty()) {
            auto mask = rows.masks.at(row);
            if ((!showHidden && (mask & DirectoryRows::dotfile)) || (mask & required) != required)
                return false;
            if (query.isEmpty() || (single && required))
                return true;
        }
        auto accept = [&](auto name) {
            return (showHidden || !name.startsWith('.')) && (*this)(name);
        };
        if (rows.common)
            return rows.name(row).visit(accept);
        if (rows.simple)
            return accept(rows.letters(row));
        return accept(rows.slice(QStringView(rows.names), row));
    }
    template<typename View> bool operator()(View name) const {
        // Some Unicode characters, such as the Kelvin sign, fold to ASCII.
        // Qt's Latin-1 substring matcher does not apply all of those folds.
        if (unicodeQuery)
            return withUtf16Name(name, [&](QStringView s) { return s.contains(query, Qt::CaseInsensitive); });
        if (single) {
            if (lower == upper)
                return name.contains(lower);
            for (const auto c : name)
                if ((QChar(c).unicode() | 0x20) == lower.unicode())
                    return true;
            return false;
        }
        return query.isEmpty() || name.contains(query, Qt::CaseInsensitive);
    }
};

inline DirectoryRows unpack(const QByteArray &raw) {
    DirectoryRows out;
    out.reserve(raw.size());
    for (qsizetype pos = 0; pos + 25 < raw.size();) {
        const char *p = raw.constData() + pos;
        if (uchar(*p) == 255) // Optional index after the final recursive search record.
            break;
        qsizetype end = raw.indexOf('\0', pos + 25);
        if (end < 0)
            break;
        out.append({p + 25, end - pos - 25}, qFromLittleEndian<quint64>(p + 1),
                   qFromLittleEndian<quint64>(p + 9), qFromLittleEndian<quint64>(p + 17), int(*p));
        pos = end + 1;
    }
    return out;
}
