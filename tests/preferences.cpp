#define PORTIKO_TEST_NULL_AUDIO
#include "../native/desktop.cpp"
#include <QTest>
#include <QAbstractItemModelTester>
#include <unistd.h>

static void expect(bool ok, const char *message) {
    if (!ok)
        qFatal("%s", message);
}

static void edit(Window &window, std::function<void(QWidget *)> change, bool save = true) {
    QTimer::singleShot(0, [&] {
        auto dialog = QApplication::activeModalWidget();
        expect(dialog && dialog->windowTitle() == "Configure Portiko", "Settings did not open");
        change(dialog);
        auto buttons = dialog->findChild<QDialogButtonBox *>();
        buttons->button(save ? QDialogButtonBox::Save : QDialogButtonBox::Cancel)->click();
    });
    window.settings();
}

static void loaded(Window &window) {
    expect(QTest::qWaitFor([&] {
        return !window.scanner && !window.searching && !window.gitStatus && !window.gitDelay.isActive();
    }, 5000), "Scan timed out");
}

#include "browse_checks.hpp"
#include "sidebar_checks.hpp"
#include "storage_checks.hpp"
#include "design_checks.hpp"
#include "extension_checks.hpp"
#include "bundled_checks.hpp"
#include "rename_checks.hpp"
#include "media_checks.hpp"
#include "recent_store_checks.hpp"
#include "recent_checks.hpp"

static void testNameOrder() {
    DirectoryRows rows;
    const auto beyond = quint64(1) << 45;
    for (int i = 0; i < 1025; ++i) {
        QByteArray s = (i % 7 ? "File" : ".item") + QByteArray::number(i * 37 % 169);
        if (i % 3)
            s = s.toUpper();
        if (i % 11 == 0)
            s += "_";
        rows.append(s, i == 1 ? beyond : i, i == 2 ? beyond : 1, i == 3 ? beyond : 2, i % 5);
    }
    expect(rows.at(1).size == beyond && rows.at(2).modified == beyond && rows.at(3).created == beyond &&
               rows.at(4).kind == 4 && rows.at(0).name == u".item0_" && rows.at(1).name == u"FILE37",
           "Wide metadata changed a neighbor or lost precision");
    QVector<int> order(rows.size());
    std::iota(order.begin(), order.end(), 0);
    for (int flags = 0; flags < 16; ++flags) {
        bool folders = flags & 1, hidden = flags & 2, desc = flags & 4, ties = flags & 8;
        std::reverse(order.begin(), order.end());
        auto expected = order;
        std::stable_sort(expected.begin(), expected.end(), [&](int a, int b) {
            auto x = rows.at(a), y = rows.at(b);
            if (hidden && x.name.toString().startsWith('.') != y.name.toString().startsWith('.'))
                return y.name.toString().startsWith('.');
            if (folders && (x.kind == 1) != (y.kind == 1))
                return x.kind == 1;
            if (desc)
                std::swap(x, y);
            auto cmp = x.name.toString().compare(y.name.toString(), Qt::CaseInsensitive);
            return cmp ? cmp < 0 : ties && x.name.toString() < y.name.toString();
        });
        expect(rows.orderNames(order, desc, folders, hidden, ties), "ASCII name sort unavailable");
        if (ties) {
            for (int i = 0; i < order.size(); ++i)
                expect(rows.at(order.at(i)).name == rows.at(expected.at(i)).name,
                       "Case-sensitive tie break differs from Qt");
        } else {
            expect(order == expected, "Name sorting changed grouping or stability");
        }
    }
    rows.append("é", 0, 0, 0, 0);
    order.append(rows.size() - 1);
    expect(!rows.orderNames(order, false, true, true, true), "Mixed names bypassed Unicode collation");
}


