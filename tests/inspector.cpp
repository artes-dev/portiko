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
    view.resize(260, 400);
    const auto line = QString("long line ").repeated(15) + QString(80, 'x');
    view.present(line, {}, false);
    QCoreApplication::processEvents();
    expect(view.wordWrap->isVisible() && view.wordWrap->isChecked() &&
               !view.source->horizontalScrollBar()->maximum(),
           "Plain text should wrap by default");
    view.wordWrap->click();
    QCoreApplication::processEvents();
    expect(view.source->horizontalScrollBar()->maximum() > 0 && view.source->toPlainText() == line,
           "Unwrapped text should scroll horizontally without changing the text");
    const auto markdown = line + "\n\n```\n" + line + "\n```";
    view.present(markdown, program, false);
    awaitResult(view);
    QCoreApplication::processEvents();
    expect(view.rendered->isVisible() && view.rendered->horizontalScrollBar()->maximum() > 0,
           "Markdown ignored disabled wrapping");
    view.wordWrap->click();
    QCoreApplication::processEvents();
    expect(!view.rendered->horizontalScrollBar()->maximum(), "Markdown or code block did not wrap");
    view.showSource->click();
    QCoreApplication::processEvents();
    expect(!view.source->horizontalScrollBar()->maximum() && view.source->toPlainText() == markdown,
           "Markdown source did not inherit wrap setting");
    view.clear();
    expect(!view.wordWrap->isVisible(), "Wrap checkbox visible without a text preview");
    qInfo("Inspector checks passed");
}
