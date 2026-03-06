/**
 * @file MainWindow.cpp
 * @brief 主窗口实现
 */

#include "MainWindow.h"

#include <QApplication>
#include <QCloseEvent>
#include <QGuiApplication>
#include <QHBoxLayout>
#include <QIcon>
#include <QLabel>

#ifdef Q_OS_WIN
#include <windows.h>
#endif

#include <ElaContentDialog.h>
#include <ElaStatusBar.h>
#include <ElaText.h>
#include <ElaTheme.h>

#include "SystemTray.h"
#include "config/Config.h"
#include "core/device/DeviceService.h"
#include "pages/ConfigPage.h"
#include "pages/DevicePage.h"
#include "pages/LogPage.h"
#include "pages/ModulePage.h"
#include "plugin/PluginManager.h"

namespace wekey {

MainWindow::MainWindow(QWidget* parent) : ElaWindow(parent) {
    // 基本窗口设置
    setWindowTitle("wekey-skf");
    resize(1200, 740);
    setWindowButtonFlag(ElaAppBarType::StayTopButtonHint, false);
    setWindowButtonFlag(ElaAppBarType::ThemeChangeButtonHint, false);
    // Auto 模式：窗口宽时展开导航栏，窄时自动折叠
    setNavigationBarDisplayMode(ElaNavigationType::Auto);

    // 用户信息卡片（头像显示项目 logo，避免 ElaWidgetTools 默认头像）
    setUserInfoCardVisible(true);
    setUserInfoCardTitle("wekey-skf");
    setUserInfoCardSubTitle("SKF 设备管理工具");
    QPixmap logoPix = QIcon(":/icons/app.png").pixmap(60, 60);
    if (!logoPix.isNull()) {
        setUserInfoCardPixmap(logoPix);
    }

    setupNavigation();

    // 状态栏（用单个容器避免 QStatusBar 默认分隔线）
    auto* statusBar = new ElaStatusBar(this);
    statusBar->setSizeGripEnabled(false);
    auto* statusWidget = new QWidget(this);
    auto* statusLayout = new QHBoxLayout(statusWidget);
    statusLayout->setContentsMargins(0, 0, 0, 0);
    statusLayout->setSpacing(4);
    statusText_ = new ElaText("就绪", this);
    statusText_->setTextPixelSize(14);
    statusLayout->addWidget(statusText_);
    statusIcon_ = new QLabel("●", this);
    statusIcon_->setFixedSize(16, 16);
    statusIcon_->setAlignment(Qt::AlignCenter);
    statusLayout->addWidget(statusIcon_);
    statusBar->addWidget(statusWidget);
    setStatusBar(statusBar);

    // 状态栏信号连接
    auto& pm = PluginManager::instance();
    // 插件激活/注销时：重新枚举一次设备（此时设备未拔出，安全）
    auto resetDeviceCount = [this]() {
        auto result = DeviceService::instance().enumDevices(false, false);
        connectedDeviceCount_ = result.isOk() ? result.value().size() : 0;
        updateStatus();
    };
    connect(&pm, &PluginManager::activePluginChanged, this, resetDeviceCount);
    connect(&pm, &PluginManager::pluginUnregistered, this, [this]() {
        connectedDeviceCount_ = 0;
        updateStatus();
    });

    auto& ds = DeviceService::instance();
    // 热插拔：直接增减计数，不再查硬件（避免拔出后调 SKF API 阻塞）
    connect(&ds, &DeviceService::deviceInserted, this, [this](const QString&) {
        ++connectedDeviceCount_;
        updateStatus();
    });
    connect(&ds, &DeviceService::deviceRemoved, this, [this](const QString&) {
        connectedDeviceCount_ = qMax(0, connectedDeviceCount_ - 1);
        updateStatus();
    });

    // 初始化设备计数（插件可能在 MainWindow 构造前就已激活，activePluginChanged 已错过）
    {
        auto result = DeviceService::instance().enumDevices(false, false);
        connectedDeviceCount_ = result.isOk() ? result.value().size() : 0;
    }
    updateStatus();

    // 关闭确认对话框
    closeDialog_ = new ElaContentDialog(this);
    closeDialog_->setLeftButtonText("取消");
    closeDialog_->setMiddleButtonText("最小化");
    closeDialog_->setRightButtonText("退出");
    connect(closeDialog_, &ElaContentDialog::rightButtonClicked, this, &MainWindow::closeWindow);
    connect(closeDialog_, &ElaContentDialog::middleButtonClicked, this, [this]() {
        closeDialog_->close();
        showMinimized();
    });

    // 系统托盘
    if (!Config::instance().systrayDisabled()) {
        systemTray_ = new SystemTray(this);
        // 修复：show() 后调用 raise()+activateWindow() 才能在 macOS 上真正浮到前台
        connect(systemTray_, &SystemTray::showRequested, this, &MainWindow::showWindow);
        connect(systemTray_, &SystemTray::exitRequested, qApp, &QApplication::quit);

        // 修复 macOS：Dock 图标点击会触发 ApplicationActive，此时若窗口隐藏则重新显示
#ifdef Q_OS_MAC
        connect(qApp, &QGuiApplication::applicationStateChanged, this,
                [this](Qt::ApplicationState state) {
                    if (state == Qt::ApplicationActive && (!isVisible() || isMinimized())) {
                        showWindow();
                    }
                });
#endif

        setIsDefaultClosed(false);
        connect(this, &MainWindow::closeButtonClicked, this, [this]() {
#ifdef Q_OS_WIN
            // Windows：关闭按钮直接退出进程
            QApplication::quit();
#else
            // macOS：隐藏到托盘，点击托盘图标可恢复
            hide();
#endif
        });
    } else {
        // 无托盘时，关闭按钮弹出确认对话框
        setIsDefaultClosed(false);
        connect(this, &MainWindow::closeButtonClicked, this, [this]() {
            closeDialog_->exec();
        });
    }

    moveToCenter();
}

void MainWindow::closeEvent(QCloseEvent* event) {
    // ElaWindow 通过 closeButtonClicked 信号处理关闭逻辑
    // 此处仅处理系统级关闭事件（如 Alt+F4 / macOS Cmd+Q）
    if (systemTray_ != nullptr) {
#ifdef Q_OS_WIN
        // Windows：Alt+F4 等系统关闭事件同样退出进程
        event->accept();
        QApplication::quit();
#else
        // macOS：隐藏到托盘
        hide();
        event->ignore();
#endif
    } else {
        event->ignore();
        closeDialog_->exec();
    }
}

void MainWindow::showWindow() {
    if (isMinimized()) {
        showNormal();
    } else {
        show();
    }
    raise();
    activateWindow();
}

#ifdef Q_OS_WIN
bool MainWindow::nativeEvent(const QByteArray& eventType, void* message, qintptr* result) {
    // 修复 Windows：Explorer 重启后（如系统更新）托盘图标会丢失，
    // TaskbarCreated 消息通知所有程序重新注册托盘图标
    // 使用局部 static 避免全局初始化时 windows.h 类型污染 macOS clangd
    static const UINT wmTaskbarCreated = ::RegisterWindowMessage(L"TaskbarCreated");
    const MSG* msg = static_cast<const MSG*>(message);
    if (msg->message == wmTaskbarCreated && systemTray_) {
        systemTray_->reinstall();
    }
    return ElaWindow::nativeEvent(eventType, message, result);
}
#endif

void MainWindow::updateStatus() {
    bool hasPlugin = !PluginManager::instance().activePluginName().isEmpty();

    if (!hasPlugin) {
        statusText_->setText("未加载驱动");
        statusIcon_->setStyleSheet("color: #ff4d4f; font-size: 14px;");
        return;
    }

    if (connectedDeviceCount_ == 0) {
        statusText_->setText("就绪 · 无设备");
        statusIcon_->setStyleSheet("color: #faad14; font-size: 14px;");
    } else {
        statusText_->setText(QString("就绪 · %1 台设备").arg(connectedDeviceCount_));
        statusIcon_->setStyleSheet("color: #2ecc71; font-size: 14px;");
    }
}

void MainWindow::setupNavigation() {
    // 使用 ElaWindow 内置导航栏添加页面节点
    // ElaIconType 图标替代原有 SVG 图标
    addPageNode("模块管理", new ModulePage, ElaIconType::Plug);
    addPageNode("设备管理", new DevicePage, ElaIconType::UsbDrive);
    addPageNode("配置管理", new ConfigPage, ElaIconType::Sliders);
    addPageNode("日志查看", new LogPage, ElaIconType::Terminal);

    // 底部导航节点：配置和日志
    /*QString configKey;
    addFooterNode("配置管理", new ConfigPage, configKey, 0, ElaIconType::Gears);
    QString logKey;
    addFooterNode("日志查看", new LogPage, logKey, 0, ElaIconType::ClipboardList);*/
}

}  // namespace wekey
