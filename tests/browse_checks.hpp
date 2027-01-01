static void testRevisit() {
    QTemporaryDir root;
    QDir dir(root.path());
    expect(dir.mkpath("second"), "Cannot make cache test folder");
    QFile file(dir.filePath("sample"));
    expect(file.open(QIODevice::WriteOnly) && file.write("1") == 1, "Cannot create sample");
    file.close();
    Window w(dir.path());
    w.show();
    loaded(w);
    auto away = [&] {
        w.navigate(dir.filePath("second"));
        loaded(w);
    };
    away();
    w.navigate(dir.path());
    expect(!w.scanner && w.sorted.rowCount() == 2, "Unmodified revisit started another scan");
    w.revealAfterNavigation("sample");
    expect(w.selection() == QStringList{"sample"}, "Cached reveal lost selection");
    away();
    expect(file.open(QIODevice::Append) && file.write("2") == 1, "Cannot update sample");
    file.close();
    w.navigate(dir.path());
    expect(w.scanner, "File write failed to invalidate cache");
    loaded(w);
    expect(w.files.rows.at(w.sorted.order.last()).size == 2, "Stale file size");
    away();
    expect(file.remove(), "Cannot delete sample");
    w.navigate(dir.path());
    loaded(w);
    expect(w.sorted.rowCount() == 1, "Stale deleted item");
    w.load(true);
    expect(w.scanner, "Explicit refresh reused cached data");
    loaded(w);
    w.close();
}
