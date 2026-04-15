#include <QtTest>

#include <ElaPlainTextEdit.h>
#include <ElaPushButton.h>

#include "gui/dialogs/EncDecTestDialog.h"

namespace wekey {

class EncDecTestDialogTest : public QObject {
    Q_OBJECT

private slots:
    void showsSeparateEncryptAndDecryptButtons() {
        EncDecTestDialog dialog("dev-1", "app-1", "container-1",
                                ContainerInfo::KeyType::RSA);

        auto* encryptButton = dialog.findChild<ElaPushButton*>("encryptButton");
        auto* decryptButton = dialog.findChild<ElaPushButton*>("decryptButton");
        auto* plainTextEdit = dialog.findChild<ElaPlainTextEdit*>("plainTextEdit");
        auto* encryptedEdit = dialog.findChild<ElaPlainTextEdit*>("encryptedEdit");

        QVERIFY(encryptButton != nullptr);
        QVERIFY(decryptButton != nullptr);
        QVERIFY(plainTextEdit != nullptr);
        QVERIFY(encryptedEdit != nullptr);
        QCOMPARE(encryptButton->text(), QString("开始加密"));
        QCOMPARE(decryptButton->text(), QString("解密"));
        QVERIFY(!encryptButton->isEnabled());
        QVERIFY(!decryptButton->isEnabled());
        QVERIFY(!encryptedEdit->isReadOnly());
    }
};

}  // namespace wekey

QTEST_MAIN(wekey::EncDecTestDialogTest)

#include "EncDecTestDialogTest.moc"
