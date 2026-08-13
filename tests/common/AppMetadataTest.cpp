#include <QtTest>

#include "common/AppMetadata.h"

namespace wekey {

class AppMetadataTest : public QObject {
    Q_OBJECT

private slots:
    void exposesConfiguredVersionAndCopyright() {
        const QString copyrightYears =
            QStringLiteral("2024-%1").arg(QStringLiteral(APP_EXPECTED_COPYRIGHT_YEAR));
        QCOMPARE(QString::fromUtf8(appmeta::VERSION), QStringLiteral("1.0.0"));
        QCOMPARE(QString::fromUtf8(appmeta::COPYRIGHT_OWNER),
                 QStringLiteral("亚数信息科技（上海）有限公司"));
        QCOMPARE(QString::fromUtf8(appmeta::COPYRIGHT_NOTICE),
                 QStringLiteral("Copyright © %1 亚数信息科技（上海）有限公司. "
                                "All rights reserved.")
                     .arg(copyrightYears));
        QCOMPARE(QString::fromUtf8(appmeta::FOOTER_TEXT),
                 QStringLiteral("版本 1.0.0 · Copyright © %1 亚数信息科技（上海）有限公司")
                     .arg(copyrightYears));
    }
};

}  // namespace wekey

QTEST_MAIN(wekey::AppMetadataTest)

#include "AppMetadataTest.moc"
