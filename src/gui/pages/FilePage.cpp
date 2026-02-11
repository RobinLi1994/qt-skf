/**
 * @file FilePage.cpp
 * @brief 文件管理页实现
 */

#include "FilePage.h"

#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QHeaderView>
#include <QFileDialog>

#include <ElaComboBox.h>
#include <ElaContentDialog.h>
#include <ElaMessageBar.h>
#include <ElaPushButton.h>
#include <ElaScrollPageArea.h>
#include <ElaText.h>

#include "gui/UiHelper.h"
#include "core/device/DeviceService.h"
#include "core/application/AppService.h"
#include "core/file/FileService.h"
#include "dialogs/CreateFileDialog.h"

namespace wekey {

FilePage::FilePage(QWidget* parent) : ElaScrollPage(parent) {
    setWindowTitle("文件管理");
    setTitleVisible(false);
    setupUi();
    loadDevices();
}

void FilePage::setupUi() {
    // 筛选区域
    auto* selectorArea = new ElaScrollPageArea(this);
    UiHelper::styleCard(selectorArea);
    auto* selectorLayout = new QHBoxLayout(selectorArea);
    auto* devLabel = new ElaText("设备:", this);
    devLabel->setTextStyle(ElaTextType::Body);
    selectorLayout->addWidget(devLabel);
    deviceComboBox_ = new ElaComboBox(this);
    UiHelper::styleComboBox(deviceComboBox_);
    deviceComboBox_->setMinimumWidth(160);
    deviceComboBox_->setMaximumWidth(260);
    connect(deviceComboBox_, QOverload<int>::of(&ElaComboBox::currentIndexChanged),
            this, &FilePage::onDeviceChanged);
    selectorLayout->addWidget(deviceComboBox_);
    auto* appLabel = new ElaText("应用:", this);
    appLabel->setTextStyle(ElaTextType::Body);
    selectorLayout->addWidget(appLabel);
    appComboBox_ = new ElaComboBox(this);
    UiHelper::styleComboBox(appComboBox_);
    appComboBox_->setMinimumWidth(120);
    appComboBox_->setMaximumWidth(200);
    connect(appComboBox_, QOverload<int>::of(&ElaComboBox::currentIndexChanged),
            this, &FilePage::onAppChanged);
    selectorLayout->addWidget(appComboBox_);
    selectorLayout->addStretch();

    // 按钮区域
    auto* buttonArea = new ElaScrollPageArea(this);
    UiHelper::styleCard(buttonArea);
    auto* buttonLayout = new QHBoxLayout(buttonArea);
    auto* descText = new ElaText("管理设备内的文件：创建、读取、删除", this);
    descText->setTextStyle(ElaTextType::Body);
    descText->setWordWrap(false);
    buttonLayout->addWidget(descText);
    buttonLayout->addStretch();
    createButton_ = new ElaPushButton("创建文件", this);
    UiHelper::stylePrimaryButton(createButton_);
    connect(createButton_, &ElaPushButton::clicked, this, &FilePage::onCreateFileClicked);
    buttonLayout->addWidget(createButton_);
    refreshButton_ = new ElaPushButton("刷新", this);
    UiHelper::styleDefaultButton(refreshButton_);
    connect(refreshButton_, &ElaPushButton::clicked, this, &FilePage::onRefreshClicked);
    buttonLayout->addWidget(refreshButton_);

    // 文件列表表格
    fileTable_ = new QTableWidget(this);
    fileTable_->setColumnCount(3);
    fileTable_->setHorizontalHeaderLabels({"文件名", "大小", "操作"});
    fileTable_->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Stretch);
    fileTable_->horizontalHeader()->setSectionResizeMode(1, QHeaderView::ResizeToContents);
    fileTable_->horizontalHeader()->setSectionResizeMode(2, QHeaderView::ResizeToContents);
    fileTable_->setSelectionMode(QAbstractItemView::SingleSelection);
    UiHelper::styleTable(fileTable_);