static void testMaskedFilter() {
    DirectoryRows rows;
    for (auto name : {"Test.txt", "a_B.txt", ".hidden.txt", "empty", "2026 01", "[]~@.ZIP", "A.z", "Karl.txt"})
        rows.append(name, 0, 0, 0, 0);
    auto verify = [&](QString needle) {
        NameMatch match(rows, needle);
        for (int i = 0; i < rows.size(); ++i) {
            auto name = rows.at(i).name.toString();
            const bool contains = name.contains(needle, Qt::CaseInsensitive);
            expect(match.accepts(i, true) == contains &&
                       match.accepts(i, false) == (contains && !name.startsWith('.')),
                   "Indexed filter disagreed with Qt");
        }
    };
    for (int i = 1; i < 128; ++i)
        verify(QString(1, QChar(i)));
    for (auto q : {"", ".tXt", "ziP", "B_A", "Tt", "teSt", "2026", "01", "ß", "tÉ", ".z", "a_", "ſ", "teſt", "K"})
        verify(q);
    auto many = rows;
    for (int i = 0; i < 65536; ++i)
        many.append("Test.txt", 0, 0, 0, 0);
    const QString needle = "t";
    NameMatch match(many, needle);
    expect(match.accepts(65536, false) && match.accepts(0, false) && !match.accepts(2, false),
           "Index budget fallback changed visibility");
    // A mixed directory must preserve existing offsets, file attributes
    // and views in any other snapshot when the backing text changes.
    auto snapshot = many;
    many.append("résumé/東京.tar.gz", 7, 8, 9, 0);
    auto mixed = many.at(many.size() - 1);
    expect(!many.asciiNames() && snapshot.asciiNames() && mixed.name == u"résumé/東京.tar.gz" &&
               mixed.renameSuffix() == ".gz" && mixed.ext() == "gz" && mixed.type() == "TAR.GZ" &&
               many.at(65536).name == u"Test.txt" && snapshot.at(65536).name == u"Test.txt" &&
               many.at(2).dotfile() && many.at(0).name == snapshot.at(0).name,
           "A late Unicode entry changed existing names");
    DirectoryRows large;
    large.append("binary.tar.xz", 1ull << 42, 1, 2, 0);
    expect(large.at(0).type() == "TAR.XZ" && large.at(0).renameSuffix() == ".xz",
           "ASCII extension or archive type changed");
    large.append(QByteArray(170, 'a'), 0, 0, 0, 0);
    expect(!large.asciiNames() && large.at(0).name == u"binary.tar.xz" &&
               large.at(0).size == (1ull << 42) && large.at(1).name.size() == 170,
           "Long name changed a neighboring large file");
    rows.append("École", 0, 0, 0, 0);
    verify("é");
    verify("T");
}

static void testListingTimes() {
    DirectoryRows rows;
    auto modified = [](int i) -> quint64 {
        if (i == 255)
            return 1ull << 45;
        return i >= 512 && i < 768 ? i * 137 : UINT32_MAX;
    };
    auto created = [](int i) -> quint64 {
        return i == 768 ? 1ull << 40 : (i > 256 && i < 512 ? i : 0);
    };
    auto verify = [&](const DirectoryRows &snapshot) {
        for (int i = snapshot.size() - 1; i >= 0; --i) {
            const auto e = snapshot.at(i);
            expect(e.modified == modified(i) && e.created == created(i) && e.size == quint64(i),
                   "Timestamp compression lost a value or changed an earlier snapshot");
        }
    };
    for (int i = 0; i < 1043; ++i) {
        rows.append("entry", i, modified(i), created(i), i % 4);
        if (i == 120 || i == 384 || i == 512) {
            auto copy = rows;
            copy.append("different", 7, 123, 456, 0);
            const auto extra = copy.at(i + 1);
            expect(extra.modified == 123 && extra.created == 456, "Appended timestamp was lost");
            verify(rows);
        }
    }
    verify(rows);
}

static void testListingSizes() {
    DirectoryRows rows;
    const auto bytes = [](int i) -> quint64 {
        if (i == 255 || i == 512)
            return (1ull << 42) + i;
        return i < 512 ? UINT32_MAX : i % 7;
    };
    for (int i = 0; i < 800; ++i) {
        rows.append(QByteArray::number(i), bytes(i), i, i, i % 4);
        if (i == 511) {
            auto copy = rows;
            copy.append("copy", 23, 0, 0, 0);
            expect(copy.at(512).size == 23 && rows.size() == 512, "Size column changed another listing");
        }
    }
    QVector<int> ids(rows.size());
    std::iota(ids.begin(), ids.end(), 0);
    expect(rows.orderNames(ids, false, true, false, false), "Wide file sizes disabled name sorting");
    for (int i : ids) {
        const auto e = rows.at(i);
        expect(e.size == bytes(i) && e.kind == i % 4 && e.name.toString() == QString::number(i),
               "A block boundary or wide file changed a size, kind or name");
    }
}

static void testListingStrides() {
    DirectoryRows rows;
    auto label = [](int i) { return QByteArray::number(10000 + i); };
    // Exercise negative steps, unsigned wraparound, and an exception
    // on the last row of a block after copying a partially filled block.
    for (int i = 0; i < 767; ++i)
        rows.append(label(i), UINT32_MAX - quint32(9 * i), quint32(5 * i - 73), 13 * i, 0);
    auto irregular = rows;
    irregular.append("wide-file", 1ull << 40, 777, 888, 1);
    irregular.append("résumé", 1, 2, 3, 0);
    rows.append(label(767), UINT32_MAX - 9 * 767, 5 * 767 - 73, 13 * 767, 0);
    for (const auto *listing : {&rows, &irregular}) {
        for (int i = 0; i < 767; ++i) {
            const auto e = listing->at(i);
            expect(e.name == QLatin1StringView(label(i)) && e.size == UINT32_MAX - quint32(9 * i) &&
                       e.modified == quint32(5 * i - 73) && e.created == quint64(13 * i),
                   "Regular block or expansion corrupted a previous entry");
        }
    }
    expect(irregular.at(767).size == (1ull << 40) && irregular.at(767).name == u"wide-file" &&
               irregular.at(768).name == u"résumé" && rows.at(767).name == u"10767",
           "Wide record changed the original fixed-width listing");

    auto varied = rows;
    varied.append("10", 2, 3, 4, 0);
    varied.append("100000", 5, 6, 7, 0);
    QVector<int> ids(varied.size());
    std::iota(ids.begin(), ids.end(), 0);
    for (bool descending : {false, true}) {
        expect(varied.orderNames(ids, descending, true, true, false), "Name projection was unavailable");
        for (int i = 1; i < ids.size(); ++i) {
            const auto a = varied.at(ids[i - 1]).name, b = varied.at(ids[i]).name;
            expect(descending ? b < a : a < b, "Variable name lengths sorted incorrectly");
        }
    }
}

