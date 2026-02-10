/**
 * @file ImportCertDialog.cpp
 * @brief 导入证书对话框实现
 */

#include "ImportCertDialog.h"

#include <QDialogButtonBox>
#include <QFileDialog>
#include <QHBoxLayout>
#include <QLabel>
#include <QVBoxLayout>

namespace wekey {

ImportCertDialog::ImportCertDialog(QWidget* parent) : QDialog(parent) { setupUi(); }

QTextEdit* ImportCertDialog::certEdit() const { return certEdit_; }

QPushButton* ImportCertDialog::browseButton() const { return browseButton_; }

QString ImportCertDialog::certPem() const { return certEdit_->toPlainText(); }

void ImportCertDialog::setupUi() {
    setWindowTitle("导入证书");
    setMinimumSize(400, 300);

    auto* layout = new QVBoxLayout(this);

    auto* label = new QLabel("请粘贴 PEM 格式证书或从文件导入:");
    layout->addWidget(label);

    certEdit_ = new QTextEdit;
    certEdit_->setPlaceholderText("-----BEGIN CERTIFICATE-----\n...\n-----END CERTIFICATE-----");
    layout->addWidget(certEdit_);

    browseButton_ = new QPushButton("从文件导入...");
    layout->addWidget(browseButton_, 0, Qt::AlignLeft);

    connect(browseButton_, &QPushButton::clicked, this, [this]() {
        QString filePath = QFileDialog::getOpenFileName(
            this, "选择证书文件", QString(), "证书文件 (*.pem *.cer *.crt);;所有文件 (*)");
        if (!filePath.isEmpty()) {
            QFile file(filePath);
            if (file.open(QIODevice::ReadOnly | QIODevice::Text)) {
                certEdit_->setPlainText(file.readAll());
            }
        }
    });

    auto* buttonBox = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    buttonBox->button(QDialogButtonBox::Ok)->setText("导入");
    buttonBox->button(QDialogButtonBox::Cancel)->setText("取消");
    connect(buttonBox, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(buttonBox, &QDialogButtonBox::rejected, this, &QDialog::reject);
    layout->addWidget(buttonBox);
}

}  // namespace wekey
