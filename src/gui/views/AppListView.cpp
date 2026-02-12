/**
 * @file AppListView.cpp
 * @brief 应用列表子视图实现
 */

#include "AppListView.h"

#include <QDialog>
#include <QEvent>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QMouseEvent>
#include <QHeaderView>
#include <QVBoxLayout>

#include <ElaContentDialog.h>
#include <ElaLineEdit.h>
#include <ElaPushButton.h>
#include <ElaRadioButton.h>
#include <ElaText.h>

#include "gui/UiHelper.h"
#include "core/application/AppService.h"
#include "gui/dialogs/LoginDialog.h"
#include "gui/dialogs/MessageBox.h"

namespace wekey {

AppListView::AppListView(QWidget* parent) : QWidget(parent) {
    setupUi();
    connectSignals();
}

void AppListView::setDevice(const QString& devName) {
    devName_ = devName;
    titleText_->setText(QString("设备 %1 的应用列表").arg(devName_));
    refreshApps();
}

void AppListView::setupUi() {
    auto* mainLayout = new QVBoxLayout(this);
    mainLayout->setContentsMargins(0, 0, 0, 0);
    mainLayout->setSpacing(UiHelper::kSpaceMD);

    // 标题栏：返回箭头 + 标题
    auto* headerLayout = new QHBoxLayout;
    headerLayout->setSpacing(UiHelper::kSpaceSM);
    backButton_ = new QLabel("←", this);
    backButton_->setCursor(Qt::PointingHandCursor);
    backButton_->setStyleSheet(
        "QLabel { color: #000000; font-size: 20px; }"
        "QLabel:hover { color: #1677ff; }"
    );
    backButton_->installEventFilter(this);
    headerLayout->addWidget(backButton_);
    titleText_ = new ElaText("应用列表", this);
    titleText_->setTextPixelSize(20);
    headerLayout->addWidget(titleText_);
    headerLayout->addStretch();
    mainLayout->addLayout(headerLayout);

    // 操作栏：创建 + 刷新
    auto* actionLayout = new QHBoxLayout;
    createButton_ = new ElaPushButton("创建应用", this);
    UiHelper::stylePrimaryButton(createButton_);
    actionLayout->addWidget(createButton_);
    refreshButton_ = new ElaPushButton("刷新", this);
    UiHelper::styleDefaultButton(refreshButton_);
    actionLayout->addWidget(refreshButton_);
    actionLayout->addStretch();
    mainLayout->addLayout(actionLayout);

    // 应用表格
    table_ = new QTableWidget(0, 3, this);
    table_->setHorizontalHeaderLabels({"应用名称", "登录状态", "操作"});
    table_->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Stretch);
    table_->horizontalHeader()->setSectionResizeMode(1, QHeaderView::Fixed);
    table_->horizontalHeader()->setSectionResizeMode(2, QHeaderView::Fixed);
    table_->horizontalHeader()->resizeSection(2, 350);
    UiHelper::styleTable(table_);
    mainLayout->addWidget(table_, 1);
}

void AppListView::connectSignals() {
    // backButton_ 是 QLabel，点击通过 eventFilter 处理
    connect(createButton_, &ElaPushButton::clicked, this, &AppListView::onCreateApp);
    connect(refreshButton_, &ElaPushButton::clicked, this, &AppListView::refreshApps);
}