static void testCommonNames() {
    DirectoryRows rows;
    for (int i = 0; i < 5000; ++i) {
        auto name =
            QByteArray("Stack-") + (i & 1 ? "a" : "A") + QByteArray::number(10000 + i / 2) + ".tar.gz";
        rows.append(name, i == 240 ? 1ull << 42 : i, i, 7, i % 4);
    }
    const auto original = rows;
    expect(rows.packNames() && !rows.packNames(), "Expected one compaction per listing");
    expect(rows.at(240).size == 1ull << 42 && rows.at(240).type() == "TAR.GZ" &&
               rows.at(240).renameSuffix() == ".gz" && rows.at(240).name.size() == 19,
           "Packed name lost its suffix or wide metadata");
    for (QString query : {"stack", "k-a1", "K-a1", "120.Tar", "a", "z", "gz", "9.tar", ".Gz", "x"}) {
        NameMatch packed(rows, query), unpacked(original, query);
        for (int i = 0; i < rows.size(); ++i)
            expect(packed.accepts(i, false) == unpacked.accepts(i, false),
                   "Filter changed across a shared filename boundary");
    }
    auto verifyOrder = [](const DirectoryRows &packed, const DirectoryRows &unpacked) {
        QVector<int> ids(packed.size());
        std::iota(ids.begin(), ids.end(), 0);
        for (int i = 0; i < ids.size(); ++i)
            expect(packed.at(i).name == unpacked.at(i).name, "Shared filename differs from source");
        for (int flags = 0; flags < 16; ++flags) {
            std::reverse(ids.begin(), ids.end());
            auto expected = ids;
            expect(unpacked.orderNames(expected, flags & 1, flags & 2, flags & 4, flags & 8) &&
                       packed.orderNames(ids, flags & 1, flags & 2, flags & 4, flags & 8) &&
                       ids == expected,
                   "Packing changed sort order or stability");
        }
    };
    verifyOrder(rows, original);
    auto snapshot = rows;
    rows.append("新しい.txt", 0, 0, 0, 0);
    expect(rows.at(240).name == snapshot.at(240).name && rows.at(5000).name == u"新しい.txt" &&
               !rows.asciiNames() && snapshot.asciiNames() && !rows.packNames(),
           "Unicode append corrupted a packed snapshot");

    DirectoryRows suffix;
    for (int i = 0; i < 66000; ++i)
        suffix.append((i % 2 ? "." : "Z") + QByteArray::number(100000 + i) + ".jpg", 0, 0, 0, 0);
    auto unpacked = suffix;
    expect(suffix.packNames(), "A common suffix should work without a shared prefix");
    const QString needle = "1.jp";
    NameMatch match(suffix, needle);
    expect(match.accepts(1, true) && !match.accepts(1, false) && !match.accepts(2, true),
           "Hidden filter changed without a letter index");
    QVector<int> ids(suffix.size());
    std::iota(ids.begin(), ids.end(), 0);
    auto expected = ids;
    expect(suffix.orderNames(ids, false, false, true, true) &&
               unpacked.orderNames(expected, false, false, true, true) && ids == expected,
           "Suffix compaction changed hidden-last ordering");
}

