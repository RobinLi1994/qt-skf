/**
 * @file ContainerPage.cpp
 * @brief 容器管理页实现
 */

#include "ContainerPage.h"

#include <QFile>
#include <QFileDialog>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QInputDialog>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>
#include <QVBoxLayout>

#include "core/application/AppService.h"
#include "core/container/ContainerService.h"
#include "core/crypto/CertService.h"
#include "core/device/DeviceService.h"
#include "gui/dialogs/CsrDialog.h"
#include "gui/dialogs/ImportCertDialog.h"
#include "gui/dialogs/MessageBox.h"
#include "plugin/PluginManager.h"

namespace wekey {

ContainerPage::ContainerPage(QWidget* parent) : QWidget(parent) {
    setupUi();
    connectSignals();
    refreshDevices();
}

QComboBox* ContainerPage::deviceCombo() const { return deviceCombo_; }

QComboBox* ContainerPage::appCombo() const { return appCombo_; }

QTableWidget* ContainerPage::table() const { return table_; }

QPushButton* ContainerPage::createButton() const { return createButton_; }

QString ContainerPage::currentDevice() const { return deviceCombo_->currentText(); }

QString ContainerPage::currentApp() const { return appCombo_->currentText(); }

void ContainerPage::setupUi() {
    auto* layout = new QVBoxLayout(this);

    auto* titleLabel = new QLabel("容器管理");
    titleLabel->setObjectName("pageTitle");
    layout->addWidget(titleLabel);

    auto* filterLayout = new QHBoxLayout;
    filterLayout->addWidget(new QLabel("设备:"));
    deviceCombo_ = new QComboBox;
    filterLayout->addWidget(deviceCombo_, 1);
    filterLayout->addWidget(new QLabel("应用:"));
    appCombo_ = new QComboBox;
    filterLayout->addWidget(appCombo_, 1);
    layout->addLayout(filterLayout);

    createButton_ = new QPushButton("+ 创建容器");
    createButton_->setObjectName("primaryButton");
    layout->addWidget(createButton_, 0, Qt::AlignLeft);

    table_ = new QTableWidget(0, 5);
    table_->setHorizontalHeaderLabels({"容器名称", "密钥类型", "密钥状态", "证书状态", "操作"});
    table_->verticalHeader()->setVisible(false);
    table_->verticalHeader()->setDefaultSectionSize(36);
    table_->horizontalHeader()->setSectionResizeMode(0, QHeaderView::ResizeToContents);
    table_->horizontalHeader()->setSectionResizeMode(1, QHeaderView::ResizeToContents);
    table_->horizontalHeader()->setSectionResizeMode(2, QHeaderView::ResizeToContents);
    table_->horizontalHeader()->setSectionResizeMode(3, QHeaderView::ResizeToContents);
    table_->horizontalHeader()->setSectionResizeMode(4, QHeaderView::Stretch);
    table_->setSelectionBehavior(QAbstractItemView::SelectRows);
    table_->setEditTriggers(QAbstractItemView::NoEditTriggers);
    layout->addWidget(table_);
}

void ContainerPage::connectSignals() {
    connect(createButton_, &QPushButton::clicked, this, &ContainerPage::onCreateContainer);
    connect(deviceCombo_, &QComboBox::currentTextChanged, this, [this]() {
        refreshApps();
    });
    connect(appCombo_, &QComboBox::currentTextChanged, this, [this]() {
        refreshContainers();
    });

    auto& ds = DeviceService::instance();
    connect(&ds, &DeviceService::deviceListChanged, this, &ContainerPage::refreshDevices);

    auto& pm = PluginManager::instance();
    connect(&pm, &PluginManager::activePluginChanged, this, &ContainerPage::refreshDevices);
}

void ContainerPage::refreshDevices() {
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

void ContainerPage::refreshApps() {
    if (refreshingApps_) return;
    refreshingApps_ = true;

    QString prev = appCombo_->currentText();
    appCombo_->blockSignals(true);
    appCombo_->clear();

    QString devName = currentDevice();
    if (!devName.isEmpty()) {
        auto result = AppService::instance().enumApps(devName);
        if (result.isOk()) {
            for (const auto& app : result.value()) {
                appCombo_->addItem(app.appName);
            }
        }
    }

    int idx = appCombo_->findText(prev);
    if (idx >= 0) {
        appCombo_->setCurrentIndex(idx);
    }
    appCombo_->blockSignals(false);

    refreshingApps_ = false;
    refreshContainers();
}

void ContainerPage::refreshContainers() {
    if (refreshingContainers_) return;
    refreshingContainers_ = true;

    table_->setRowCount(0);

    QString devName = currentDevice();
    QString appName = currentApp();
    if (devName.isEmpty() || appName.isEmpty()) {
        refreshingContainers_ = false;
        return;
    }

    auto result = ContainerService::instance().enumContainers(devName, appName);
    if (!result.isOk()) {
        refreshingContainers_ = false;
        return;
    }

    for (const auto& c : result.value()) {
        int row = table_->rowCount();
        table_->insertRow(row);

        table_->setItem(row, 0, new QTableWidgetItem(c.containerName));

        QString keyTypeStr;
        switch (c.keyType) {
            case ContainerInfo::KeyType::SM2: keyTypeStr = "SM2"; break;
            case ContainerInfo::KeyType::RSA: keyTypeStr = "RSA"; break;
            default: keyTypeStr = "未知"; break;
        }
        table_->setItem(row, 1, new QTableWidgetItem(keyTypeStr));
        table_->setItem(row, 2, new QTableWidgetItem(c.keyGenerated ? "已生成" : "未生成"));
        table_->setItem(row, 3, new QTableWidgetItem(c.certImported ? "已导入" : "未导入"));

        auto* actionWidget = new QWidget();
        auto* actionLayout = new QHBoxLayout(actionWidget);
        actionLayout->setContentsMargins(2, 2, 2, 2);

        auto* genCsrBtn = new QPushButton("生成CSR");
        genCsrBtn->setObjectName("genCsrButton");
        connect(genCsrBtn, &QPushButton::clicked, this,
                [this, d = devName, a = appName, cn = c.containerName]() { onGenCsr(d, a, cn); });
        actionLayout->addWidget(genCsrBtn);

        auto* importCertBtn = new QPushButton("导入证书");
        importCertBtn->setObjectName("importCertButton");
        connect(importCertBtn, &QPushButton::clicked, this,
                [this, d = devName, a = appName, cn = c.containerName]() { onImportCert(d, a, cn); });
        actionLayout->addWidget(importCertBtn);

        auto* exportCertBtn = new QPushButton("导出证书");
        exportCertBtn->setObjectName("exportCertButton");
        connect(exportCertBtn, &QPushButton::clicked, this,
                [this, d = devName, a = appName, cn = c.containerName]() { onExportCert(d, a, cn); });
        actionLayout->addWidget(exportCertBtn);

        auto* deleteBtn = new QPushButton("删除");
        deleteBtn->setObjectName("deleteButton");
        connect(deleteBtn, &QPushButton::clicked, this,
                [this, d = devName, a = appName, cn = c.containerName]() { onDeleteContainer(d, a, cn); });
        actionLayout->addWidget(deleteBtn);

        table_->setCellWidget(row, 4, actionWidget);
    }

    refreshingContainers_ = false;
}

void ContainerPage::onCreateContainer() {
    QString devName = currentDevice();
    QString appName = currentApp();
    if (devName.isEmpty() || appName.isEmpty()) {
        MessageBox::error(this, "创建容器失败", "请先选择设备和应用");
        return;
    }

    bool ok = false;
    QString name = QInputDialog::getText(this, "创建容器", "容器名称:",
                                         QLineEdit::Normal, QString(), &ok);
    if (!ok || name.isEmpty()) {
        return;
    }

    auto result = ContainerService::instance().createContainer(devName, appName, name);
    if (!result.isOk()) {
        MessageBox::error(this, "创建容器失败", result.error());
    } else {
        refreshContainers();
    }
}

void ContainerPage::onDeleteContainer(const QString& devName, const QString& appName,
                                       const QString& containerName) {
    auto reply = QMessageBox::question(this, "确认删除",
                                       QString("确定要删除容器 \"%1\" 吗?").arg(containerName));
    if (reply != QMessageBox::Yes) {
        return;
    }

    auto result = ContainerService::instance().deleteContainer(devName, appName, containerName);
    if (!result.isOk()) {
        MessageBox::error(this, "删除容器失败", result.error());
    } else {
        refreshContainers();
    }
}

void ContainerPage::onGenCsr(const QString& devName, const QString& appName,
                              const QString& containerName) {
    CsrDialog dialog(this);

    if (dialog.exec() != QDialog::Accepted) {
        return;
    }

    if (dialog.regenerateKey()) {
        auto keyResult = CertService::instance().generateKeyPair(devName, appName, containerName,
                                                                  dialog.keyType());
        if (!keyResult.isOk()) {
            MessageBox::error(this, "生成密钥失败", keyResult.error());
            return;
        }
    }

    MessageBox::info(this, "成功", "密钥对已生成");
    refreshContainers();
}

void ContainerPage::onImportCert(const QString& devName, const QString& appName,
                                  const QString& containerName) {
    ImportCertDialog dialog(this);

    if (dialog.exec() != QDialog::Accepted) {
        return;
    }

    QByteArray certData = dialog.certPem().toUtf8();
    auto result = CertService::instance().importCert(devName, appName, containerName, certData, true);
    if (!result.isOk()) {
        MessageBox::error(this, "导入证书失败", result.error());
    } else {
        MessageBox::info(this, "成功", "证书已导入");
        refreshContainers();
    }
}

void ContainerPage::onExportCert(const QString& devName, const QString& appName,
                                  const QString& containerName) {
    auto result = CertService::instance().exportCert(devName, appName, containerName, true);
    if (!result.isOk()) {
        MessageBox::error(this, "导出证书失败", result.error());
        return;
    }

    QString filePath = QFileDialog::getSaveFileName(this, "保存证书", QString(), "PEM 文件 (*.pem);;所有文件 (*)");
    if (filePath.isEmpty()) {
        return;
    }

    QFile file(filePath);
    if (!file.open(QIODevice::WriteOnly)) {
        MessageBox::error(this, "导出证书失败", "无法写入文件: " + filePath);
        return;
    }

    file.write(result.value());
    file.close();
    MessageBox::info(this, "成功", "证书已导出到: " + filePath);
}

}  // namespace wekey
