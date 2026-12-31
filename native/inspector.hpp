#pragma once
#include "source.hpp"

// Only shipped renderers can run automatically. The user action directory
// remains opt-in per invocation, even if it contains a matching manifest.
struct InspectorExtension {
    QString name, program, setting;
    QStringList extensions;

    static QList<InspectorExtension> bundled() {
        QDir dir(QCoreApplication::applicationDirPath() + "/plugins/inspectors");
        QList<InspectorExtension> items;
        for (const auto &manifest : dir.entryInfoList({"*.json"}, QDir::Files | QDir::NoSymLinks)) {
            QFile input(manifest.filePath());
            QFileInfo exe(dir.filePath(manifest.completeBaseName()));
            if (!exe.isFile() || exe.isSymLink() || !exe.isExecutable() || !input.open(QIODevice::ReadOnly))
                continue;
            auto obj = QJsonDocument::fromJson(input.read(8192)).object();
            if (obj["version"].toInt() != 1 || obj["name"].toString().isEmpty())
                continue;
            items.append({obj["name"].toString(), exe.filePath(), "inspectors/" + exe.fileName(),
                          obj["extensions"].toVariant().toStringList()});
        }
        return items;
    }
};

// The inspector is a read-only document, with no network, file or link handlers.
struct InspectorDocument : QTextDocument {
    using QTextDocument::QTextDocument;
    QVariant loadResource(int, const QUrl &) override {
        QImage empty(1, 1, QImage::Format_ARGB32);
        empty.fill(Qt::transparent);
        return empty;
    }
};

struct DocumentView : QWidget {
    SourceView *source = new SourceView;
    QTextEdit *rendered = new QTextEdit;
    QStackedWidget *pages = new QStackedWidget;
    QWidget *toolbar = new QWidget;
    QCheckBox *wordWrap = new QCheckBox("Word wrap");
    QLabel *notice = new QLabel;
    QPushButton *showPreview = new QPushButton("Preview"), *showSource = new QPushButton("Source");
    QProcess *worker = nullptr;
    QString fragment;
    static constexpr int MaxText = 128 * 1024;
    static constexpr int MaxHtml = 1024 * 1024;

    DocumentView() {
        auto layout = new QVBoxLayout(this);
        layout->setContentsMargins(0, 0, 0, 0);
        auto line = new QHBoxLayout(toolbar);
        line->setContentsMargins(0, 0, 0, 0);
        for (auto button : {showPreview, showSource}) {
            line->addWidget(button);
            button->setCheckable(true);
            button->setCursor(Qt::PointingHandCursor);
            button->setStyleSheet("font-size:12px;font-weight:600;");
            connect(button, &QPushButton::clicked, this, [this, button] { select(button == showSource); });
        }
        layout->addWidget(toolbar);
        layout->addWidget(pages, 1);
        pages->addWidget(rendered);
        pages->addWidget(source);
        source->setReadOnly(true);
        source->setAccessibleName("Source");
        setObjectName("docView");
        toolbar->setObjectName("docTools");
        rendered->setAccessibleName("Rendered preview");
        rendered->setDocument(new InspectorDocument(rendered));
        rendered->setReadOnly(true);
        rendered->setTextInteractionFlags(Qt::TextSelectableByKeyboard | Qt::TextSelectableByMouse);
        wordWrap->setObjectName("wordWrap");
        wordWrap->setCursor(Qt::PointingHandCursor);
        wordWrap->setToolTip("Fit long lines to the inspector width");
        layout->addWidget(wordWrap, 0, Qt::AlignLeft);
        connect(wordWrap, &QCheckBox::toggled, this, [this](bool wrap) {
            source->setLineWrapMode(wrap ? QPlainTextEdit::WidgetWidth : QPlainTextEdit::NoWrap);
            rendered->setLineWrapMode(wrap ? QTextEdit::WidgetWidth : QTextEdit::NoWrap);
        });
        wordWrap->setChecked(true);
        setTheme(false);
        notice->setObjectName("small");
        notice->setWordWrap(true);
        layout->addWidget(notice);
        clear();
    }

