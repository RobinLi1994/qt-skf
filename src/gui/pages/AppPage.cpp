/**
 * @file AppPage.cpp
 * @brief 应用管理页实现
 */

#include "AppPage.h"

#include <QButtonGroup>
#include <QDialog>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QVBoxLayout>

#include <ElaComboBox.h>
#include <ElaContentDialog.h>
#include <ElaIcon.h>
#include <ElaLineEdit.h>
#include <ElaMessageBar.h>
#include <ElaPushButton.h>
#include <ElaRadioButton.h>
#include <ElaScrollPageArea.h>
#include <ElaText.h>

#include "gui/UiHelper.h"
#include "core/application/AppService.h"
#include "core/device/DeviceService.h"
#include "gui/dialogs/CreateAppDialog.h"
#include "gui/dialogs/LoginDialog.h"
#include "gui/dialogs/MessageBox.h"
#include "plugin/PluginManager.h"

namespace wekey {

AppPage::AppPage(QWidget* parent) : ElaScrollPage(parent) {
    setWindowTitle("应用管理");
    setTitleVisible(false);
    setupUi();
    connectSignals();
    refreshDevices();
}

ElaComboBox* AppPage::deviceCombo() const { return deviceCombo_; }

QTableWidget* AppPage::table() const { return table_; }

ElaPushButton* AppPage::createButton() const { return createButton_; }

QString AppPage::currentDevice() const { return deviceCombo_->currentText(); }

void AppPage::setupUi() {
    // 设备选择区域
    auto* deviceArea = new ElaScrollPageArea(this);
    UiHelper::styleCard(deviceArea);
    auto* deviceLayout = new QHBoxLayout(deviceArea);
    auto* deviceLabel = new ElaText("设备:", this);
    deviceLabel->setTextStyle(ElaTextType::Body);
    deviceLayout->addWidget(deviceLabel);
    deviceCombo_ = new ElaComboBox(this);
    UiHelper::styleComboBox(deviceCombo_);
    deviceCombo_->setMinimumWidth(180);
    deviceCombo_->setMaximumWidth(300);
    deviceLayout->addWidget(deviceCombo_);
    deviceLayout->addStretch();
    createButton_ = new ElaPushButton("创建应用", this);
    UiHelper::stylePrimaryButton(createButton_);
    deviceLayout->addWidget(createButton_);

    // 表格
    table_ = new QTableWidget(0, 3, this);
    table_->setHorizontalHeaderLabels({"应用名称", "登录状态", "操作"});
    table_->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Stretch);
    table_->horizontalHeader()->setSectionResizeMode(1, QHeaderView::ResizeToContents);
    table_->horizontalHeader()->setSectionResizeMode(2, QHeaderView::ResizeToContents);
    UiHelper::styleTable(table_);

    // 组装到中心区域
    auto* centralWidget = new QWidget(this);
    auto* centerLayout = new QVBoxLayout(centralWidget);
    centerLayout->setContentsMargins(0, 0, 0, 0);
    centerLayout->setSpacing(UiHelper::kSpaceMD);
    centerLayout->addWidget(deviceArea);
    centerLayout->addWidget(table_, 1);
    addCentralWidget(centralWidget, true, true, 0);
}

