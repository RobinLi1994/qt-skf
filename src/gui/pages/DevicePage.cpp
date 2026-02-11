/**
 * @file DevicePage.cpp
 * @brief 设备管理页实现
 */

#include "DevicePage.h"

#include <QDialog>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QVBoxLayout>

#include <ElaLineEdit.h>
#include <ElaPushButton.h>
#include <ElaScrollPageArea.h>
#include <ElaText.h>

#include "gui/UiHelper.h"
#include "core/device/DeviceService.h"
#include "gui/dialogs/MessageBox.h"
#include "plugin/PluginManager.h"

namespace wekey {

DevicePage::DevicePage(QWidget* parent) : ElaScrollPage(parent) {
    setWindowTitle("设备管理");
    setTitleVisible(false);
    setupUi();
    connectSignals();
    refreshTable();
}

QTableWidget* DevicePage::table() const { return table_; }

ElaPushButton* DevicePage::refreshButton() const { return refreshButton_; }

ElaScrollPageArea* DevicePage::detailsGroup() const { return detailsGroup_; }

void DevicePage::setupUi() {
    // 操作栏
    auto* headerArea = new ElaScrollPageArea(this);
    UiHelper::styleCard(headerArea);
    auto* headerLayout = new QHBoxLayout(headerArea);
    auto* descText = new ElaText("查看和管理已连接的 SKF 设备", this);
    descText->setTextStyle(ElaTextType::Body);
    descText->setWordWrap(false);
    headerLayout->addWidget(descText);
    headerLayout->addStretch();
    refreshButton_ = new ElaPushButton("刷新", this);
    UiHelper::styleDefaultButton(refreshButton_);
    headerLayout->addWidget(refreshButton_);

    // 表格
    table_ = new QTableWidget(0, 4, this);
    table_->setHorizontalHeaderLabels({"序列号", "标签", "制造商", "操作"});
    table_->horizontalHeader()->setSectionResizeMode(0, QHeaderView::ResizeToContents);
    table_->horizontalHeader()->setSectionResizeMode(1, QHeaderView::Stretch);
    table_->horizontalHeader()->setSectionResizeMode(2, QHeaderView::ResizeToContents);
    table_->horizontalHeader()->setSectionResizeMode(3, QHeaderView::Stretch);
    UiHelper::styleTable(table_);

    // 设备详情
    detailsGroup_ = new ElaScrollPageArea(this);
    UiHelper::styleCard(detailsGroup_);
    auto* detailsLayout = new QVBoxLayout(detailsGroup_);
    auto* detailsTitle = new ElaText("设备详情", this);
    detailsTitle->setTextStyle(ElaTextType::BodyStrong);
    detailsLayout->addWidget(detailsTitle);

    auto* detailsForm = new QFormLayout;
    detailsForm->setSpacing(UiHelper::kSpaceSM);
    manufacturerValue_ = new ElaText("-", this);
    manufacturerValue_->setTextStyle(ElaTextType::Body);
    hwVersionValue_ = new ElaText("-", this);
    hwVersionValue_->setTextStyle(ElaTextType::Body);
    fwVersionValue_ = new ElaText("-", this);
    fwVersionValue_->setTextStyle(ElaTextType::Body);
    detailsForm->addRow("制造商:", manufacturerValue_);
    detailsForm->addRow("硬件版本:", hwVersionValue_);
    detailsForm->addRow("固件版本:", fwVersionValue_);
    detailsLayout->addLayout(detailsForm);

    // 组装到中心区域
    auto* centralWidget = new QWidget(this);
    auto* centerLayout = new QVBoxLayout(centralWidget);
    centerLayout->setContentsMargins(0, 0, 0, 0);
    centerLayout->setSpacing(UiHelper::kSpaceMD);
    centerLayout->addWidget(headerArea);
    centerLayout->addWidget(table_, 1);
    centerLayout->addWidget(detailsGroup_);
    addCentralWidget(centralWidget, true, true, 0);
}

void DevicePage::connectSignals() {
    connect(refreshButton_, &ElaPushButton::clicked, this, &DevicePage::refreshTable);

    auto& ds = DeviceService::instance();
    connect(&ds, &DeviceService::deviceListChanged, this, &DevicePage::refreshTable);
    connect(&ds, &DeviceService::deviceInserted, this, [this](const QString& /*devName*/) {
        refreshTable();
    });
    connect(&ds, &DeviceService::deviceRemoved, this, [this](const QString& /*devName*/) {
        refreshTable();
    });

    auto& pm = PluginManager::instance();
    connect(&pm, &PluginManager::activePluginChanged, this, &DevicePage::refreshTable);

    connect(table_, &QTableWidget::currentCellChanged, this,
            [this](int row, int /*col*/, int /*prevRow*/, int /*prevCol*/) {
                updateDetails(row);
            });
}

void DevicePage::refreshTable() {
    if (refreshing_) return;
    refreshing_ = true;

    table_->setRowCount(0);
    devices_.clear();

    auto result = DeviceService::instance().enumDevices(false);
    if (!result.isOk()) {
        return;
    }

    devices_ = result.value();
    for (const auto& dev : devices_) {
        int row = table_->rowCount();
        table_->insertRow(row);

        table_->setItem(row, 0, new QTableWidgetItem(dev.serialNumber));
        table_->setItem(row, 1, new QTableWidgetItem(dev.label));
        table_->setItem(row, 2, new QTableWidgetItem(dev.manufacturer));

        auto* actionWidget = new QWidget();
        auto* actionLayout = new QHBoxLayout(actionWidget);
        actionLayout->setContentsMargins(2, 2, 2, 2);

        auto* setLabelBtn = new ElaPushButton("设置标签");
        UiHelper::styleLinkButton(setLabelBtn);
        connect(setLabelBtn, &ElaPushButton::clicked, this, [this, name = dev.deviceName]() {
            onSetLabel(name);
        });
        actionLayout->addWidget(setLabelBtn);

        auto* changeAuthBtn = new ElaPushButton("修改认证");
        UiHelper::styleLinkButton(changeAuthBtn);
        connect(changeAuthBtn, &ElaPushButton::clicked, this, [this, name = dev.deviceName]() {
            onChangeAuth(name);
        });
        actionLayout->addWidget(changeAuthBtn);

        table_->setCellWidget(row, 3, actionWidget);
    }

    refreshing_ = false;
}

void DevicePage::updateDetails(int row) {
    if (row < 0 || row >= devices_.size()) {
        manufacturerValue_->setText("-");
        hwVersionValue_->setText("-");
        fwVersionValue_->setText("-");
        return;
    }

    const auto& dev = devices_.at(row);
    manufacturerValue_->setText(dev.manufacturer);
    hwVersionValue_->setText(dev.hardwareVersion);
    fwVersionValue_->setText(dev.firmwareVersion);
}

void DevicePage::onSetLabel(const QString& devName) {
    auto* dialog = new QDialog(this);
    dialog->setWindowTitle("设置设备标签");
    dialog->setMinimumWidth(300);

    auto* layout = new QVBoxLayout(dialog);
    auto* labelEdit = new ElaLineEdit(dialog);
    labelEdit->setPlaceholderText("请输入新标签");
    layout->addWidget(labelEdit);

    auto* btnLayout = new QHBoxLayout;
    btnLayout->addStretch();
    auto* cancelBtn = new ElaPushButton("取消", dialog);
    auto* okBtn = new ElaPushButton("确定", dialog);
    btnLayout->addWidget(cancelBtn);
    btnLayout->addWidget(okBtn);
    layout->addLayout(btnLayout);

    connect(okBtn, &ElaPushButton::clicked, dialog, &QDialog::accept);
    connect(cancelBtn, &ElaPushButton::clicked, dialog, &QDialog::reject);

    if (dialog->exec() != QDialog::Accepted || labelEdit->text().isEmpty()) {
        dialog->deleteLater();
        return;
    }

    QString newLabel = labelEdit->text();
    dialog->deleteLater();

    auto result = DeviceService::instance().setDeviceLabel(devName, newLabel);
    if (!result.isOk()) {
        MessageBox::error(this, "设置标签失败", result.error());
    } else {
        refreshTable();
    }
}

void DevicePage::onChangeAuth(const QString& devName) {
    auto* dialog = new QDialog(this);
    dialog->setWindowTitle("修改设备认证密钥");
    dialog->setMinimumWidth(350);

    auto* layout = new QVBoxLayout(dialog);
    auto* formLayout = new QFormLayout;
    auto* oldPinEdit = new ElaLineEdit(dialog);
    oldPinEdit->setEchoMode(QLineEdit::Password);
    formLayout->addRow("旧密钥:", oldPinEdit);
    auto* newPinEdit = new ElaLineEdit(dialog);
    newPinEdit->setEchoMode(QLineEdit::Password);
    formLayout->addRow("新密钥:", newPinEdit);
    layout->addLayout(formLayout);

    auto* btnLayout = new QHBoxLayout;
    btnLayout->addStretch();
    auto* cancelBtn = new ElaPushButton("取消", dialog);
    auto* okBtn = new ElaPushButton("确定", dialog);
    btnLayout->addWidget(cancelBtn);
    btnLayout->addWidget(okBtn);
    layout->addLayout(btnLayout);

    connect(okBtn, &ElaPushButton::clicked, dialog, &QDialog::accept);
    connect(cancelBtn, &ElaPushButton::clicked, dialog, &QDialog::reject);

    if (dialog->exec() != QDialog::Accepted) {
        dialog->deleteLater();
        return;
    }

    QString oldPin = oldPinEdit->text();
    QString newPin = newPinEdit->text();
    dialog->deleteLater();

    auto result = DeviceService::instance().changeDeviceAuth(devName, oldPin, newPin);
    if (!result.isOk()) {
        MessageBox::error(this, "修改认证密钥失败", result.error());
    } else {
        MessageBox::info(this, "成功", "设备认证密钥已修改");
    }
}

}  // namespace wekey
