// Window methods. The authoritative search is either the Blood scanner or
// the complete, watched index it returned during a previous query.
std::shared_ptr<SearchIndex> searchIndex;
std::shared_ptr<std::atomic_bool> searching;

void cancelSearch() {
    if (searching) {
        searching->store(true);
        searching.reset();
    }
}
bool tryIndex(int gen, int scroll) {
    if (!searchIndex || searchIndex->root != path || searchIndex->hidden != hidden || !searchIndex->valid())
        return false;
    searching = std::make_shared<std::atomic_bool>(false);
    auto work = new QFutureWatcher<std::optional<DirectoryRows>>(this);
    connect(work, &QFutureWatcherBase::finished, this, [this, gen, scroll, work] {
        work->deleteLater();
        if (generation != gen)
            return;
        searching.reset();
        auto rows = work->result();
        if (!rows || !searchIndex || !searchIndex->valid()) {
            searchIndex.reset();
            scanFolder(false, scroll, gen);
            return;
        }
        publishListing(std::move(*rows), scroll);
        gitDelay.start();
    });
    work->setFuture(QtConcurrent::run(
        [index = searchIndex, query = search, cancel = searching] { return index->find(query, *cancel); }));
    return true;
}
void previewSearch(int gen) {
    const auto exe = Baloo::executable(search);
    if (exe.isEmpty())
        return;
    auto work = new QFutureWatcher<DirectoryRows>(this);
    connect(work, &QFutureWatcherBase::finished, this, [this, gen, work] {
        work->deleteLater();
        if (gen != generation || !scanner || !files.rows.isEmpty() || work->result().isEmpty())
            return;
        files.replace(work->result());
        counts();
        say("Reading…");
    });
    work->setFuture(QtConcurrent::run([exe, root = path, query = search, dots = hidden] {
        return Baloo::preview(exe, root, query, dots);
    }));
}
