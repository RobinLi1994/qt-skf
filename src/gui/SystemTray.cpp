/**
 * @file SystemTray.cpp
 * @brief 系统托盘实现
 */

#include "SystemTray.h"

#include <QIcon>

namespace wekey {

SystemTray::SystemTray(QObject* parent) : QObject(parent) {
    trayIcon_ = new QSystemTrayIcon(this);
    trayIcon_->setIcon(QIcon(":/icons/app.png"));
    trayIcon_->setToolTip("wekey-skf");

    setupMenu();

    connect(trayIcon_, &QSystemTrayIcon::activated, this,
            [this](QSystemTrayIcon::ActivationReason reason) {
                if (reason == QSystemTrayIcon::DoubleClick) {
                    emit showRequested();
                }
            });

    trayIcon_->show();
}

QSystemTrayIcon* SystemTray::trayIcon() const { return trayIcon_; }

QMenu* SystemTray::trayMenu() const { return trayMenu_; }

void SystemTray::setupMenu() {
    trayMenu_ = new QMenu;

    showAction_ = trayMenu_->addAction("显示主窗口");
    connect(showAction_, &QAction::triggered, this, &SystemTray::showRequested);

    trayMenu_->addSeparator();

    exitAction_ = trayMenu_->addAction("退出");
    connect(exitAction_, &QAction::triggered, this, &SystemTray::exitRequested);

    trayIcon_->setContextMenu(trayMenu_);
}

}  // namespace wekey
