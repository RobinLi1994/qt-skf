#include "ElidedLabel.h"

#include <QPainter>
#include <QStyle>
#include <QStyleOption>

namespace wekey {

ElidedLabel::ElidedLabel(const QString& text, QWidget* parent) : QLabel(text, parent) {
    setToolTip(text);
    setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
}

QString ElidedLabel::displayText() const {
    const int availableWidth = qMax(0, contentsRect().width() - margin() * 2);
    return fontMetrics().elidedText(text(), Qt::ElideRight, availableWidth);
}

QSize ElidedLabel::minimumSizeHint() const {
    return QSize(fontMetrics().horizontalAdvance(QChar(0x2026)), QLabel::minimumSizeHint().height());
}

void ElidedLabel::paintEvent(QPaintEvent* event) {
    Q_UNUSED(event)

    QStyleOption option;
    option.initFrom(this);

    QPainter painter(this);
    style()->drawItemText(&painter, contentsRect().adjusted(margin(), 0, -margin(), 0),
                          alignment(), option.palette, isEnabled(), displayText(),
                          foregroundRole());
}

}  // namespace wekey
