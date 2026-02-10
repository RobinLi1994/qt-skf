/**
 * @file CsrDialog.cpp
 * @brief CSR 生成对话框实现
 */

#include "CsrDialog.h"

#include <QDialogButtonBox>
#include <QFormLayout>
#include <QPushButton>
#include <QVBoxLayout>

#include "config/Config.h"

namespace wekey {

CsrDialog::CsrDialog(QWidget* parent) : QDialog(parent) { setupUi(); }

QComboBox* CsrDialog::keyTypeCombo() const { return keyTypeCombo_; }
QLineEdit* CsrDialog::cnEdit() const { return cnEdit_; }
QLineEdit* CsrDialog::orgEdit() const { return orgEdit_; }
QLineEdit* CsrDialog::ouEdit() const { return ouEdit_; }
QCheckBox* CsrDialog::regenCheck() const { return regenCheck_; }

QString CsrDialog::keyType() const { return keyTypeCombo_->currentText(); }
QString CsrDialog::commonName() const { return cnEdit_->text(); }
QString CsrDialog::organization() const { return orgEdit_->text(); }
QString CsrDialog::unit() const { return ouEdit_->text(); }
bool CsrDialog::regenerateKey() const { return regenCheck_->isChecked(); }

void CsrDialog::setupUi() {
    setWindowTitle("生成证书请求 (CSR)");
    setMinimumWidth(350);

    auto* layout = new QVBoxLayout(this);

    auto* formLayout = new QFormLayout;

    keyTypeCombo_ = new QComboBox;
    keyTypeCombo_->addItems({"SM2 (sm2p256v1)", "RSA-2048", "RSA-3072", "RSA-4096"});
    formLayout->addRow("密钥类型:", keyTypeCombo_);

    auto& cfg = Config::instance();

    cnEdit_ = new QLineEdit(cfg.defaultCommonName());
    formLayout->addRow("通用名 (CN):", cnEdit_);

    orgEdit_ = new QLineEdit(cfg.defaultOrganization());
    formLayout->addRow("组织 (O):", orgEdit_);

    ouEdit_ = new QLineEdit(cfg.defaultUnit());
    formLayout->addRow("部门 (OU):", ouEdit_);

    layout->addLayout(formLayout);

    regenCheck_ = new QCheckBox("重新生成密钥对 (Renew)");
    layout->addWidget(regenCheck_);

    auto* buttonBox = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    buttonBox->button(QDialogButtonBox::Ok)->setText("生成");
    buttonBox->button(QDialogButtonBox::Cancel)->setText("取消");
    connect(buttonBox, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(buttonBox, &QDialogButtonBox::rejected, this, &QDialog::reject);
    layout->addWidget(buttonBox);
}

}  // namespace wekey