static void testListingMemory() {
    testCommonNames();
    testNameOrder();
    testMaskedFilter();
    testListingTimes();
    testListingSizes();
    testListingStrides();
    DirectoryRows ascii;
    ascii.append("a_1.TXT", 1, 0, 0, 0);
    for (int i = 1; i < 128; ++i) {
        const QString query(1, QChar(i));
        const auto name = ascii.at(0).name.toString();
        expect(NameMatch(ascii, query).accepts(0, true) == name.contains(query, Qt::CaseInsensitive),
               "Single-character filter disagreed with Qt");
    }
    DirectoryRows bom;
    bom.append("\xef\xbb\xbf.secret", 0, 0, 0, 0);
    expect(bom.hasHidden() == bom.at(0).name.toString().startsWith('.'), "Visibility disagreed with decoded name");
    Files files;
    Filter proxy(files);
    DirectoryRows listing;
    const QString name = QString::fromUtf8("École/東京/🦉.txt");
    listing.append(name.toUtf8(), 1, 2, 3, 0);
    for (int i = 0; i < 10000; ++i)
        listing.append(QByteArray::number(i), i, 0, 0, 0);
    files.replace(std::move(listing));
    auto first = files.index(0, 0);
    const auto original = first.data().toString();
    expect(original == name && files.rows.at(0).ext() == "txt" &&
               proxy.visible.isSharedWith(proxy.order), "Directory projection copied or corrupted names");
    expect(proxy.inverse.isEmpty(), "Browsing allocated an unused reverse index");
    expect(proxy.mapToSource(proxy.mapFromSource(first)) == first, "Source mapping failed before filtering");
    proxy.filter("東京", false);
    expect(proxy.rowCount() == 1 && proxy.index(0, 0).data() == original &&
               proxy.mapFromSource(first).row() == 0 && !proxy.mapFromSource(files.index(1, 0)).isValid(),
           "Filtering retained an old source mapping");
    proxy.filter("", false);
    proxy.sort(3, Qt::DescendingOrder);
    expect(proxy.index(0, 0).data() == "9999" && proxy.visible.isSharedWith(proxy.order),
           "Projection did not rejoin the sorted order");
    expect(proxy.mapFromSource(files.index(10000, 3)) == proxy.index(0, 3),
           "Sorted source mapping returned an old row or column");
    files.replace({});
    expect(original == name && proxy.order.capacity() == 0 && proxy.visible.capacity() == 0 &&
               proxy.inverse.capacity() == 0, "Empty folder retained a large listing");
    QByteArray partial(25, 0);
    partial += "first.txt";
    partial.append(char(0));
    partial += QByteArray(25, 0) + "unfinished";
    auto decoded = unpack(partial);
    expect(decoded.size() == 1 && decoded.at(0).name == QStringLiteral("first.txt"),
           "Partial listing included a truncated name");
}

static void testRowIcons() {
    FileRow row;
    const auto file = icon("file"), folder = icon("dir", blue);
    // Repeat one key, switch the type, then change geometry and scale
    // without returning to the event loop to clear the cached decoration.
    for (double scale : {1., 2., 1.25, 1.}) {
        QImage actual(360, 100, QImage::Format_ARGB32_Premultiplied);
        actual.setDevicePixelRatio(scale);
        actual.fill(Qt::white);
        QImage reference = actual.copy();
        {
            QPainter out(&actual), expected(&reference);
            int x = 4;
            for (const auto &symbol : {file, file, folder, folder, file}) {
                QRect box(x, 4, x == 100 ? 18 : 22, 28);
                row.drawIcon(&out, box, symbol);
                symbol.paint(&expected, box);
                x += 32;
            }
        }
        expect(actual == reference, "Details view reused an incorrect, scaled or stale icon");
    }
}

static void testThumbnailCopies(const QDir &dir) {
    for (const auto &format : {QByteArray("png"), QByteArray("jpg")}) {
        auto bytes = [&](QColor color) {
            QImage photo(320, 160, QImage::Format_RGB32);
            photo.fill(color);
            QBuffer out;
            expect(out.open(QIODevice::WriteOnly) && photo.save(&out, format.constData()),
                   "Cannot encode thumbnail fixture");
            return out.data();
        };
        auto red = bytes(Qt::red), green = bytes(Qt::green);
        const auto length = qMax(red.size(), green.size());
        red = red.leftJustified(length, '\0');
        green = green.leftJustified(length, '\0');
        auto first = dir.filePath("first." + format);
        auto second = dir.filePath("second." + format);
        auto save = [](const QString &path, const QByteArray &data) {
            QFile file(path);
            expect(file.open(QIODevice::WriteOnly | QIODevice::Truncate) && file.write(data) == data.size(),
                   "Cannot write thumbnail fixture");
        };
        save(first, red);
        save(second, red);
        ThumbnailReuse reuse;
        auto a = readThumbnail(first, format, 128, &reuse, true);
        auto b = readThumbnail(second, format, 128, &reuse, true);
        expect(!a.isNull() && a.cacheKey() == b.cacheKey() && a == readThumbnail(first, format, 128),
               "An identical copy should share the same pixels as the original");
        expect(readThumbnail(second, format, 192, &reuse, true).width() == 192,
               "A copied thumbnail ignored the requested size");
        save(second, green);
        auto changed = readThumbnail(second, format, 192, &reuse, true);
        expect(!changed.isNull() && changed == readThumbnail(second, format, 192) &&
                   changed.pixelColor(0, 0).green() > 240,
               "A same-size edit to an independent file reused a stale thumbnail");
        save(second, QByteArray(length, 'x'));
        expect(readThumbnail(second, format, 192, &reuse, true).isNull(),
               "An invalid copy inherited valid pixels");
        expect(QFile::remove(second) && QFile::link(first, second) &&
                   readThumbnail(second, format, 128, &reuse, true).isNull(),
               "Copy reuse followed a symlink");
        expect(QFile::remove(second) && QFile::remove(first), "Cannot clean up thumbnail fixtures");
    }
}

