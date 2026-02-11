/**
 * @file LoginDialog.cpp
 * @brief 登录对话框实现
 */

#include "LoginDialog.h"

#include <QButtonGroup>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QVBoxLayout>

#include <ElaLineEdit.h>
#include <ElaPushButton.h>
#include <ElaRadioButton.h>

#include "gui/UiHelper.h"

namespace wekey {

LoginDialog::LoginDialog(QWidget* parent) : QDialog(parent) { setupUi(); }

ElaLineEdit* LoginDialog::pinEdit() const { return pinEdit_; }
ElaRadioButton* LoginDialog::userRadio() const { return userRadio_; }
ElaRadioButton* LoginDialog::adminRadio() const { return adminRadio_; }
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
    setMinimumWidth(320);
    UiHelper::styleDialog(this);

    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(UiHelper::kSpaceXL, UiHelper::kSpaceXL,
                               UiHelper::kSpaceXL, UiHelper::kSpaceXL);
    layout->setSpacing(UiHelper::kSpaceLG);

    auto* formLayout = new QFormLayout;
    formLayout->setSpacing(UiHelper::kSpaceMD);

    auto* roleLayout = new QHBoxLayout;
    userRadio_ = new ElaRadioButton("用户");
    adminRadio_ = new ElaRadioButton("管理员");
    auto* roleGroup = new QButtonGroup(this);
    roleGroup->addButton(userRadio_);
    roleGroup->addButton(adminRadio_);
    userRadio_->setChecked(true);
    roleLayout->addWidget(userRadio_);
    roleLayout->addWidget(adminRadio_);
    roleLayout->addStretch();
    formLayout->addRow("角色:", roleLayout);

    pinEdit_ = new ElaLineEdit;
    UiHelper::styleLineEdit(pinEdit_);
    pinEdit_->setEchoMode(QLineEdit::Password);
    pinEdit_->setPlaceholderText("请输入 PIN 码");
    formLayout->addRow("PIN:", pinEdit_);

    layout->addLayout(formLayout);

    retryLabel_ = new QLabel;
    retryLabel_->setStyleSheet("color: #666;");
    layout->addWidget(retryLabel_);

    layout->addWidget(UiHelper::createDivider(this));

    auto* btnLayout = new QHBoxLayout;
    btnLayout->addStretch();
    auto* cancelBtn = new ElaPushButton("取消", this);
    UiHelper::styleDefaultButton(cancelBtn);
    connect(cancelBtn, &ElaPushButton::clicked, this, &QDialog::reject);
    btnLayout->addWidget(cancelBtn);
    auto* loginBtn = new ElaPushButton("登录", this);
    UiHelper::stylePrimaryButton(loginBtn);
    connect(loginBtn, &ElaPushButton::clicked, this, &QDialog::accept);
    btnLayout->addWidget(loginBtn);
    layout->addLayout(btnLayout);
}

}  // namespace wekey
