/**
 * @file ImportCertDialog.cpp
 * @brief 导入证书对话框实现
 */

#include "ImportCertDialog.h"

#include <QFileDialog>
#include <QHBoxLayout>
#include <QLabel>
#include <QVBoxLayout>

#include <ElaPushButton.h>

#include "gui/UiHelper.h"

namespace wekey {

ImportCertDialog::ImportCertDialog(QWidget* parent) : QDialog(parent) { setupUi(); }

QTextEdit* ImportCertDialog::certEdit() const { return certEdit_; }

ElaPushButton* ImportCertDialog::browseButton() const { return browseButton_; }

QString ImportCertDialog::certPem() const { return certEdit_->toPlainText(); }

void ImportCertDialog::setupUi() {
    setWindowTitle("导入证书");
    setMinimumSize(450, 350);
    UiHelper::styleDialog(this);

    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(UiHelper::kSpaceXL, UiHelper::kSpaceXL,
                               UiHelper::kSpaceXL, UiHelper::kSpaceXL);
    layout->setSpacing(UiHelper::kSpaceLG);

    auto* label = new QLabel("请粘贴 PEM 格式证书或从文件导入:");
    layout->addWidget(label);

    certEdit_ = new QTextEdit;
    certEdit_->setPlaceholderText("-----BEGIN CERTIFICATE-----\n...\n-----END CERTIFICATE-----");
    certEdit_->setStyleSheet(
        "QTextEdit {"
        "  border: 1px solid #d9d9d9;"
        "  border-radius: 6px;"
        "  padding: 8px;"
        "  font-family: monospace;"
        "  font-size: 13px;"
        "}"
        "QTextEdit:focus {"
        "  border-color: #1677ff;"
        "}"
    );
    layout->addWidget(certEdit_);

    browseButton_ = new ElaPushButton("从文件导入...");
    UiHelper::styleDefaultButton(browseButton_);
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

    layout->addWidget(UiHelper::createDivider(this));

    auto* btnLayout = new QHBoxLayout;
    btnLayout->addStretch();
    auto* cancelBtn = new ElaPushButton("取消", this);
    UiHelper::styleDefaultButton(cancelBtn);
    connect(cancelBtn, &ElaPushButton::clicked, this, &QDialog::reject);
    btnLayout->addWidget(cancelBtn);
    auto* importBtn = new ElaPushButton("导入", this);
    UiHelper::stylePrimaryButton(importBtn);
    connect(importBtn, &ElaPushButton::clicked, this, &QDialog::accept);
    btnLayout->addWidget(importBtn);
    layout->addLayout(btnLayout);
}

}  // namespace wekey
