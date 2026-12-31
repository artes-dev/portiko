#pragma once

// Highlight just the bounded source preview. Keep token rules linear on long
// lines and leave unsupported formats as selectable plain text.
struct SourceColors : QSyntaxHighlighter {
    QString extension;
    bool light = false;
    SourceColors(QTextDocument *document) : QSyntaxHighlighter(document) {}
    void highlightBlock(const QString &text) override {
        if (extension.isEmpty() || text.size() > 4096)
            return;
        static const QRegularExpression tokens(
            R"rx("(?:[^"\\]|\\.)*"|'(?:[^'\\]|\\.)*'|//.*|#.*|\b(?:true|false|null|None|True|False)\b|\b(?:const|let|var|def|class|import|from|for|if|else|match|fn|pub|priv|return|function|struct|int|void|auto|while|in|use|namespace|export|new|async|await|try|catch|enum|static|include|public|private|package)\b|\b(?:0x[\dA-Fa-f]+|\d+(?:\.\d+)?)\b)rx");
        if ((extension == "toml" || extension == "ini" || extension == "conf" || extension == "cfg") &&
            text.trimmed().startsWith('[')) {
            setFormat(0, text.size(), QColor(light ? "#7831a5" : "#db9bff"));
            return;
        }
        auto matches = tokens.globalMatch(text);
        while (matches.hasNext()) {
            auto match = matches.next();
            auto token = match.capturedView();
            auto first = token.front();
            const char *color;
            if (first == '"' || first == '\'')
                color = light ? "#24733c" : "#aff197";
            else if (first == '#' || first == '/')
                color = light ? "#687689" : "#93a0b0";
            else if (first.isDigit())
                color = light ? "#94520d" : "#ffda87";
            else if (token == u"true" || token == u"false" || token == u"null" || token == u"True" ||
                     token == u"False" || token == u"None")
                color = light ? "#a74711" : "#ffae66";
            else
                color = light ? "#7737b8" : "#d599ff";
            setFormat(match.capturedStart(), match.capturedLength(), QColor(color));
        }
    }
};

struct SourceView : QPlainTextEdit {
    QWidget *numbers = new QWidget(this);
    SourceColors *colors = new SourceColors(document());
    SourceView() {
        numbers->installEventFilter(this);
        numbers->setAttribute(Qt::WA_TransparentForMouseEvents);
        setStyleSheet("QPlainTextEdit{font-family:'JetBrains Mono','DejaVu Sans Mono',monospace;"
                      "font-size:13px;padding:5px 4px;}");
        connect(this, &QPlainTextEdit::updateRequest, this, [this] { numbers->update(); });
        setTabStopDistance(fontMetrics().horizontalAdvance(' ') * 4);
    }
    void setLanguage(QString ext) {
        static const QSet<QString> code{
            "ini", "toml", "cfg", "conf", "json",  "jsonc", "yaml",  "yml", "js",   "jsx", "ts",      "tsx",
            "css", "py",   "rs",  "rb",   "sh",    "fish",  "bash",  "go",  "java", "kt",  "c",       "h",
            "cc",  "cpp",  "hpp", "php",  "swift", "lua",   "blood", "xml", "html", "md",  "markdown"};
        colors->extension = code.contains(ext) ? ext : QString();
        int width = colors->extension.isEmpty() ? 0 : qMax(40, fontMetrics().horizontalAdvance("0000") + 8);
        setViewportMargins(width, 0, 0, 0);
        numbers->setVisible(width > 0);
        positionNumbers();
    }
    void positionNumbers() {
        numbers->setGeometry(1, viewport()->y(), viewportMargins().left(), viewport()->height());
    }
    void resizeEvent(QResizeEvent *event) override {
        QPlainTextEdit::resizeEvent(event);
        positionNumbers();
    }
    bool eventFilter(QObject *obj, QEvent *event) override {
        if (obj != numbers || event->type() != QEvent::Paint)
            return QPlainTextEdit::eventFilter(obj, event);
        QPainter p(numbers);
        p.fillRect(numbers->rect(), palette().base());
        p.setPen(QColor(colors->light ? "#dae1e8" : "#393e46"));
        p.drawLine(numbers->width() - 1, 0, numbers->width() - 1, numbers->height());
        p.setPen(QColor(colors->light ? "#606e7e" : "#aab1bd"));
        auto face = font();
        face.setPixelSize(12);
        p.setFont(face);
        for (auto block = firstVisibleBlock(); block.isValid(); block = block.next()) {
            int y = qRound(blockBoundingGeometry(block).translated(contentOffset()).top());
            if (y >= numbers->height())
                break;
            p.drawText(0, y, numbers->width() - 10, fontMetrics().height(),
                       Qt::AlignRight | Qt::AlignVCenter, QString::number(block.blockNumber() + 1));
        }
        return true;
    }
};