    void setTheme(bool light) {
        source->colors->light = light;
        source->colors->rehighlight();
        source->numbers->update();
        static const QString rules = R"(
            h1,h2,h3,h4,h5,h6 { color:%1; margin-top:14px; margin-bottom:7px; }
            h1 { font-size:21px; } h2 { font-size:18px; } h3 { font-size:16px; }
            p,li { line-height:135%; margin-top:4px; margin-bottom:7px; }
            a { color:%2; text-decoration:underline; }
            blockquote { margin-left:12px; margin-right:4px; color:%3; }
            code,pre { font-family:monospace; font-size:12px; color:%4; background-color:%5; }
            pre { white-space:pre-wrap; margin-top:8px; margin-bottom:10px; }
            table { border-collapse:collapse; margin-top:6px; margin-bottom:8px; }
            th,td { border:1px solid %6; } th { background:%7; color:%8; }
            del { text-decoration:line-through; }
        )";
        rendered->setStyleSheet(
            light ? "QTextEdit {background:#ffffff; border:1px solid #d4dfea; padding:6px;}"
                  : "QTextEdit {background:#161c25; border:1px solid #2a3341; padding:6px;}");
        rendered->document()->setDefaultStyleSheet(
            light ? rules.arg("#122138", "#006d60", "#50637c", "#006a60", "#edf3f7", "#c9d6e2", "#e2f4f0",
                              "#07574e")
                  : rules.arg("#eef4ff", "#72dfcb", "#a1b7d4", "#9de8d8", "#10151c", "#39485c", "#20343a",
                              "#8be6d6"));
        // QTextDocument only applies style rules when importing the fragment.
        if (!fragment.isEmpty()) {
            auto scroll = rendered->verticalScrollBar();
            int pos = scroll->value();
            rendered->setHtml(fragment);
            scroll->setValue(pos);
        }
    }

    void select(bool raw) {
        pages->setCurrentWidget(raw ? static_cast<QWidget *>(source) : rendered);
        showSource->setChecked(raw);
        showPreview->setChecked(!raw);
    }

    void clear() {
        if (auto p = std::exchange(worker, nullptr)) {
            p->disconnect(this);
            connect(p, &QProcess::finished, p, &QObject::deleteLater);
            if (p->state() == QProcess::NotRunning)
                p->deleteLater();
            else
                p->kill();
        }
        source->clear();
        fragment.clear();
        rendered->clear();
        toolbar->hide();
        notice->hide();
        hide();
    }

    void present(const QString &text, const QString &program, bool truncated, QString ext = {}) {
        clear();
        source->setLanguage(ext);
        source->setPlainText(text);
        select(true);
        show();
        if (truncated) {
            notice->setText(QString("First %1 KiB shown").arg(program.isEmpty() ? 32 : MaxText / 1024));
            notice->show();
        }
        if (program.isEmpty() || text.isEmpty())
            return;
        auto p = worker = new QProcess(this);
        auto failed = [this, p] {
            if (worker != p)
                return;
            worker = nullptr;
            notice->setText("Preview unavailable. Showing source.");
            notice->show();
            p->deleteLater();
        };
        connect(p, &QProcess::errorOccurred, this, [failed](auto e) {
            if (e == QProcess::FailedToStart)
                failed();
        });
        connect(p, &QProcess::readyReadStandardOutput, this, [p] {
            if (p->bytesAvailable() > MaxHtml)
                p->kill();
        });
        connect(p, &QProcess::finished, this, [this, p, failed](int code, QProcess::ExitStatus status) {
            if (worker != p)
                return;
            if (code || status != QProcess::NormalExit || p->bytesAvailable() > MaxHtml) {
                failed();
                return;
            }
            auto html = p->readAllStandardOutput();
            if (html.trimmed().isEmpty()) {
                failed();
                return;
            }
            worker = nullptr;
            p->deleteLater();
            fragment = QString::fromUtf8(html);
            rendered->setHtml(fragment);
            rendered->verticalScrollBar()->setValue(0);
            toolbar->show();
            select(false);
        });
        QTimer::singleShot(2500, p, [p] {
            if (p->state() != QProcess::NotRunning)
                p->kill();
        });
        p->start(program, QStringList{});
        p->write(text.toUtf8());
        p->closeWriteChannel();
    }
};

// Scale from the decoded page as the inspector splitter moves.
struct Paper : QWidget {
    QImage image;
    bool document = false;
    Paper() {
        setMinimumHeight(106);
        setObjectName("paper");
    }
    void present(const QImage &next, bool pdf) {
        image = next;
        document = pdf;
        show();
        update();
    }
    void paintEvent(QPaintEvent *) override {
        if (image.isNull())
            return;
        const auto area = rect().adjusted(12, 8, -12, -12);
        auto size = image.size().scaled(area.size(), Qt::KeepAspectRatio);
        QRect target({0, 0}, size);
        target.moveCenter(area.center());
        QPainter painter(this);
        painter.setRenderHint(QPainter::SmoothPixmapTransform);
        if (document) {
            painter.setPen(Qt::NoPen);
            painter.setBrush(QColor(0, 0, 0, 6));
            for (int i = 10; i > 0; --i)
                painter.drawRoundedRect(target.adjusted(-i, -i + 3, i, i + 3), i, i);
        }
        painter.drawImage(target, image);
    }
};