void AppListView::refreshApps() {
    if (refreshing_ || devName_.isEmpty()) return;
    refreshing_ = true;

    table_->setRowCount(0);

    auto result = AppService::instance().enumApps(devName_);
    if (!result.isOk()) {
        refreshing_ = false;
        return;
    }

    for (const auto& app : result.value()) {
        int row = table_->rowCount();
        table_->insertRow(row);

        table_->setItem(row, 0, new QTableWidgetItem(app.appName));
        // 登录状态 Tag
        auto* statusTag = app.isLoggedIn
            ? UiHelper::createSuccessTag("已登录")
            : UiHelper::createDefaultTag("未登录");
        table_->setCellWidget(row, 1, statusTag);

        // 操作链接（纯文字带颜色，无按钮边框）
        auto* actionWidget = new QWidget();
        auto* actionLayout = new QHBoxLayout(actionWidget);
        actionLayout->setContentsMargins(4, 2, 4, 2);
        actionLayout->setSpacing(16);

        if (!app.isLoggedIn) {
            auto* loginLink = UiHelper::createActionLink(ElaIconType::RightToBracket, "登录");
            connect(loginLink, &QLabel::linkActivated, this,
                    [this, a = app.appName]() { onLogin(a); });
            actionLayout->addWidget(loginLink);
        } else {
            auto* logoutLink = UiHelper::createActionLink(ElaIconType::RightFromBracket, "登出");
            connect(logoutLink, &QLabel::linkActivated, this,
                    [this, a = app.appName]() { onLogout(a); });
            actionLayout->addWidget(logoutLink);
        }

        auto* changePinLink = UiHelper::createActionLink(ElaIconType::PenToSquare, "编辑 PIN");
        connect(changePinLink, &QLabel::linkActivated, this,
                [this, a = app.appName]() { onChangePin(a); });
        actionLayout->addWidget(changePinLink);

        // 详情：未登录时灰色不可点击
        if (app.isLoggedIn) {
            auto* detailLink = UiHelper::createActionLink(ElaIconType::FileLines, "详情");
            connect(detailLink, &QLabel::linkActivated, this,
                    [this, a = app.appName]() { emit detailRequested(devName_, a); });
            actionLayout->addWidget(detailLink);
        } else {
            auto* detailLink = UiHelper::createDisabledLink(ElaIconType::FileLines, "详情");
            actionLayout->addWidget(detailLink);
        }

        auto* deleteLink = UiHelper::createDangerLink(ElaIconType::TrashCan, "删除");
        connect(deleteLink, &QLabel::linkActivated, this,
                [this, a = app.appName]() { onDeleteApp(a); });
        actionLayout->addWidget(deleteLink);

        actionLayout->addStretch();
        table_->setCellWidget(row, 2, actionWidget);
    }

    refreshing_ = false;
}

void AppListView::onCreateApp() {
    if (devName_.isEmpty()) {
        MessageBox::error(this, "创建应用失败", "未选择设备");
        return;
    }

    auto* dialog = new QDialog(this);
    dialog->setWindowTitle("创建应用");
    dialog->setMinimumWidth(300);
    auto* dlgLayout = new QVBoxLayout(dialog);
    auto* nameEdit = new ElaLineEdit(dialog);
    nameEdit->setPlaceholderText("请输入应用名称");
    dlgLayout->addWidget(nameEdit);
    auto* btnLayout = new QHBoxLayout;
    btnLayout->addStretch();
    auto* cancelBtn = new ElaPushButton("取消", dialog);
    auto* okBtn = new ElaPushButton("确定", dialog);
    btnLayout->addWidget(cancelBtn);
    btnLayout->addWidget(okBtn);
    dlgLayout->addLayout(btnLayout);
    connect(okBtn, &ElaPushButton::clicked, dialog, &QDialog::accept);
    connect(cancelBtn, &ElaPushButton::clicked, dialog, &QDialog::reject);

    if (dialog->exec() != QDialog::Accepted || nameEdit->text().isEmpty()) {
        dialog->deleteLater();
        return;
    }
    QString appName = nameEdit->text();
    dialog->deleteLater();

    QVariantMap args;
    auto result = AppService::instance().createApp(devName_, appName, args);
    if (!result.isOk()) {
        MessageBox::error(this, "创建应用失败", result.error());
    } else {
        refreshApps();
    }
}

void AppListView::onDeleteApp(const QString& appName) {
    auto* confirmDialog = new ElaContentDialog(this);
    confirmDialog->setLeftButtonText("取消");
    confirmDialog->setMiddleButtonText("");
    confirmDialog->setRightButtonText("删除");

    connect(confirmDialog, &ElaContentDialog::rightButtonClicked, this,
            [this, appName]() {
                auto result = AppService::instance().deleteApp(devName_, appName);
                if (!result.isOk()) {
                    MessageBox::error(this, "删除应用失败", result.error());
                } else {
                    refreshApps();
                }
            });

    confirmDialog->exec();
}

