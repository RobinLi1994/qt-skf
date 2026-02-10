/**
 * @file DevicePage.cpp
 * @brief 设备管理页实现
 */

#include "DevicePage.h"

#include <QDialog>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QInputDialog>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QVBoxLayout>

#include "core/device/DeviceService.h"
#include "gui/dialogs/MessageBox.h"
#include "plugin/PluginManager.h"

namespace wekey {

DevicePage::DevicePage(QWidget* parent) : QWidget(parent) {
    setupUi();
    connectSignals();
    refreshTable();
}

QTableWidget* DevicePage::table() const { return table_; }

QPushButton* DevicePage::refreshButton() const { return refreshButton_; }

QGroupBox* DevicePage::detailsGroup() const { return detailsGroup_; }

void DevicePage::setupUi() {
    auto* layout = new QVBoxLayout(this);

    auto* headerLayout = new QHBoxLayout;
    auto* titleLabel = new QLabel("设备管理");
    titleLabel->setObjectName("pageTitle");
    headerLayout->addWidget(titleLabel);
    headerLayout->addStretch();
    refreshButton_ = new QPushButton("刷新");
    refreshButton_->setObjectName("secondaryButton");
    headerLayout->addWidget(refreshButton_);
    layout->addLayout(headerLayout);

    table_ = new QTableWidget(0, 4);
    table_->setHorizontalHeaderLabels({"序列号", "标签", "制造商", "操作"});
    table_->verticalHeader()->setVisible(false);
    table_->verticalHeader()->setDefaultSectionSize(36);
    table_->horizontalHeader()->setSectionResizeMode(0, QHeaderView::ResizeToContents);
    table_->horizontalHeader()->setSectionResizeMode(1, QHeaderView::ResizeToContents);
    table_->horizontalHeader()->setSectionResizeMode(2, QHeaderView::ResizeToContents);
    table_->horizontalHeader()->setSectionResizeMode(3, QHeaderView::Stretch);
    table_->setSelectionBehavior(QAbstractItemView::SelectRows);
    table_->setEditTriggers(QAbstractItemView::NoEditTriggers);
    layout->addWidget(table_);

    detailsGroup_ = new QGroupBox("设备详情");
    auto* detailsLayout = new QFormLayout(detailsGroup_);
    manufacturerValue_ = new QLabel("-");
    hwVersionValue_ = new QLabel("-");
    fwVersionValue_ = new QLabel("-");
    detailsLayout->addRow("制造商:", manufacturerValue_);
    detailsLayout->addRow("硬件版本:", hwVersionValue_);
    detailsLayout->addRow("固件版本:", fwVersionValue_);
    layout->addWidget(detailsGroup_);
}

void DevicePage::connectSignals() {
    connect(refreshButton_, &QPushButton::clicked, this, &DevicePage::refreshTable);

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

        auto* setLabelBtn = new QPushButton("设置标签");
        setLabelBtn->setObjectName("setLabelButton");
        connect(setLabelBtn, &QPushButton::clicked, this, [this, name = dev.deviceName]() {
            onSetLabel(name);
        });
        actionLayout->addWidget(setLabelBtn);

        auto* changeAuthBtn = new QPushButton("修改认证");
        changeAuthBtn->setObjectName("changeAuthButton");
        connect(changeAuthBtn, &QPushButton::clicked, this, [this, name = dev.deviceName]() {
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
    bool ok = false;
    QString newLabel = QInputDialog::getText(this, "设置设备标签", "新标签:", QLineEdit::Normal,
                                             QString(), &ok);
    if (!ok || newLabel.isEmpty()) {
        return;
    }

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

    auto* formLayout = new QFormLayout(dialog);
    auto* oldPinEdit = new QLineEdit;
    oldPinEdit->setEchoMode(QLineEdit::Password);
    formLayout->addRow("旧密钥:", oldPinEdit);
    auto* newPinEdit = new QLineEdit;
    newPinEdit->setEchoMode(QLineEdit::Password);
    formLayout->addRow("新密钥:", newPinEdit);

    auto* buttonBox = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    formLayout->addRow(buttonBox);

    connect(buttonBox, &QDialogButtonBox::accepted, dialog, &QDialog::accept);
    connect(buttonBox, &QDialogButtonBox::rejected, dialog, &QDialog::reject);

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
