/**
 * @file LoginDialog.cpp
 * @brief 登录对话框实现
 */

#include "LoginDialog.h"

#include <QButtonGroup>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QPushButton>
#include <QVBoxLayout>

namespace wekey {

LoginDialog::LoginDialog(QWidget* parent) : QDialog(parent) { setupUi(); }

QLineEdit* LoginDialog::pinEdit() const { return pinEdit_; }
QRadioButton* LoginDialog::userRadio() const { return userRadio_; }
QRadioButton* LoginDialog::adminRadio() const { return adminRadio_; }
QLabel* LoginDialog::retryLabel() const { return retryLabel_; }

void LoginDialog::setRetryCount(int count) {
    retryLabel_->setText(QString("剩余尝试次数: %1").arg(count));
}

QString LoginDialog::pin() const { return pinEdit_->text(); }

QString LoginDialog::role() const {
    return userRadio_->isChecked() ? "user" : "admin";
}

void LoginDialog::setupUi() {
    setWindowTitle("登录应用");
    setMinimumWidth(300);

    auto* layout = new QVBoxLayout(this);

    auto* formLayout = new QFormLayout;

    auto* roleLayout = new QHBoxLayout;
    userRadio_ = new QRadioButton("用户");
    adminRadio_ = new QRadioButton("管理员");
    auto* roleGroup = new QButtonGroup(this);
    roleGroup->addButton(userRadio_);
    roleGroup->addButton(adminRadio_);
    userRadio_->setChecked(true);
    roleLayout->addWidget(userRadio_);
    roleLayout->addWidget(adminRadio_);
    roleLayout->addStretch();
    formLayout->addRow("角色:", roleLayout);

    pinEdit_ = new QLineEdit;
    pinEdit_->setEchoMode(QLineEdit::Password);
    pinEdit_->setPlaceholderText("请输入 PIN 码");
    formLayout->addRow("PIN:", pinEdit_);

    layout->addLayout(formLayout);

    retryLabel_ = new QLabel;
    retryLabel_->setStyleSheet("color: #666;");
    layout->addWidget(retryLabel_);

    auto* buttonBox = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    buttonBox->button(QDialogButtonBox::Ok)->setText("登录");
    buttonBox->button(QDialogButtonBox::Cancel)->setText("取消");
    connect(buttonBox, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(buttonBox, &QDialogButtonBox::rejected, this, &QDialog::reject);
    layout->addWidget(buttonBox);
}

}  // namespace wekey
