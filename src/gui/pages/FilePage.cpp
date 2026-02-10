/**
 * @file FilePage.cpp
 * @brief 文件管理页实现
 */

#include "FilePage.h"

#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QHeaderView>
#include <QMessageBox>
#include <QFileDialog>

#include "core/device/DeviceService.h"
#include "core/application/AppService.h"
#include "core/file/FileService.h"
#include "dialogs/CreateFileDialog.h"

namespace wekey {

FilePage::FilePage(QWidget* parent) : QWidget(parent) {
    setupUi();
    loadDevices();
}

void FilePage::setupUi() {
    auto* mainLayout = new QVBoxLayout(this);
    mainLayout->setContentsMargins(20, 20, 20, 20);
    mainLayout->setSpacing(15);

    // 标题
    auto* titleLabel = new QLabel("文件管理", this);
    QFont titleFont = titleLabel->font();
    titleFont.setPointSize(16);
    titleFont.setBold(true);
    titleLabel->setFont(titleFont);
    mainLayout->addWidget(titleLabel);

    // 选择器区域
    auto* selectorLayout = new QHBoxLayout();
    selectorLayout->setSpacing(10);

    // 设备选择器
    selectorLayout->addWidget(new QLabel("设备:", this));
    deviceComboBox_ = new QComboBox(this);
    deviceComboBox_->setMinimumWidth(200);
    connect(deviceComboBox_, QOverload<int>::of(&QComboBox::currentIndexChanged),
            this, &FilePage::onDeviceChanged);
    selectorLayout->addWidget(deviceComboBox_);

    // 应用选择器
    selectorLayout->addWidget(new QLabel("应用:", this));
    appComboBox_ = new QComboBox(this);
    appComboBox_->setMinimumWidth(150);
    connect(appComboBox_, QOverload<int>::of(&QComboBox::currentIndexChanged),
            this, &FilePage::onAppChanged);
    selectorLayout->addWidget(appComboBox_);

    selectorLayout->addStretch();
    mainLayout->addLayout(selectorLayout);

    // 按钮区域
    auto* buttonLayout = new QHBoxLayout();
    buttonLayout->setSpacing(10);

    createButton_ = new QPushButton("创建文件", this);
    connect(createButton_, &QPushButton::clicked, this, &FilePage::onCreateFileClicked);
    buttonLayout->addWidget(createButton_);

    refreshButton_ = new QPushButton("刷新", this);
    connect(refreshButton_, &QPushButton::clicked, this, &FilePage::onRefreshClicked);
    buttonLayout->addWidget(refreshButton_);

    buttonLayout->addStretch();
    mainLayout->addLayout(buttonLayout);

    // 文件列表表格
    fileTable_ = new QTableWidget(this);
    fileTable_->setColumnCount(3);
    fileTable_->setHorizontalHeaderLabels({"文件名", "大小", "操作"});
    fileTable_->verticalHeader()->setVisible(false);
    fileTable_->verticalHeader()->setDefaultSectionSize(36);
    fileTable_->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Stretch);
    fileTable_->horizontalHeader()->setSectionResizeMode(1, QHeaderView::ResizeToContents);
    fileTable_->horizontalHeader()->setSectionResizeMode(2, QHeaderView::ResizeToContents);
    fileTable_->setSelectionBehavior(QAbstractItemView::SelectRows);
    fileTable_->setSelectionMode(QAbstractItemView::SingleSelection);
    fileTable_->setEditTriggers(QAbstractItemView::NoEditTriggers);
    mainLayout->addWidget(fileTable_);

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
        QMessageBox::warning(this, "错误", "获取文件列表失败：" + result.error().message());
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

        auto* readBtn = new QPushButton("读取", buttonWidget);
        readBtn->setProperty("fileName", files[i]);
        connect(readBtn, &QPushButton::clicked, this, &FilePage::onReadFileClicked);
        buttonLayout->addWidget(readBtn);

        auto* deleteBtn = new QPushButton("删除", buttonWidget);
        deleteBtn->setProperty("fileName", files[i]);
        connect(deleteBtn, &QPushButton::clicked, this, &FilePage::onDeleteFileClicked);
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
            QMessageBox::warning(this, "错误", "无法读取文件：" + file.errorString());
            return;
        }
        QByteArray fileData = file.readAll();
        file.close();

        // 调用 FileService 写入文件
        auto result = FileService::instance().writeFile(currentDevice_, currentApp_,
                                                        fileName, fileData);
        if (result.isErr()) {
            QMessageBox::warning(this, "错误", "创建文件失败：" + result.error().message());
            return;
        }

        QMessageBox::information(this, "成功", "文件创建成功");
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
        QMessageBox::warning(this, "错误", "读取文件失败：" + result.error().message());
        return;
    }

    // 保存到本地
    QFile file(savePath);
    if (!file.open(QIODevice::WriteOnly)) {
        QMessageBox::warning(this, "错误", "保存文件失败：" + file.errorString());
        return;
    }

    file.write(result.value());
    file.close();

    QMessageBox::information(this, "成功", "文件已保存到：" + savePath);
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

    // 二次确认
    auto reply = QMessageBox::question(this, "确认删除",
                                       QString("确定要删除文件 \"%1\" 吗？此操作不可恢复！").arg(fileName),
                                       QMessageBox::Yes | QMessageBox::No);
    if (reply != QMessageBox::Yes) {
        return;
    }

    auto result = FileService::instance().deleteFile(currentDevice_, currentApp_, fileName);
    if (result.isErr()) {
        QMessageBox::warning(this, "错误", "删除文件失败：" + result.error().message());
        return;
    }

    QMessageBox::information(this, "成功", "文件已删除");
    loadFiles();
}

void FilePage::onRefreshClicked() {
    loadFiles();
}

}  // namespace wekey