    // 组装到中心区域
    auto* centralWidget = new QWidget(this);
    auto* centerLayout = new QVBoxLayout(centralWidget);
    centerLayout->setContentsMargins(0, 0, 0, 0);
    centerLayout->setSpacing(UiHelper::kSpaceMD);
    centerLayout->addWidget(selectorArea);
    centerLayout->addWidget(buttonArea);
    centerLayout->addWidget(fileTable_, 1);
    addCentralWidget(centralWidget, true, true, 0);

    // 初始状态：禁用按钮
    createButton_->setEnabled(false);
    appComboBox_->setEnabled(false);
}

void FilePage::loadDevices() {
    deviceComboBox_->clear();
    appComboBox_->clear();
    fileTable_->setRowCount(0);

    auto result = DeviceService::instance().enumDevices(false);
    if (result.isErr()) {
        return;
    }

    auto devices = result.value();
    for (const auto& device : devices) {
        deviceComboBox_->addItem(device.serialNumber, device.deviceName);
    }

    if (deviceComboBox_->count() > 0) {
        deviceComboBox_->setCurrentIndex(0);
    }
}

void FilePage::loadApps() {
    appComboBox_->clear();
    fileTable_->setRowCount(0);

    if (currentDevice_.isEmpty()) {
        appComboBox_->setEnabled(false);
        createButton_->setEnabled(false);
        return;
    }

    auto result = AppService::instance().enumApps(currentDevice_);
    if (result.isErr()) {
        appComboBox_->setEnabled(false);
        createButton_->setEnabled(false);
        return;
    }

    auto apps = result.value();
    for (const auto& app : apps) {
        appComboBox_->addItem(app.appName);
    }

    appComboBox_->setEnabled(appComboBox_->count() > 0);
    if (appComboBox_->count() > 0) {
        appComboBox_->setCurrentIndex(0);
    }
}

void FilePage::loadFiles() {
    fileTable_->setRowCount(0);

    if (currentDevice_.isEmpty() || currentApp_.isEmpty()) {
        createButton_->setEnabled(false);
        return;
    }

    auto result = FileService::instance().enumFiles(currentDevice_, currentApp_);
    if (result.isErr()) {
        ElaMessageBar::error(ElaMessageBarType::TopRight, "错误",
                           "获取文件列表失败：" + result.error().message(), 3000, this);
        createButton_->setEnabled(false);
        return;
    }

    createButton_->setEnabled(true);

    auto files = result.value();
    fileTable_->setRowCount(files.size());

    for (int i = 0; i < files.size(); ++i) {
        // 文件名
        auto* nameItem = new QTableWidgetItem(files[i]);
        fileTable_->setItem(i, 0, nameItem);

        // 大小（暂时显示为 "未知"，需要读取文件才能知道大小）
        auto* sizeItem = new QTableWidgetItem("--");
        fileTable_->setItem(i, 1, sizeItem);

        // 操作按钮
        auto* buttonWidget = new QWidget(this);
        auto* buttonLayout = new QHBoxLayout(buttonWidget);
        buttonLayout->setContentsMargins(5, 2, 5, 2);
        buttonLayout->setSpacing(5);

        auto* readBtn = new ElaPushButton("读取", buttonWidget);
        UiHelper::styleLinkButton(readBtn);
        readBtn->setProperty("fileName", files[i]);
        connect(readBtn, &ElaPushButton::clicked, this, &FilePage::onReadFileClicked);
        buttonLayout->addWidget(readBtn);

        auto* deleteBtn = new ElaPushButton("删除", buttonWidget);
        UiHelper::styleDangerLinkButton(deleteBtn);
        deleteBtn->setProperty("fileName", files[i]);
        connect(deleteBtn, &ElaPushButton::clicked, this, &FilePage::onDeleteFileClicked);
        buttonLayout->addWidget(deleteBtn);

        buttonLayout->addStretch();
        fileTable_->setCellWidget(i, 2, buttonWidget);
    }
}

void FilePage::refresh() {
    loadDevices();
}

void FilePage::onDeviceChanged(int /*index*/) {
    if (deviceComboBox_->currentIndex() < 0) {
        currentDevice_.clear();
        loadApps();
        return;
    }

    currentDevice_ = deviceComboBox_->currentData().toString();
    if (currentDevice_.isEmpty()) {
        currentDevice_ = deviceComboBox_->currentText();
    }
    loadApps();
}

