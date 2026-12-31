#pragma once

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
    QPlainTextEdit *source = new QPlainTextEdit;
    QTextEdit *rendered = new QTextEdit;
    QStackedWidget *pages = new QStackedWidget;
    QWidget *toolbar = new QWidget;
    QLabel *notice = new QLabel;
    QPushButton *showPreview = new QPushButton("Preview"), *showSource = new QPushButton("Source");
    QProcess *worker = nullptr;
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
        source->setStyleSheet("font-family:monospace;font-size:12px;");
        rendered->setAccessibleName("Rendered preview");
        rendered->setDocument(new InspectorDocument(rendered));
        rendered->setReadOnly(true);
        rendered->setTextInteractionFlags(Qt::TextSelectableByKeyboard | Qt::TextSelectableByMouse);
        rendered->setStyleSheet("QTextEdit {background:#161c25; border:1px solid #2a3341; padding:6px;}");
        rendered->document()->setDefaultStyleSheet(R"(
            h1,h2,h3,h4,h5,h6 { color:#eef4ff; margin-top:14px; margin-bottom:7px; }
            h1 { font-size:21px; } h2 { font-size:18px; } h3 { font-size:16px; }
            p,li { line-height:135%; margin-top:4px; margin-bottom:7px; }
            a { color:#72dfcb; text-decoration:underline; }
            blockquote { margin-left:12px; margin-right:4px; color:#a1b7d4; }
            code,pre { font-family:monospace; font-size:12px; color:#9de8d8; background-color:#10151c; }
            pre { margin-top:8px; margin-bottom:10px; }
            table { border-collapse:collapse; margin-top:6px; margin-bottom:8px; }
            th,td { border:1px solid #39485c; } th { background:#20343a;color:#8be6d6; }
            del { text-decoration:line-through; }
        )");
        notice->setObjectName("small");
        notice->setWordWrap(true);
        layout->addWidget(notice);
        clear();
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
        rendered->clear();
        toolbar->hide();
        notice->hide();
        hide();
    }

    void present(const QString &text, const QString &program, bool truncated) {
        clear();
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
            rendered->setHtml(QString::fromUtf8(html));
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