static void testGrid(const QString &base) {
    QSettings().clear();
    QDir dir(base);
    testThumbnailCopies(dir);
    expect(dir.mkpath("album") && dir.mkpath("other"), "Cannot create albums");
    auto photo = [&](QString path, QSize size, QColor color) {
        QImage image(size, QImage::Format_RGB32);
        image.fill(color);
        expect(image.save(dir.filePath(path)), "Cannot save image");
    };
    photo("album/001.PNG", {640, 320}, Qt::red);
    photo("album/002.png", {320, 640}, Qt::green);
    photo("other/001.PNG", {450, 450}, Qt::blue);
    QFile broken(dir.filePath("album/003.png"));
    expect(broken.open(QFile::WriteOnly), "Cannot create broken image");
    broken.write("invalid");
    broken.close();
    auto original = QFile::encodeName(dir.filePath("album/001.PNG"));
    for (int i = 100; i < 600; ++i) {
        const auto file = dir.filePath(QString("album/%1.png").arg(i));
        expect(::link(original.constData(), QFile::encodeName(file).constData()) == 0,
               "Cannot create album entry");
    }
    ThumbnailReuse linked;
    auto first = readThumbnail(dir.filePath("album/001.PNG"), "png", 96, &linked);
    auto another = readThumbnail(dir.filePath("album/100.png"), "png", 96, &linked);
    expect(!first.isNull() && first.cacheKey() == another.cacheKey(),
           "Hard links decoded separate thumbnails");
    auto larger = readThumbnail(dir.filePath("album/100.png"), "png", 192, &linked);
    expect(larger.width() == 192, "A zoom change reused a smaller thumbnail");
    photo("album/100.png", {630, 315}, Qt::blue);
    auto changed = readThumbnail(dir.filePath("album/001.PNG"), "png", 192, &linked);
    expect(changed.pixelColor(0, 0) == Qt::blue, "A changed target reused an old hard-link thumbnail");
    photo("album/001.PNG", {640, 320}, Qt::red);
    Window w(dir.filePath("album"));
    w.show();
    loaded(w);
    auto thumbs = w.thumbnails;
    expect(!w.zoomBar->isVisible() && !thumbs->running && thumbs->cache.isEmpty(),
           "Details triggered image decodes");
    w.view(true);
    auto preview = [&](int row) -> QImage {
        auto source = w.sorted.mapToSource(w.sorted.index(row, 0));
        auto item = thumbs->cache.object(source.row());
        return item ? item->image : QImage{};
    };
    auto ready = [&](int row) {
        expect(QTest::qWaitFor(
                   [&] {
                       return !preview(row).isNull() && thumbs->running == 0 && thumbs->requested.isEmpty();
                   },
                   5000),
               "Visible image not loaded");
    };
    ready(0);
    expect(thumbs->cache.size() < 100 && w.zoomBar->isVisible(), "Grid decoded offscreen items");
    expect(preview(0).width() == 2 * preview(0).height() && preview(1).height() == 2 * preview(1).width(),
           "Thumbnail aspect ratio changed");
    expect(thumbs->cache.contains(w.sorted.mapToSource(w.sorted.index(2, 0)).row()) && preview(2).isNull(),
           "Broken image did not fall back to an icon");
    auto rect = w.grid->visualRect(w.sorted.index(0, 0));
    auto surface = qobject_cast<QOpenGLWidget *>(w.grid->viewport());
    expect(bool(surface) == Acceleration::graphics(), "Unexpected grid renderer");
    auto rendered = surface ? surface->grabFramebuffer().copy(rect) : w.grid->viewport()->grab(rect).toImage();
    expect(rendered.pixelColor(rendered.rect().center()) == QColor(Qt::red), "Grid did not paint image");
    QTest::mouseClick(w.grid->viewport(), Qt::LeftButton, Qt::NoModifier, rect.center());
    w.zoomIn->click();
    expect(w.grid->iconSize().width() == 128 && w.selection() == QStringList{"001.PNG"},
           "Zoom button lost selection");
    QTest::keyClick(w.grid, Qt::Key_Plus, Qt::ControlModifier);
    expect(w.grid->iconSize().width() == 160, "Zoom shortcut failed");
    QTest::keyClick(w.grid, Qt::Key_0, Qt::ControlModifier);
    expect(w.grid->iconSize().width() == defaultGridSize, "Reset failed");
    auto viewport = w.grid->viewport();
    QWheelEvent wheel({10, 10}, viewport->mapToGlobal(QPoint(10, 10)), {}, {0, 120}, Qt::NoButton,
                      Qt::ControlModifier, Qt::NoScrollPhase, false);
    QApplication::sendEvent(viewport, &wheel);
    expect(w.grid->iconSize().width() == 128, "Ctrl+wheel failed");
    QTimer::singleShot(0, [&] {
        auto menu = qobject_cast<QMenu *>(QApplication::activePopupWidget());
        expect(menu, "Grid size menu missing");
        for (auto action : menu->actions())
            if (action->text() == "256 px")
                action->trigger();
        menu->close();
    });
    w.zoomLabel->click();
    expect(w.grid->iconSize().width() == 256 && !w.zoomIn->isEnabled(), "Size menu failed");
    expect(QTest::qWaitFor([&] { return preview(0).width() >= 256; }, 3000),
           "Thumbnail stayed low resolution");
    if (w.grid->devicePixelRatioF() == 1)
        expect(thumbs->cache.maxCost() <= 12 * 1024, "Excessive normal-DPI cache budget");
    w.view(false);
    expect(thumbs->cache.isEmpty() && thumbs->waiting.isEmpty() && !thumbs->reuse,
           "Details retained grid images");
    w.view(true);
    w.grid->scrollToBottom();
    ready(w.sorted.rowCount() - 1);
    edit(w, [](QWidget *dlg) { dlg->findChild<QCheckBox *>("gridThumbnails")->click(); });
    expect(!thumbs->enabled && thumbs->cache.isEmpty(), "Thumbnail toggle did not clear previews");
    edit(w, [](QWidget *dlg) { dlg->findChild<QCheckBox *>("gridThumbnails")->click(); });
    w.grid->scrollToTop();
    w.grid->viewport()->repaint();
    // A composited viewport can defer painting until the next frame.
    if (Acceleration::graphics())
        expect(QTest::qWaitFor([&] { return thumbs->running || !thumbs->cache.isEmpty(); }),
               "Grid did not request decodes");
    else
        expect(thumbs->running > 0, "No thumbnail job started");
    expect(thumbs->running <= 2, "Unexpected number of concurrent decoders");
    w.view(false);
    expect(QTest::qWaitFor([&] { return !thumbs->running; }) && thumbs->cache.isEmpty(),
           "Late thumbnails repopulated an inactive grid");
    w.view(true);
    w.grid->viewport()->repaint();
    w.navigate(dir.filePath("other"));
    loaded(w);
    ready(0);
    expect(preview(0).pixelColor(0, 0) == QColor(Qt::blue) && thumbs->cache.size() == 1,
           "Stale thumbnail crossed folders");
    expect(dir.mkpath("copies"), "Cannot create copy fixture");
    for (int i = 0; i < 3; ++i)
        expect(QFile::copy(dir.filePath("other/001.PNG"), dir.filePath(QString("copies/%1.png").arg(i))),
               "Cannot copy image");
    w.navigate(dir.filePath("copies"));
    loaded(w);
    ready(2);
    expect(!preview(0).isNull() && preview(0).cacheKey() == preview(1).cacheKey() &&
               preview(1).cacheKey() == preview(2).cacheKey(),
           "Visible copies kept separate grid images");
    w.close();
    Window again(dir.filePath("other"));
    expect(again.grid->iconSize().width() == 256 && again.active() == again.grid,
           "Grid size or view was not saved");
    loaded(again);
    again.close();
    puts("Grid rendering, zoom, lazy loading, fallback and invalidation passed");
}

