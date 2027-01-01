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

inline QString sourceLanguage(QString ext) {
    static const QSet<QString> code{
        "ini", "toml", "cfg", "conf", "json",  "jsonc", "yaml",  "yml", "js",   "jsx", "ts",      "tsx",
        "css", "py",   "rs",  "rb",   "sh",    "fish",  "bash",  "go",  "java", "kt",  "c",       "h",
        "cc",  "cpp",  "hpp", "php",  "swift", "lua",   "blood", "xml", "html", "md",  "markdown"};
    return code.contains(ext) ? ext : QString();
}