void AppPage::connectSignals() {
    connect(createButton_, &ElaPushButton::clicked, this, &AppPage::onCreateApp);
    connect(deviceCombo_, &ElaComboBox::currentTextChanged, this, [this]() {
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
        // 状态列用 Ant Design Tag 样式
        auto* statusTag = app.isLoggedIn
            ? UiHelper::createSuccessTag("已登录")
            : UiHelper::createDefaultTag("未登录");
        table_->setCellWidget(row, 1, statusTag);

        auto* actionWidget = new QWidget();
        auto* actionLayout = new QHBoxLayout(actionWidget);
        actionLayout->setContentsMargins(2, 2, 2, 2);

        if (!app.isLoggedIn) {
            auto* loginBtn = new ElaPushButton("登录");
            UiHelper::styleLinkButton(loginBtn);
            connect(loginBtn, &ElaPushButton::clicked, this,
                    [this, d = devName, a = app.appName]() { onLogin(d, a); });
            actionLayout->addWidget(loginBtn);
        } else {
            auto* logoutBtn = new ElaPushButton("登出");
            UiHelper::styleLinkButton(logoutBtn);
            connect(logoutBtn, &ElaPushButton::clicked, this,
                    [this, d = devName, a = app.appName]() { onLogout(d, a); });
            actionLayout->addWidget(logoutBtn);
        }

        auto* changePinBtn = new ElaPushButton("修改PIN");
        UiHelper::styleLinkButton(changePinBtn);
        connect(changePinBtn, &ElaPushButton::clicked, this,
                [this, d = devName, a = app.appName]() { onChangePin(d, a); });
        actionLayout->addWidget(changePinBtn);

        auto* unlockPinBtn = new ElaPushButton("解锁PIN");
        UiHelper::styleLinkButton(unlockPinBtn);
        connect(unlockPinBtn, &ElaPushButton::clicked, this,
                [this, d = devName, a = app.appName]() { onUnlockPin(d, a); });
        actionLayout->addWidget(unlockPinBtn);

        auto* deleteBtn = new ElaPushButton("删除");
        UiHelper::styleDangerLinkButton(deleteBtn);
        connect(deleteBtn, &ElaPushButton::clicked, this,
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

    CreateAppDialog dialog(this);
    if (dialog.exec() != QDialog::Accepted) {
        return;
    }

    QString appName = dialog.appName();
    QVariantMap args = dialog.toArgs();
    qDebug() << "[AppPage] 创建应用:" << appName << "args:" << args;

    auto result = AppService::instance().createApp(devName, appName, args);
    if (!result.isOk()) {
        MessageBox::error(this, "创建应用失败", result.error());
    } else {
        refreshApps();
    }
}

void AppPage::onDeleteApp(const QString& devName, const QString& appName) {
    auto* confirmDialog = new ElaContentDialog(this);
    confirmDialog->setWindowTitle("删除提示");
    confirmDialog->setMinimumWidth(500);
    confirmDialog->setLeftButtonText("取消");
    confirmDialog->setRightButtonText("确定");

    // 隐藏中间按钮
    confirmDialog->setMiddleButtonText("");
    auto buttons = confirmDialog->findChildren<ElaPushButton*>();
    if (buttons.size() >= 2) {
        buttons[1]->setVisible(false);
    }

    // 创建中心内容：图标 + 提示文字
    auto* centralWidget = new QWidget(confirmDialog);
    auto* layout = new QHBoxLayout(centralWidget);
    layout->setContentsMargins(20, 20, 20, 20);
    layout->setSpacing(16);

    // 警告图标
    auto* iconLabel = new QLabel("⚠️", centralWidget);
    iconLabel->setStyleSheet("font-size: 24px;");
    layout->addWidget(iconLabel);

    // 提示文字
    auto* textLabel = new QLabel(QString("确定要删除应用 %1 吗？此操作不可恢复！").arg(appName), centralWidget);
    textLabel->setStyleSheet("font-size: 14px; color: #000000;");
    textLabel->setWordWrap(true);
    layout->addWidget(textLabel, 1);

    confirmDialog->setCentralWidget(centralWidget);

    connect(confirmDialog, &ElaContentDialog::rightButtonClicked, this,
            [this, devName, appName]() {
                auto result = AppService::instance().deleteApp(devName, appName);
                if (!result.isOk()) {
                    MessageBox::error(this, "删除应用失败", result.error());
                } else {
                    refreshApps();
                }
            });

    confirmDialog->exec();
}

void AppPage::onLogin(const QString& devName, const QString& appName) {
    LoginDialog dialog(this);
    dialog.setWindowTitle(QString("登录应用 %1").arg(appName));

    if (dialog.exec() != QDialog::Accepted) {
        return;
    }

    QString selectedRole = dialog.role();
    QString inputPin = dialog.pin();
    qDebug() << "[onLogin] 尝试登录, app:" << appName << "role:" << selectedRole;

    auto result = AppService::instance().login(devName, appName, selectedRole, inputPin);
    if (result.isOk()) {
        qDebug() << "[onLogin] 登录成功";
        refreshApps();
        return;
    }
    MessageBox::error(this, "登录失败", result.error());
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
    dialog->setWindowTitle(QString("编辑应用 %1 的PIN码").arg(appName));
    dialog->resize(420, 0);
    UiHelper::styleDialog(dialog);

    auto* mainLayout = new QVBoxLayout(dialog);
    mainLayout->setContentsMargins(24, 24, 24, 24);
    mainLayout->setSpacing(4);

    // ---- 角色选择（必填）----
    auto* roleLabel = new QLabel(dialog);
    roleLabel->setTextFormat(Qt::RichText);
    roleLabel->setText(
        "<span style='color:#ff4d4f; font-size:14px;'>* </span>"
        "<span style='color:#000000; font-size:14px;'>角色</span>");
    mainLayout->addWidget(roleLabel);

    auto* roleLayout = new QHBoxLayout;
    roleLayout->setContentsMargins(0, 0, 0, 0);
    roleLayout->setSpacing(16);
    auto* adminRadio = new ElaRadioButton("管理员", dialog);
    auto* userRadio = new ElaRadioButton("用户", dialog);
    auto* roleGroup = new QButtonGroup(dialog);
    roleGroup->addButton(adminRadio);
    roleGroup->addButton(userRadio);
    userRadio->setChecked(true);
    roleLayout->addWidget(adminRadio);
    roleLayout->addWidget(userRadio);
    roleLayout->addStretch();
    mainLayout->addLayout(roleLayout);
    mainLayout->addSpacing(12);

    // ---- 原PIN码（必填）----
    auto* oldPinLabel = new QLabel(dialog);
    oldPinLabel->setTextFormat(Qt::RichText);
    oldPinLabel->setText(
        "<span style='color:#ff4d4f; font-size:14px;'>* </span>"
        "<span style='color:#000000; font-size:14px;'>原PIN码</span>");
    mainLayout->addWidget(oldPinLabel);

    auto* oldPinEdit = new ElaLineEdit(dialog);
    UiHelper::styleLineEdit(oldPinEdit);
    oldPinEdit->setEchoMode(QLineEdit::Password);
    oldPinEdit->setPlaceholderText("请输入原PIN码");
    mainLayout->addWidget(oldPinEdit);
    mainLayout->addSpacing(12);

    // ---- 新PIN码（必填）----
    auto* newPinLabel = new QLabel(dialog);
    newPinLabel->setTextFormat(Qt::RichText);
    newPinLabel->setText(
        "<span style='color:#ff4d4f; font-size:14px;'>* </span>"
        "<span style='color:#000000; font-size:14px;'>新PIN码</span>");
    mainLayout->addWidget(newPinLabel);

    auto* newPinEdit = new ElaLineEdit(dialog);
    UiHelper::styleLineEdit(newPinEdit);
    newPinEdit->setEchoMode(QLineEdit::Password);
    newPinEdit->setPlaceholderText("请输入新PIN码");
    mainLayout->addWidget(newPinEdit);
    mainLayout->addSpacing(16);

    // ---- 分隔线 ----
    mainLayout->addWidget(UiHelper::createDivider(dialog));

    // ---- 按钮 ----
    auto* btnLayout = new QHBoxLayout;
    btnLayout->addStretch();
    auto* cancelBtn = new ElaPushButton("取消", dialog);
    UiHelper::styleDefaultButton(cancelBtn);
    connect(cancelBtn, &ElaPushButton::clicked, dialog, &QDialog::reject);
    btnLayout->addWidget(cancelBtn);

    auto* okBtn = new ElaPushButton("确定", dialog);
    UiHelper::stylePrimaryButton(okBtn);
    okBtn->setEnabled(false);
    connect(okBtn, &ElaPushButton::clicked, dialog, &QDialog::accept);
    btnLayout->addWidget(okBtn);
    mainLayout->addLayout(btnLayout);

    // 输入内容变化时启用/禁用确定按钮
    auto validateInputs = [okBtn, oldPinEdit, newPinEdit]() {
        okBtn->setEnabled(!oldPinEdit->text().isEmpty() && !newPinEdit->text().isEmpty());
    };
    connect(oldPinEdit, &ElaLineEdit::textChanged, dialog, validateInputs);
    connect(newPinEdit, &ElaLineEdit::textChanged, dialog, validateInputs);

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
    dialog->setMinimumWidth(350);

    auto* mainLayout = new QVBoxLayout(dialog);
    auto* formLayout = new QFormLayout;

    auto* adminPinEdit = new ElaLineEdit(dialog);
    adminPinEdit->setEchoMode(QLineEdit::Password);
    formLayout->addRow("管理员 PIN:", adminPinEdit);

    auto* newUserPinEdit = new ElaLineEdit(dialog);
    newUserPinEdit->setEchoMode(QLineEdit::Password);
    formLayout->addRow("新用户 PIN:", newUserPinEdit);
    mainLayout->addLayout(formLayout);

    auto* btnLayout = new QHBoxLayout;
    btnLayout->addStretch();
    auto* cancelBtn = new ElaPushButton("取消", dialog);
    auto* okBtn = new ElaPushButton("确定", dialog);
    btnLayout->addWidget(cancelBtn);
    btnLayout->addWidget(okBtn);
    mainLayout->addLayout(btnLayout);

    connect(okBtn, &ElaPushButton::clicked, dialog, &QDialog::accept);
    connect(cancelBtn, &ElaPushButton::clicked, dialog, &QDialog::reject);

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
