/**
 * @file CsrDialog.cpp
 * @brief CSR 生成对话框实现
 */

#include "CsrDialog.h"

#include <QFormLayout>
#include <QHBoxLayout>
#include <QVBoxLayout>

#include <ElaCheckBox.h>
#include <ElaComboBox.h>
#include <ElaLineEdit.h>
#include <ElaPushButton.h>

#include "gui/UiHelper.h"
#include "config/Config.h"

namespace wekey {

CsrDialog::CsrDialog(QWidget* parent) : QDialog(parent) { setupUi(); }

ElaComboBox* CsrDialog::keyTypeCombo() const { return keyTypeCombo_; }
ElaLineEdit* CsrDialog::cnEdit() const { return cnEdit_; }
ElaLineEdit* CsrDialog::orgEdit() const { return orgEdit_; }
ElaLineEdit* CsrDialog::ouEdit() const { return ouEdit_; }
ElaCheckBox* CsrDialog::regenCheck() const { return regenCheck_; }

QString CsrDialog::keyType() const { return keyTypeCombo_->currentText(); }
QString CsrDialog::commonName() const { return cnEdit_->text(); }
QString CsrDialog::organization() const { return orgEdit_->text(); }
QString CsrDialog::unit() const { return ouEdit_->text(); }
bool CsrDialog::regenerateKey() const { return regenCheck_->isChecked(); }

void CsrDialog::setupUi() {
    setWindowTitle("生成证书请求 (CSR)");
    setMinimumWidth(380);
    UiHelper::styleDialog(this);

    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(UiHelper::kSpaceXL, UiHelper::kSpaceXL,
                               UiHelper::kSpaceXL, UiHelper::kSpaceXL);
    layout->setSpacing(UiHelper::kSpaceLG);

    auto* formLayout = new QFormLayout;
    formLayout->setSpacing(UiHelper::kSpaceMD);

    keyTypeCombo_ = new ElaComboBox;
    UiHelper::styleComboBox(keyTypeCombo_);
    keyTypeCombo_->addItems({"SM2 (sm2p256v1)", "RSA-2048", "RSA-3072", "RSA-4096"});
    formLayout->addRow("密钥类型:", keyTypeCombo_);

    auto& cfg = Config::instance();

    cnEdit_ = new ElaLineEdit;
    UiHelper::styleLineEdit(cnEdit_);
    cnEdit_->setText(cfg.defaultCommonName());
    formLayout->addRow("通用名 (CN):", cnEdit_);

    orgEdit_ = new ElaLineEdit;
    UiHelper::styleLineEdit(orgEdit_);
    orgEdit_->setText(cfg.defaultOrganization());
    formLayout->addRow("组织 (O):", orgEdit_);

    ouEdit_ = new ElaLineEdit;
    UiHelper::styleLineEdit(ouEdit_);
    ouEdit_->setText(cfg.defaultUnit());
    formLayout->addRow("部门 (OU):", ouEdit_);

    layout->addLayout(formLayout);

    regenCheck_ = new ElaCheckBox("重新生成密钥对 (Renew)");
    layout->addWidget(regenCheck_);

    layout->addWidget(UiHelper::createDivider(this));

    auto* btnLayout = new QHBoxLayout;
    btnLayout->addStretch();
    auto* cancelBtn = new ElaPushButton("取消", this);
    UiHelper::styleDefaultButton(cancelBtn);
    connect(cancelBtn, &ElaPushButton::clicked, this, &QDialog::reject);
    btnLayout->addWidget(cancelBtn);
    auto* genBtn = new ElaPushButton("生成", this);
    UiHelper::stylePrimaryButton(genBtn);
    connect(genBtn, &ElaPushButton::clicked, this, &QDialog::accept);
    btnLayout->addWidget(genBtn);
    layout->addLayout(btnLayout);
}

}  // namespace wekey
