/**
 * @file AppPage.cpp
 * @brief 应用管理页实现
 */

#include "AppPage.h"

#include <QDialog>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QInputDialog>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>
#include <QRadioButton>
#include <QVBoxLayout>

#include "core/application/AppService.h"
#include "core/device/DeviceService.h"
#include "gui/dialogs/LoginDialog.h"
#include "gui/dialogs/MessageBox.h"
#include "plugin/PluginManager.h"

namespace wekey {

AppPage::AppPage(QWidget* parent) : QWidget(parent) {
    setupUi();
    connectSignals();
    refreshDevices();
}

QComboBox* AppPage::deviceCombo() const { return deviceCombo_; }

QTableWidget* AppPage::table() const { return table_; }

QPushButton* AppPage::createButton() const { return createButton_; }

QString AppPage::currentDevice() const { return deviceCombo_->currentText(); }

void AppPage::setupUi() {
    auto* layout = new QVBoxLayout(this);

    auto* titleLabel = new QLabel("应用管理");
    titleLabel->setObjectName("pageTitle");
    layout->addWidget(titleLabel);

    auto* deviceLayout = new QHBoxLayout;
    deviceLayout->addWidget(new QLabel("设备:"));
    deviceCombo_ = new QComboBox;
    deviceLayout->addWidget(deviceCombo_, 1);
    layout->addLayout(deviceLayout);

    createButton_ = new QPushButton("+ 创建应用");
    createButton_->setObjectName("primaryButton");
    layout->addWidget(createButton_, 0, Qt::AlignLeft);

    table_ = new QTableWidget(0, 3);
    table_->setHorizontalHeaderLabels({"应用名称", "登录状态", "操作"});
    table_->verticalHeader()->setVisible(false);
    table_->verticalHeader()->setDefaultSectionSize(36);
    table_->horizontalHeader()->setSectionResizeMode(0, QHeaderView::ResizeToContents);
    table_->horizontalHeader()->setSectionResizeMode(1, QHeaderView::ResizeToContents);
    table_->horizontalHeader()->setSectionResizeMode(2, QHeaderView::Stretch);
    table_->setSelectionBehavior(QAbstractItemView::SelectRows);
    table_->setEditTriggers(QAbstractItemView::NoEditTriggers);
    layout->addWidget(table_);
}

void AppPage::connectSignals() {
    connect(createButton_, &QPushButton::clicked, this, &AppPage::onCreateApp);
    connect(deviceCombo_, &QComboBox::currentTextChanged, this, [this]() {
        refreshApps();
    });

    auto& ds = DeviceService::instance();
    connect(&ds, &DeviceService::deviceListChanged, this, &AppPage::refreshDevices);

    auto& pm = PluginManager::instance();
    connect(&pm, &PluginManager::activePluginChanged, this, &AppPage::refreshDevices);
}

void AppPage::refreshDevices() {
    if (refreshingDevices_) return;
    refreshingDevices_ = true;

    QString prev = deviceCombo_->currentText();
    deviceCombo_->blockSignals(true);
    deviceCombo_->clear();

    auto result = DeviceService::instance().enumDevices(false);
    if (result.isOk()) {
        for (const auto& dev : result.value()) {
            deviceCombo_->addItem(dev.deviceName);
        }
    }

    int idx = deviceCombo_->findText(prev);
    if (idx >= 0) {
        deviceCombo_->setCurrentIndex(idx);
    }
    deviceCombo_->blockSignals(false);

    refreshingDevices_ = false;
    refreshApps();
}

void AppPage::refreshApps() {
    if (refreshingApps_) return;
    refreshingApps_ = true;

    table_->setRowCount(0);

    QString devName = currentDevice();
    if (devName.isEmpty()) {
        refreshingApps_ = false;
        return;
    }

    auto result = AppService::instance().enumApps(devName);
    if (!result.isOk()) {
        refreshingApps_ = false;
        return;
    }

    for (const auto& app : result.value()) {
        int row = table_->rowCount();
        table_->insertRow(row);

        table_->setItem(row, 0, new QTableWidgetItem(app.appName));
        table_->setItem(row, 1, new QTableWidgetItem(app.isLoggedIn ? "已登录" : "未登录"));

        auto* actionWidget = new QWidget();
        auto* actionLayout = new QHBoxLayout(actionWidget);
        actionLayout->setContentsMargins(2, 2, 2, 2);

        if (!app.isLoggedIn) {
            auto* loginBtn = new QPushButton("登录");
            loginBtn->setObjectName("loginButton");
            connect(loginBtn, &QPushButton::clicked, this,
                    [this, d = devName, a = app.appName]() { onLogin(d, a); });
            actionLayout->addWidget(loginBtn);
        } else {
            auto* logoutBtn = new QPushButton("登出");
            logoutBtn->setObjectName("logoutButton");
            connect(logoutBtn, &QPushButton::clicked, this,
                    [this, d = devName, a = app.appName]() { onLogout(d, a); });
            actionLayout->addWidget(logoutBtn);
        }

        auto* changePinBtn = new QPushButton("修改PIN");
        changePinBtn->setObjectName("changePinButton");
        connect(changePinBtn, &QPushButton::clicked, this,
                [this, d = devName, a = app.appName]() { onChangePin(d, a); });
        actionLayout->addWidget(changePinBtn);

        auto* unlockPinBtn = new QPushButton("解锁PIN");
        unlockPinBtn->setObjectName("unlockPinButton");
        connect(unlockPinBtn, &QPushButton::clicked, this,
                [this, d = devName, a = app.appName]() { onUnlockPin(d, a); });
        actionLayout->addWidget(unlockPinBtn);

        auto* deleteBtn = new QPushButton("删除");
        deleteBtn->setObjectName("deleteButton");
        connect(deleteBtn, &QPushButton::clicked, this,
                [this, d = devName, a = app.appName]() { onDeleteApp(d, a); });
        actionLayout->addWidget(deleteBtn);

        table_->setCellWidget(row, 2, actionWidget);
    }

    refreshingApps_ = false;
}

void AppPage::onCreateApp() {
    QString devName = currentDevice();
    if (devName.isEmpty()) {
        MessageBox::error(this, "创建应用失败", "请先选择设备");
        return;
    }

    bool ok = false;
    QString appName = QInputDialog::getText(this, "创建应用", "应用名称:",
                                            QLineEdit::Normal, QString(), &ok);
    if (!ok || appName.isEmpty()) {
        return;
    }

    QVariantMap args;
    auto result = AppService::instance().createApp(devName, appName, args);
    if (!result.isOk()) {
        MessageBox::error(this, "创建应用失败", result.error());
    } else {
        refreshApps();
    }
}

void AppPage::onDeleteApp(const QString& devName, const QString& appName) {
    auto reply = QMessageBox::question(this, "确认删除",
                                       QString("确定要删除应用 \"%1\" 吗?").arg(appName));
    if (reply != QMessageBox::Yes) {
        return;
    }

    auto result = AppService::instance().deleteApp(devName, appName);
    if (!result.isOk()) {
        MessageBox::error(this, "删除应用失败", result.error());
    } else {
        refreshApps();
    }
}

void AppPage::onLogin(const QString& devName, const QString& appName) {
    LoginDialog dialog(this);

    auto retryResult = AppService::instance().getRetryCount(devName, appName, "user");
    if (retryResult.isOk()) {
        dialog.setRetryCount(retryResult.value());
    }

    if (dialog.exec() != QDialog::Accepted) {
        return;
    }

    auto result = AppService::instance().login(devName, appName, dialog.role(), dialog.pin());
    if (!result.isOk()) {
        MessageBox::error(this, "登录失败", result.error());
    } else {
        refreshApps();
    }
}

void AppPage::onLogout(const QString& devName, const QString& appName) {
    auto result = AppService::instance().logout(devName, appName);
    if (!result.isOk()) {
        MessageBox::error(this, "登出失败", result.error());
    } else {
        refreshApps();
    }
}

void AppPage::onChangePin(const QString& devName, const QString& appName) {
    auto* dialog = new QDialog(this);
    dialog->setWindowTitle("修改 PIN");

    auto* formLayout = new QFormLayout(dialog);

    auto* userRadio = new QRadioButton("用户");
    auto* adminRadio = new QRadioButton("管理员");
    userRadio->setChecked(true);
    auto* roleLayout = new QHBoxLayout;
    roleLayout->addWidget(userRadio);
    roleLayout->addWidget(adminRadio);
    formLayout->addRow("角色:", roleLayout);

    auto* oldPinEdit = new QLineEdit;
    oldPinEdit->setEchoMode(QLineEdit::Password);
    formLayout->addRow("旧 PIN:", oldPinEdit);

    auto* newPinEdit = new QLineEdit;
    newPinEdit->setEchoMode(QLineEdit::Password);
    formLayout->addRow("新 PIN:", newPinEdit);

    auto* buttonBox = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    formLayout->addRow(buttonBox);

    connect(buttonBox, &QDialogButtonBox::accepted, dialog, &QDialog::accept);
    connect(buttonBox, &QDialogButtonBox::rejected, dialog, &QDialog::reject);

    if (dialog->exec() != QDialog::Accepted) {
        dialog->deleteLater();
        return;
    }

    QString role = adminRadio->isChecked() ? "admin" : "user";
    QString oldPin = oldPinEdit->text();
    QString newPin = newPinEdit->text();
    dialog->deleteLater();

    auto result = AppService::instance().changePin(devName, appName, role, oldPin, newPin);
    if (!result.isOk()) {
        MessageBox::error(this, "修改 PIN 失败", result.error());
    } else {
        MessageBox::info(this, "成功", "PIN 已修改");
    }
}

void AppPage::onUnlockPin(const QString& devName, const QString& appName) {
    auto* dialog = new QDialog(this);
    dialog->setWindowTitle("解锁 PIN");

    auto* formLayout = new QFormLayout(dialog);

    auto* adminPinEdit = new QLineEdit;
    adminPinEdit->setEchoMode(QLineEdit::Password);
    formLayout->addRow("管理员 PIN:", adminPinEdit);

    auto* newUserPinEdit = new QLineEdit;
    newUserPinEdit->setEchoMode(QLineEdit::Password);
    formLayout->addRow("新用户 PIN:", newUserPinEdit);

    auto* buttonBox = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    formLayout->addRow(buttonBox);

    connect(buttonBox, &QDialogButtonBox::accepted, dialog, &QDialog::accept);
    connect(buttonBox, &QDialogButtonBox::rejected, dialog, &QDialog::reject);

    if (dialog->exec() != QDialog::Accepted) {
        dialog->deleteLater();
        return;
    }

    QString adminPin = adminPinEdit->text();
    QString newUserPin = newUserPinEdit->text();
    dialog->deleteLater();

    auto result = AppService::instance().unlockPin(devName, appName, adminPin, newUserPin, {});
    if (!result.isOk()) {
        MessageBox::error(this, "解锁 PIN 失败", result.error());
    } else {
        MessageBox::info(this, "成功", "PIN 已解锁");
        refreshApps();
    }
}

}  // namespace wekey
