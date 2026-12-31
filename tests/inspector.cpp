#include <QtWidgets>
#include "../native/inspector.hpp"

static void expect(bool ok, const char *message) {
    if (!ok)
        qFatal("%s", message);
}

static void awaitResult(DocumentView &view) {
    QElapsedTimer t;
    t.start();
    while (view.worker && t.elapsed() < 4000)
        QCoreApplication::processEvents(QEventLoop::AllEvents, 30);
    expect(!view.worker, "renderer timeout");
}

int main(int argc, char **argv) {
    QApplication app(argc, argv);
    auto extensions = InspectorExtension::bundled();
    QString program;
    for (auto &ext : extensions)
        if (ext.extensions.contains("md") && ext.extensions.contains("markdown"))
            program = ext.program;
    expect(!program.isEmpty(), "Markdown plugin missing");
    DocumentView view;
    QString doc = "# Inspector\n\n**Markdown**\n\n![Logo](file.png)";
    view.present(doc, program, false);
    awaitResult(view);
    expect(view.rendered->isVisible() && view.toolbar->isVisible(), "preview unavailable");
    expect(view.rendered->document()->firstBlock().blockFormat().headingLevel() == 1, "missing heading");
    expect(view.rendered->toPlainText().contains("[Image: Logo]"), "image not replaced");
    view.showSource->click();
    expect(view.source->isVisible() && view.source->toPlainText() == doc, "source mismatch");
    view.showPreview->click();
    expect(view.rendered->isVisible(), "cannot return to preview");
    view.present("# First", program, false);
    view.present("# Second", program, true);
    awaitResult(view);
    expect(view.rendered->toPlainText().trimmed() == "Second" && view.notice->isVisible(),
           "stale renderer");
    view.present("# Plain", {}, false);
    expect(view.source->isVisible() && view.toolbar->isHidden() && view.notice->isHidden(),
           "plain fallback");
    view.present(doc, program + ".missing", false);
    awaitResult(view);
    expect(view.source->toPlainText() == doc && view.notice->isVisible(), "failed renderer lost source");
    qInfo("Inspector checks passed");
}
