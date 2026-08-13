#include <QtTest>

#include <QImage>
#include <QPainter>

#include "gui/widgets/ElidedLabel.h"

namespace wekey {

class ElidedLabelTest : public QObject {
    Q_OBJECT

private slots:
    void preservesFullTextWhenDisplayIsElided() {
        const QString fullText = QStringLiteral(
            "版本 1.0.0 · Copyright © 2024-2099 亚数信息科技（上海）有限公司");
        ElidedLabel label(fullText);
        label.resize(120, 24);

        QImage image(label.size(), QImage::Format_ARGB32_Premultiplied);
        image.fill(Qt::transparent);
        QPainter painter(&image);
        label.render(&painter);

        QCOMPARE(label.text(), fullText);
        QCOMPARE(label.toolTip(), fullText);
        QVERIFY(label.displayText().endsWith(QChar(0x2026)));
        QVERIFY(label.displayText() != fullText);
    }
};

}  // namespace wekey

QTEST_MAIN(wekey::ElidedLabelTest)

#include "ElidedLabelTest.moc"