int main(int argc, char **argv) {
    // The window launches itself with worker flags. Delegate those to the real Blood executable.
    const bool storage = argc == 2 && QByteArray(argv[1]) == "--test-storage";
    const bool rendering = argc == 2 && QByteArray(argv[1]) == "--test-rendering";
    const bool media = argc == 2 && QByteArray(argv[1]) == "--test-media";
    if (argc > 1 && !storage && !media && !rendering) {
        execv("build/bloodfile", argv);
        return 1;
    }
    QTemporaryDir root;
    expect(root.isValid(), "Missing temporary directory");
    for (const auto &name : {"HOME", "XDG_CONFIG_HOME", "XDG_CACHE_HOME", "XDG_DATA_HOME", "XDG_STATE_HOME"})
        qputenv(name, root.path().toUtf8());
    QApplication app(argc, argv);
    app.setApplicationName("Bloodfile");
    app.setApplicationDisplayName("Portiko");
    app.setOrganizationName("Bloodfile");
    app.setQuitOnLastWindowClosed(false);
    syncColors(app.palette());
    const auto originalPalette = app.palette();
    QDir dir(root.filePath("files"));
    expect(dir.mkpath("subfolder"), "Cannot make test folder");
    for (auto name : {"file10.md", "file2.md", ".secret"}) {
        QFile f(dir.filePath(name));
        expect(f.open(QIODevice::WriteOnly), "Cannot make test files");
        f.write("# Title\n\n");
        f.write(QByteArray("A paragraph.\n\n").repeated(90));
    }
    if (rendering) {
        std::setlocale(LC_NUMERIC, "C");
        testGrid(root.path());
        QSettings().clear();
        testMedia(dir.path());
        return 0;
    }
    if (media) {
        std::setlocale(LC_NUMERIC, "C");
        testMedia(dir.path());
        return 0;
    }
    if (storage) {
        testStorage(dir.path());
        return 0;
    }
    testDesktopCache(root.path());
    testRevisit();
    testSearchIndex();
    QSettings().clear();
    Window w(dir.path());
    w.show();
    loaded(w);
    expect(w.sorted.rowCount() == 3 && w.list->isColumnHidden(5), "Wrong default visibility");
    expect(!w.preview, "Unused inspector initialized at startup");
    {
        QAbstractItemModelTester tester(&w.sorted, QAbstractItemModelTester::FailureReportingMode::Fatal);
        expect(w.selectNames({"file10.md", "file2.md"}), "Cannot select files for filtering");
        w.filter->setFocus();
        QApplication::processEvents();
        expect(!w.clearFilter->isVisible() && w.sorted.rowCount() == 3,
               "Focusing an empty filter changed its contents");
        w.list->setFocus();
        w.filter->setFocus();
        QTest::keyClicks(w.filter, "E2.");
        QApplication::processEvents();
        expect(w.sorted.rowCount() == 1 && w.selection() == QStringList{"file2.md"},
               "Case-insensitive filter lost the matching selection");
        expect(w.clearFilter->isVisible(), "Filter clear action missing");
        w.clearFilter->trigger();
        expect(w.filter->text().isEmpty() && !w.clearFilter->isVisible(), "Filter did not clear");
        w.list->setFocus();
        QPersistentModelIndex current(w.list->selectionModel()->selectedRows().first());
        w.list->sortByColumn(0, Qt::DescendingOrder);
        expect(current.data() == "file2.md" && w.selection() == QStringList{"file2.md"} &&
                   w.sorted.index(0, 0).data() == "subfolder",
               "Reverse sort changed a persistent index or selection");
        w.list->sortByColumn(0, Qt::AscendingOrder);
        w.toggleHidden();
        expect(current.isValid() && current.data() == "file2.md" && w.selection() == QStringList{"file2.md"},
               "Showing a contiguous dotfile range reset the visible selection");
        expect(!w.scanner && w.sorted.rowCount() == 4 && w.selectNames({".secret", "file10.md"}),
               "Visibility toggle reread a clean directory or missed dotfiles");
        w.toggleHidden();
        expect(!w.scanner && w.sorted.rowCount() == 3 && w.selection() == QStringList{"file10.md"},
               "Hidden row remained selected or a visible selection was dropped");
        QFile newFile(dir.filePath(".new"));
        expect(newFile.open(QFile::WriteOnly), "Cannot create hidden file");
        newFile.close();
        expect(QTest::qWaitFor([&] { return w.reload.isActive(); }), "Directory change was missed");
        w.toggleHidden();
        loaded(w);
        expect(w.sorted.rowCount() == 5 && w.selection() == QStringList{"file10.md"},
               "Pending directory change lost a file or selection");
        w.toggleHidden();
        expect(newFile.remove(), "Cannot remove hidden file");
        w.list->clearSelection();
    }
    {
        const auto sibling = root.filePath("data & notes");
        expect(QDir().mkpath(sibling), "Cannot create sibling folder");
        auto last = w.crumbButtons.last();
        w.navigate(sibling);
        loaded(w);
        expect(w.crumbButtons.last() == last && last->accessibleName() == sibling,
               "Reused breadcrumb has a stale destination");
        w.travel(-1);
        loaded(w);
        expect(w.path == dir.path() && last->accessibleName() == dir.path() && w.sorted.rowCount() == 3,
               "Back navigation showed the wrong directory");
        expect(!w.back->isEnabled() && w.forward->isEnabled(), "Incorrect history controls after Back");
        w.forward->click();
        loaded(w);
        expect(w.path == sibling && w.back->isEnabled() && !w.forward->isEnabled(),
               "Forward did not return to the last folder");
        w.back->click();
        loaded(w);
        last->click();
        expect(w.location->text() == dir.path() && w.address->currentWidget() == w.location,
               "Current breadcrumb lost location editing");
        w.active()->setFocus();
    }
    edit(
        w,
        [](QWidget *dlg) {
            dlg->findChild<QComboBox *>("theme")->setCurrentIndex(1);
            dlg->findChild<QCheckBox *>("dense")->click();
        },
        false);
    expect(app.palette() == originalPalette && !w.prefs.contains("theme") && !w.prefs.contains("dense"),
           "Cancel wrote settings");
    edit(w, [](QWidget *dlg) {
        for (auto id : {"fullTitle", "editablePath", "hidden", "hiddenLast", "natural", "createdColumn",
                        "pane", "dense"})
            dlg->findChild<QCheckBox *>(id)->click();
        dlg->findChild<QComboBox *>("startup")->setCurrentIndex(2);
        dlg->findChild<QComboBox *>("singleClick")->setCurrentIndex(1);
        dlg->findChild<QComboBox *>("iconSize")->setCurrentIndex(2);
        auto gpu = dlg->findChild<QComboBox *>("acceleration");
        expect(gpu && gpu->currentData() == "auto" && gpu->count() == 4, "GPU default missing");
        gpu->setCurrentIndex(gpu->findData("off"));
    });
    loaded(w);
    expect(w.prefs.value("acceleration") == "off", "Software rendering setting not saved");
    expect(w.grid->iconSize().width() == 72 && w.singleClick && w.address->currentIndex() == 1 &&
               w.windowTitle().startsWith(dir.path()) && !w.list->isColumnHidden(5) &&
               w.list->verticalHeader()->defaultSectionSize() == qMax(22, w.fontMetrics().height()) + 3,
           "Settings not applied");
    expect(w.sorted.rowCount() == 4 && w.sorted.index(1, 0).data() == "file2.md" &&
               w.sorted.index(3, 0).data() == ".secret",
           "Natural or hidden sorting failed");
    w.selectNames({"file2.md"});
    expect(QTest::qWaitFor([&] { return w.preview->rendered->isVisible() && !w.preview->worker; }, 4000),
           "Inspector did not render");
    auto scroll = w.preview->rendered->verticalScrollBar();
    scroll->setValue(35);
    edit(w, [](QWidget *dlg) { dlg->findChild<QComboBox *>("theme")->setCurrentIndex(1); });
    expect(lightTheme && w.selection() == QStringList{"file2.md"} && scroll->value() == 35 &&
               w.preview->rendered->isVisible(),
           "Theme switch reset the document or selection");
    w.preview->wordWrap->click();
    expect(!w.prefs.value("inspectorWordWrap", true).toBool(), "Word wrap preference was not saved");
    // A real right-click should preserve a group and clear it over the background.
    w.selectNames({"file2.md", "file10.md"});
    auto menuAt = [&](QPoint pt, int count, QString action) {
        QTimer::singleShot(0, [&] {
            auto menu = qobject_cast<QMenu *>(QApplication::activePopupWidget());
            expect(menu && w.selection().size() == count, "Wrong menu target");
            bool found = false, hasManager = false;
            for (auto entry : menu->actions()) {
                expect(count == 1 || !entry->text().contains("Rename", Qt::CaseInsensitive),
                       "Rename offered without a single selected item");
                found |= entry->text().startsWith(action);
                hasManager |= entry->text().startsWith("Extensions");
            }
            expect(found, "Missing context action");
            expect(hasManager == (count == 0), "Extensions manager should appear only on the background");
            menu->close();
        });
        QContextMenuEvent event(QContextMenuEvent::Mouse, pt, w.list->viewport()->mapToGlobal(pt));
        QApplication::sendEvent(w.list->viewport(), &event);
    };
    menuAt(w.list->visualRect(w.sorted.index(1, 0)).center(), 2, "Move to Trash");
    menuAt(w.list->visualRect(w.sorted.index(0, 0)).center(), 1, "Open in New Tab");
    menuAt(w.list->visualRect(w.sorted.index(1, 0)).center(), 1, "Open With");
    menuAt(QPoint(5, 240), 0, "Create New");
    // Click the icon. The filename itself is the inline rename target.
    auto cell = w.list->visualRect(w.sorted.index(0, 0));
    auto folder = QPoint(cell.left() + 21, cell.center().y());
    QTest::mouseClick(w.list->viewport(), Qt::LeftButton, Qt::ControlModifier, folder);
    expect(w.path == dir.path(), "Ctrl-click navigated");
    QTest::mouseClick(w.list->viewport(), Qt::LeftButton, Qt::NoModifier, folder);
    loaded(w);
    expect(w.path == dir.filePath("subfolder"), "Single click failed");
    w.addTab(dir.path());
    loaded(w);
    w.list->sortByColumn(5, Qt::DescendingOrder);
    w.close();
    Window next({});
    expect(!next.preview->wordWrap->isChecked() &&
               next.preview->rendered->lineWrapMode() == QTextEdit::NoWrap,
           "Word wrap preference was not restored");
    next.show();
    loaded(next);
    expect(next.tabs->count() == 2 && next.path == dir.path() && next.tabs->currentIndex() == 1 &&
               next.sorted.sortColumn() == 5 && next.sorted.sortOrder() == Qt::DescendingOrder,
           "Session restore failed");
    expect(next.sorted.index(0, 0).data() == "subfolder" && next.sorted.index(3, 0).data() == ".secret",
           "Descending sort reversed folder or hidden priority");
    Window explicitFolder(dir.filePath("subfolder"));
    loaded(explicitFolder);
    expect(explicitFolder.pages.size() == 1 && explicitFolder.path == dir.filePath("subfolder"),
           "Explicit path ignored");
    explicitFolder.close();
    edit(next, [&](QWidget *dlg) {
        dlg->findChild<QComboBox *>("startup")->setCurrentIndex(1);
        dlg->findChild<QLineEdit *>("startFolder")->setText(dir.path());
        dlg->findChild<QComboBox *>("theme")->setCurrentIndex(0);
    });
    next.close();
    Window custom({});
    loaded(custom);
    expect(!lightTheme && custom.path == dir.path() && !custom.prefs.contains("session/folders"),
           "Custom startup or forgetting session failed");
    custom.close();
    testDesign(root.path());
    testRecentStore(root.path());
    testRecentFiles(root.path());
    testExtensions(root.path());
    testBundled(root.path());
    testListingMemory();
    testRowIcons();
    testGrid(root.path());
    testRename(root.path());
    testSidebar(root.path());
    puts("Preferences, preview retention, context menus, single click and tab restoration passed");
}
