// Compile this same workload against each revision's native/listing.hpp.
#include <QtCore>
#include "listing.hpp"
#include <cstdio>
#include <sys/resource.h>

template<class Rows> bool pack(Rows &records) {
    if constexpr (requires { records.packNames(); })
        return records.packNames();
    return false;
}

int main(int argc, char **argv) {
    const bool publish = argc == 3 && QByteArrayView(argv[2]) == "--publish";
    if (argc != 2 && !publish)
        return 1;
    const QByteArray profile(argv[1]);
    const bool mixed = profile == "mixed";
    if (profile != "shared" && profile != "created" && profile != "distinct" && !mixed)
        return 1;

    constexpr int n = 1000000;
    const bool shared = profile == "shared", distinct = profile == "distinct";
    auto metadata = [&](quint32 i) -> std::array<quint64, 3> {
        if (mixed)
            return {(i * 104729u) % 10000019u, 1700000000 + (i * 100003u) % 86401u,
                    1600000000 + (i * 7919u) % 36001u};
        return {i, 10000000 + (shared ? 0 : i), 10000001 + (distinct ? 3 * i : 0)};
    };
    DirectoryRows records;
    records.reserve(48LL * n);
    QElapsedTimer timer;
    timer.start();
    for (int i = 0; i < n; i++) {
        // Keep the original permutation. The mixed control varies both
        // the name lengths and the differences between adjacent records.
        const auto name = QByteArray::number((qint64(i) * 7919) % n + 10000000) +
                          (mixed && i % 3 ? ".archive.tar.gz" : ".txt");
        auto [size, mod, creation] = metadata(i);
        records.append(name, size, mod, creation, 0);
    }
    double built = timer.nsecsElapsed() * 1e-6;
    timer.restart();
    const bool packed = publish && pack(records);
    double packing = timer.nsecsElapsed() * 1e-6;
    timer.restart();
    QVector<int> ids(n);
    std::iota(ids.begin(), ids.end(), 0);
    if (!records.orderNames(ids, false, true, false, true))
        return 2;
    double sorted = timer.nsecsElapsed() * 1e-6;
    timer.restart();
    quint64 checksum = 0;
    for (int i : std::as_const(ids)) {
        const auto r = records.at(i);
        auto [size, mod, creation] = metadata(i);
        if (r.modified != mod || r.created != creation || r.size != size)
            return 3;
        checksum += r.modified + r.created + r.size;
    }
    double read = timer.nsecsElapsed() * 1e-6;
    rusage ru;
    if (getrusage(RUSAGE_SELF, &ru) != 0)
        return 4;
    if (publish) {
        QFile usage("/proc/self/smaps_rollup");
        if (!usage.open(QIODevice::ReadOnly))
            return 5;
        int rss = 0;
        for (const auto &line : usage.readAll().split('\n'))
            if (line.startsWith("Rss:"))
                rss = line.simplified().split(' ').at(1).toInt();
        if (!rss)
            return 6;
        // Verify every complete filename outside the measured region. All
        // numeric portions have eight digits and should sort in numeric order.
        for (int pos = 0; pos < n; ++pos) {
            const auto i = ids.at(pos);
            const auto expected = QString::number(10000000 + pos) +
                                  (mixed && i % 3 ? ".archive.tar.gz" : ".txt");
            if (records.at(i).name.toString() != expected)
                return 7;
        }
        printf("%d,%.3f,%d,", int(packed), packing, rss);
    }
    printf("%.3f,%.3f,%.3f,%ld,%llu\n", built, sorted, read, ru.ru_maxrss, (unsigned long long)checksum);
}