void AppListView::onLogin(const QString& appName) {
    LoginDialog dialog(this);

    // 获取当前角色的剩余尝试次数
    auto updateRetry = [&](const QString& role) {
        auto retryResult = AppService::instance().getRetryCount(devName_, appName, role);
        if (retryResult.isOk()) {
            qDebug() << "[onLogin] getRetryCount(" << role << "):" << retryResult.value();
            dialog.setRetryCount(retryResult.value());
        } else {
            qWarning() << "[onLogin] getRetryCount failed:" << retryResult.error().message();
            dialog.retryLabel()->setText("");
        }
    };
    updateRetry("user");

    // 切换角色时更新重试次数
    connect(dialog.userRadio(), &ElaRadioButton::toggled, &dialog, [&](bool checked) {
        if (checked) updateRetry("user");
    });
    connect(dialog.adminRadio(), &ElaRadioButton::toggled, &dialog, [&](bool checked) {
        if (checked) updateRetry("admin");
    });

    if (dialog.exec() != QDialog::Accepted) {
        return;
    }

    auto result = AppService::instance().login(devName_, appName, dialog.role(), dialog.pin());
    if (!result.isOk()) {
        MessageBox::error(this, "登录失败", result.error());
    } else {
        refreshApps();
    }
}

void AppListView::onLogout(const QString& appName) {
    auto result = AppService::instance().logout(devName_, appName);
    if (!result.isOk()) {
        MessageBox::error(this, "登出失败", result.error());
    } else {
        refreshApps();
    }
}

void AppListView::onChangePin(const QString& appName) {
    auto* dialog = new QDialog(this);
    dialog->setWindowTitle("修改 PIN");
    dialog->setMinimumWidth(350);

    auto* mainLayout = new QVBoxLayout(dialog);
    auto* formLayout = new QFormLayout;

    auto* userRadio = new ElaRadioButton("用户", dialog);
    auto* adminRadio = new ElaRadioButton("管理员", dialog);
    userRadio->setChecked(true);
    auto* roleLayout = new QHBoxLayout;
    roleLayout->addWidget(userRadio);
    roleLayout->addWidget(adminRadio);
    formLayout->addRow("角色:", roleLayout);

    auto* oldPinEdit = new ElaLineEdit(dialog);
    oldPinEdit->setEchoMode(QLineEdit::Password);
    formLayout->addRow("旧 PIN:", oldPinEdit);

    auto* newPinEdit = new ElaLineEdit(dialog);
    newPinEdit->setEchoMode(QLineEdit::Password);
    formLayout->addRow("新 PIN:", newPinEdit);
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

    QString role = adminRadio->isChecked() ? "admin" : "user";
    QString oldPin = oldPinEdit->text();
    QString newPin = newPinEdit->text();
    dialog->deleteLater();

    auto result = AppService::instance().changePin(devName_, appName, role, oldPin, newPin);
    if (!result.isOk()) {
        MessageBox::error(this, "修改 PIN 失败", result.error());
    } else {
        MessageBox::info(this, "成功", "PIN 已修改");
    }
}

void AppListView::onUnlockPin(const QString& appName) {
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

    auto result = AppService::instance().unlockPin(devName_, appName, adminPin, newUserPin, {});
    if (!result.isOk()) {
        MessageBox::error(this, "解锁 PIN 失败", result.error());
    } else {
        MessageBox::info(this, "成功", "PIN 已解锁");
        refreshApps();
    }
}

bool AppListView::eventFilter(QObject* obj, QEvent* event) {
    if (obj == backButton_ && event->type() == QEvent::MouseButtonRelease) {
        emit backRequested();
        return true;
    }
    return QWidget::eventFilter(obj, event);
}

}  // namespace wekey
