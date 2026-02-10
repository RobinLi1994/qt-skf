/**
 * @file ConfigPage.cpp
 * @brief 配置管理页实现
 */

#include "ConfigPage.h"

#include <QButtonGroup>
#include <QFormLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QVBoxLayout>

#include "config/Config.h"

namespace wekey {

ConfigPage::ConfigPage(QWidget* parent) : QWidget(parent) {
    setupUi();
    loadFromConfig();
}

QLineEdit* ConfigPage::appNameEdit() const { return appNameEdit_; }
QLineEdit* ConfigPage::containerNameEdit() const { return containerNameEdit_; }
QLineEdit* ConfigPage::commonNameEdit() const { return commonNameEdit_; }
QLineEdit* ConfigPage::organizationEdit() const { return organizationEdit_; }
QLineEdit* ConfigPage::unitEdit() const { return unitEdit_; }
QRadioButton* ConfigPage::roleUserRadio() const { return roleUserRadio_; }
QRadioButton* ConfigPage::roleAdminRadio() const { return roleAdminRadio_; }
QSpinBox* ConfigPage::portSpin() const { return portSpin_; }
QRadioButton* ConfigPage::errorSimpleRadio() const { return errorSimpleRadio_; }
QRadioButton* ConfigPage::errorDetailedRadio() const { return errorDetailedRadio_; }
QPushButton* ConfigPage::saveButton() const { return saveButton_; }
QPushButton* ConfigPage::resetButton() const { return resetButton_; }

void ConfigPage::setupUi() {
    auto* layout = new QVBoxLayout(this);

    auto* titleLabel = new QLabel("配置管理");
    titleLabel->setObjectName("pageTitle");
    layout->addWidget(titleLabel);

    // 默认值设置
    auto* defaultsGroup = new QGroupBox("默认值设置");
    auto* defaultsLayout = new QFormLayout(defaultsGroup);

    appNameEdit_ = new QLineEdit;
    defaultsLayout->addRow("默认应用名:", appNameEdit_);

    containerNameEdit_ = new QLineEdit;
    defaultsLayout->addRow("默认容器名:", containerNameEdit_);

    commonNameEdit_ = new QLineEdit;
    defaultsLayout->addRow("默认通用名:", commonNameEdit_);

    organizationEdit_ = new QLineEdit;
    defaultsLayout->addRow("默认组织:", organizationEdit_);

    unitEdit_ = new QLineEdit;
    defaultsLayout->addRow("默认部门:", unitEdit_);

    auto* roleLayout = new QHBoxLayout;
    roleUserRadio_ = new QRadioButton("用户");
    roleAdminRadio_ = new QRadioButton("管理员");
    auto* roleGroup = new QButtonGroup(this);
    roleGroup->addButton(roleUserRadio_);
    roleGroup->addButton(roleAdminRadio_);
    roleLayout->addWidget(roleUserRadio_);
    roleLayout->addWidget(roleAdminRadio_);
    roleLayout->addStretch();
    defaultsLayout->addRow("默认角色:", roleLayout);

    layout->addWidget(defaultsGroup);

    // 系统设置
    auto* systemGroup = new QGroupBox("系统设置");
    auto* systemLayout = new QFormLayout(systemGroup);

    portSpin_ = new QSpinBox;
    portSpin_->setRange(1024, 65535);
    systemLayout->addRow("HTTP 端口:", portSpin_);

    auto* errorLayout = new QHBoxLayout;
    errorSimpleRadio_ = new QRadioButton("简洁");
    errorDetailedRadio_ = new QRadioButton("详细");
    auto* errorGroup = new QButtonGroup(this);
    errorGroup->addButton(errorSimpleRadio_);
    errorGroup->addButton(errorDetailedRadio_);
    errorLayout->addWidget(errorSimpleRadio_);
    errorLayout->addWidget(errorDetailedRadio_);
    errorLayout->addStretch();
    systemLayout->addRow("错误提示:", errorLayout);

    layout->addWidget(systemGroup);

    // 按钮
    auto* buttonLayout = new QHBoxLayout;
    buttonLayout->addStretch();
    resetButton_ = new QPushButton("恢复默认");
    resetButton_->setObjectName("secondaryButton");
    buttonLayout->addWidget(resetButton_);
    saveButton_ = new QPushButton("保存");
    saveButton_->setObjectName("primaryButton");
    buttonLayout->addWidget(saveButton_);
    layout->addLayout(buttonLayout);

    layout->addStretch();

    connect(saveButton_, &QPushButton::clicked, this, [this]() {
        auto& cfg = Config::instance();
        cfg.setDefault("appName", appNameEdit_->text());
        cfg.setDefault("containerName", containerNameEdit_->text());
        cfg.setDefault("commonName", commonNameEdit_->text());
        cfg.setDefault("organization", organizationEdit_->text());
        cfg.setDefault("unit", unitEdit_->text());
        cfg.setDefault("role", roleUserRadio_->isChecked() ? "user" : "admin");
        cfg.setListenPort(":" + QString::number(portSpin_->value()));
        cfg.setErrorMode(errorSimpleRadio_->isChecked() ? "simple" : "detailed");
        cfg.save();
    });

    connect(resetButton_, &QPushButton::clicked, this, [this]() {
        Config::instance().reset();
        loadFromConfig();
    });
}

void ConfigPage::loadFromConfig() {
    auto& cfg = Config::instance();
    appNameEdit_->setText(cfg.defaultAppName());
    containerNameEdit_->setText(cfg.defaultContainerName());
    commonNameEdit_->setText(cfg.defaultCommonName());
    organizationEdit_->setText(cfg.defaultOrganization());
    unitEdit_->setText(cfg.defaultUnit());

    if (cfg.defaultRole() == "admin") {
        roleAdminRadio_->setChecked(true);
    } else {
        roleUserRadio_->setChecked(true);
    }

    QString portStr = cfg.listenPort();
    portStr.remove(':');
    portSpin_->setValue(portStr.toInt());

    if (cfg.errorMode() == "detailed") {
        errorDetailedRadio_->setChecked(true);
    } else {
        errorSimpleRadio_->setChecked(true);
    }
}

}  // namespace wekey
