#pragma once
#include "source_colors.hpp"

struct SourceView : QPlainTextEdit {
    QWidget *numbers = new QWidget(this);
    SourceColors *colors = new SourceColors(document());
    SourceView() {
        numbers->installEventFilter(this);
        numbers->setAttribute(Qt::WA_TransparentForMouseEvents);
        setFont(QFontDatabase::systemFont(QFontDatabase::FixedFont));
        connect(this, &QPlainTextEdit::updateRequest, this, [this] { numbers->update(); });
        setTabStopDistance(fontMetrics().horizontalAdvance(' ') * 4);
    }
    void setLanguage(QString ext) {
        colors->extension = sourceLanguage(ext);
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
        p.setPen(palette().mid().color());
        p.drawLine(numbers->width() - 1, 0, numbers->width() - 1, numbers->height());
        p.setPen(palette().text().color());
        p.setFont(font());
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
