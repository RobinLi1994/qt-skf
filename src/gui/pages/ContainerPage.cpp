/**
 * @file ContainerPage.cpp
 * @brief 容器管理页实现
 */

#include "ContainerPage.h"

#include <QFile>
#include <QFileDialog>
#include <QDialog>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QVBoxLayout>

#include <ElaComboBox.h>
#include <ElaContentDialog.h>
#include <ElaLineEdit.h>
#include <ElaPushButton.h>
#include <ElaScrollPageArea.h>
#include <ElaText.h>

#include "gui/UiHelper.h"
#include "core/application/AppService.h"
#include "core/container/ContainerService.h"
#include "core/crypto/CertService.h"
#include "core/device/DeviceService.h"
#include "gui/dialogs/CsrDialog.h"
#include "gui/dialogs/ImportCertDialog.h"
#include "gui/dialogs/MessageBox.h"
#include "plugin/PluginManager.h"

namespace wekey {

ContainerPage::ContainerPage(QWidget* parent) : ElaScrollPage(parent) {
    setWindowTitle("容器管理");
    setTitleVisible(false);
    setupUi();
    connectSignals();
    refreshDevices();
}

ElaComboBox* ContainerPage::deviceCombo() const { return deviceCombo_; }

ElaComboBox* ContainerPage::appCombo() const { return appCombo_; }

QTableWidget* ContainerPage::table() const { return table_; }

ElaPushButton* ContainerPage::createButton() const { return createButton_; }

QString ContainerPage::currentDevice() const { return deviceCombo_->currentText(); }

QString ContainerPage::currentApp() const { return appCombo_->currentText(); }

void ContainerPage::setupUi() {
    // 筛选区域
    auto* filterArea = new ElaScrollPageArea(this);
    UiHelper::styleCard(filterArea);
    auto* filterLayout = new QHBoxLayout(filterArea);
    auto* devLabel = new ElaText("设备:", this);
    devLabel->setTextStyle(ElaTextType::Body);
    filterLayout->addWidget(devLabel);
    deviceCombo_ = new ElaComboBox(this);
    UiHelper::styleComboBox(deviceCombo_);
    deviceCombo_->setMinimumWidth(160);
    deviceCombo_->setMaximumWidth(260);
    filterLayout->addWidget(deviceCombo_);
    auto* appLabel = new ElaText("应用:", this);
    appLabel->setTextStyle(ElaTextType::Body);
    filterLayout->addWidget(appLabel);
    appCombo_ = new ElaComboBox(this);
    UiHelper::styleComboBox(appCombo_);
    appCombo_->setMinimumWidth(120);
    appCombo_->setMaximumWidth(200);
    filterLayout->addWidget(appCombo_);
    filterLayout->addStretch();
    createButton_ = new ElaPushButton("创建容器", this);
    UiHelper::stylePrimaryButton(createButton_);
    filterLayout->addWidget(createButton_);

    // 表格
    table_ = new QTableWidget(0, 5, this);
    table_->setHorizontalHeaderLabels({"容器名称", "密钥类型", "密钥状态", "证书状态", "操作"});
    table_->horizontalHeader()->setSectionResizeMode(0, QHeaderView::ResizeToContents);
    table_->horizontalHeader()->setSectionResizeMode(1, QHeaderView::ResizeToContents);
    table_->horizontalHeader()->setSectionResizeMode(2, QHeaderView::ResizeToContents);
    table_->horizontalHeader()->setSectionResizeMode(3, QHeaderView::ResizeToContents);
    table_->horizontalHeader()->setSectionResizeMode(4, QHeaderView::Fixed);
    table_->horizontalHeader()->resizeSection(4, 250);
    UiHelper::styleTable(table_);

    // 组装到中心区域
    auto* centralWidget = new QWidget(this);
    auto* centerLayout = new QVBoxLayout(centralWidget);
    centerLayout->setContentsMargins(0, 0, 0, 0);
    centerLayout->setSpacing(UiHelper::kSpaceMD);
    centerLayout->addWidget(filterArea);
    centerLayout->addWidget(table_, 1);
    addCentralWidget(centralWidget, true, true, 0);
}

void ContainerPage::connectSignals() {
    connect(createButton_, &ElaPushButton::clicked, this, &ContainerPage::onCreateContainer);
    connect(deviceCombo_, &ElaComboBox::currentTextChanged, this, [this]() {
        refreshApps();
    });
    connect(appCombo_, &ElaComboBox::currentTextChanged, this, [this]() {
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
        // 密钥类型用信息 Tag
        table_->setCellWidget(row, 1, UiHelper::createInfoTag(keyTypeStr));
        // 密钥状态用 Tag
        table_->setCellWidget(row, 2, c.keyGenerated
            ? UiHelper::createSuccessTag("已生成")
            : UiHelper::createDefaultTag("未生成"));
        // 证书状态用 Tag
        table_->setCellWidget(row, 3, c.certImported
            ? UiHelper::createSuccessTag("已导入")
            : UiHelper::createDefaultTag("未导入"));

        auto* actionWidget = new QWidget();
        auto* actionLayout = new QHBoxLayout(actionWidget);
        actionLayout->setContentsMargins(2, 2, 2, 2);

        auto* genCsrBtn = new ElaPushButton("生成CSR");
        UiHelper::styleLinkButton(genCsrBtn);
        connect(genCsrBtn, &ElaPushButton::clicked, this,
                [this, d = devName, a = appName, cn = c.containerName]() { onGenCsr(d, a, cn); });
        actionLayout->addWidget(genCsrBtn);

        auto* importCertBtn = new ElaPushButton("导入证书");
        UiHelper::styleLinkButton(importCertBtn);
        connect(importCertBtn, &ElaPushButton::clicked, this,
                [this, d = devName, a = appName, cn = c.containerName]() { onImportCert(d, a, cn); });
        actionLayout->addWidget(importCertBtn);

        auto* exportCertBtn = new ElaPushButton("导出证书");
        UiHelper::styleLinkButton(exportCertBtn);
        connect(exportCertBtn, &ElaPushButton::clicked, this,
                [this, d = devName, a = appName, cn = c.containerName]() { onExportCert(d, a, cn); });
        actionLayout->addWidget(exportCertBtn);

        auto* deleteBtn = new ElaPushButton("删除");
        UiHelper::styleDangerLinkButton(deleteBtn);
        connect(deleteBtn, &ElaPushButton::clicked, this,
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

    auto* dialog = new QDialog(this);
    dialog->setWindowTitle("创建容器");
    dialog->setMinimumWidth(300);
    auto* dlgLayout = new QVBoxLayout(dialog);
    auto* nameEdit = new ElaLineEdit(dialog);
    nameEdit->setPlaceholderText("请输入容器名称");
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
    QString name = nameEdit->text();
    dialog->deleteLater();

    auto result = ContainerService::instance().createContainer(devName, appName, name);
    if (!result.isOk()) {
        MessageBox::error(this, "创建容器失败", result.error());
    } else {
        refreshContainers();
    }
}

void ContainerPage::onDeleteContainer(const QString& devName, const QString& appName,
                                       const QString& containerName) {
    auto* confirmDialog = new ElaContentDialog(this);
    confirmDialog->setLeftButtonText("取消");
    confirmDialog->setMiddleButtonText("");
    confirmDialog->setRightButtonText("删除");

    connect(confirmDialog, &ElaContentDialog::rightButtonClicked, this,
            [this, devName, appName, containerName]() {
                auto result = ContainerService::instance().deleteContainer(devName, appName, containerName);
                if (!result.isOk()) {
                    MessageBox::error(this, "删除容器失败", result.error());
                } else {
                    refreshContainers();
                }
            });

    confirmDialog->exec();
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