void FilePage::onAppChanged(int /*index*/) {
    if (appComboBox_->currentIndex() < 0) {
        currentApp_.clear();
        loadFiles();
        return;
    }

    currentApp_ = appComboBox_->currentText();
    loadFiles();
}

void FilePage::onCreateFileClicked() {
    CreateFileDialog dialog(this);
    if (dialog.exec() == QDialog::Accepted) {
        auto fileName = dialog.fileName();
        auto filePath = dialog.filePath();
        // TODO: 实现文件权限设置 (需要扩展 FileService API)
        // auto readRights = dialog.readRights();
        // auto writeRights = dialog.writeRights();

        // 读取本地文件内容
        QFile file(filePath);
        if (!file.open(QIODevice::ReadOnly)) {
            ElaMessageBar::error(ElaMessageBarType::TopRight, "错误",
                               "无法读取文件：" + file.errorString(), 3000, this);
            return;
        }
        QByteArray fileData = file.readAll();
        file.close();

        // 调用 FileService 写入文件
        auto result = FileService::instance().writeFile(currentDevice_, currentApp_,
                                                        fileName, fileData);
        if (result.isErr()) {
            ElaMessageBar::error(ElaMessageBarType::TopRight, "错误",
                               "创建文件失败：" + result.error().message(), 3000, this);
            return;
        }

        ElaMessageBar::success(ElaMessageBarType::TopRight, "成功", "文件创建成功", 2000, this);
        loadFiles();
    }
}

void FilePage::onReadFileClicked() {
    auto* btn = qobject_cast<QPushButton*>(sender());
    if (!btn) {
        return;
    }

    QString fileName = btn->property("fileName").toString();
    if (fileName.isEmpty()) {
        return;
    }

    // 弹出保存对话框
    QString savePath = QFileDialog::getSaveFileName(this, "保存文件", fileName);
    if (savePath.isEmpty()) {
        return;
    }

    // 读取设备文件
    auto result = FileService::instance().readFile(currentDevice_, currentApp_, fileName);
    if (result.isErr()) {
        ElaMessageBar::error(ElaMessageBarType::TopRight, "错误",
                           "读取文件失败：" + result.error().message(), 3000, this);
        return;
    }

    // 保存到本地
    QFile file(savePath);
    if (!file.open(QIODevice::WriteOnly)) {
        ElaMessageBar::error(ElaMessageBarType::TopRight, "错误",
                           "保存文件失败：" + file.errorString(), 3000, this);
        return;
    }

    file.write(result.value());
    file.close();

    ElaMessageBar::success(ElaMessageBarType::TopRight, "成功",
                           "文件已保存到：" + savePath, 3000, this);
}

void FilePage::onDeleteFileClicked() {
    auto* btn = qobject_cast<QPushButton*>(sender());
    if (!btn) {
        return;
    }

    QString fileName = btn->property("fileName").toString();
    if (fileName.isEmpty()) {
        return;
    }

    // 二次确认（使用 ElaContentDialog）
    auto* confirmDialog = new ElaContentDialog(this);
    confirmDialog->setLeftButtonText("取消");
    confirmDialog->setMiddleButtonText("");
    confirmDialog->setRightButtonText("删除");

    // 保存当前上下文用于回调
    QString dev = currentDevice_;
    QString app = currentApp_;

    connect(confirmDialog, &ElaContentDialog::rightButtonClicked, this,
            [this, dev, app, fileName]() {
                auto result = FileService::instance().deleteFile(dev, app, fileName);
                if (result.isErr()) {
                    ElaMessageBar::error(ElaMessageBarType::TopRight, "错误",
                                       "删除文件失败：" + result.error().message(), 3000, this);
                    return;
                }
                ElaMessageBar::success(ElaMessageBarType::TopRight, "成功", "文件已删除", 2000, this);
                loadFiles();
            });

    confirmDialog->exec();
}

void FilePage::onRefreshClicked() {
    loadFiles();
}

}  // namespace wekey
