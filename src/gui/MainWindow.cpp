/**
 * @file MainWindow.cpp
 * @brief 主窗口实现
 */

#include "MainWindow.h"

#include <QApplication>
#include <QCloseEvent>
#include <QFile>
#include <QHBoxLayout>
#include <QIcon>
#include <QLabel>
#include <QListWidgetItem>
#include <QSplitter>

#include "SystemTray.h"
#include "config/Config.h"
#include "pages/AppPage.h"
#include "pages/ConfigPage.h"
#include "pages/ContainerPage.h"
#include "pages/DevicePage.h"
#include "pages/FilePage.h"
#include "pages/LogPage.h"
#include "pages/ModulePage.h"

namespace wekey {

MainWindow::MainWindow(QWidget* parent) : QMainWindow(parent) {
    setupUi();
    setupNavigation();
    setupStatusBar();

    if (!Config::instance().systrayDisabled()) {
        systemTray_ = new SystemTray(this);
        connect(systemTray_, &SystemTray::showRequested, this, &QWidget::show);
        connect(systemTray_, &SystemTray::exitRequested, qApp, &QApplication::quit);
    }
}

QListWidget* MainWindow::navList() const { return navList_; }

QStackedWidget* MainWindow::contentStack() const { return contentStack_; }

void MainWindow::closeEvent(QCloseEvent* event) {
    if (systemTray_ != nullptr) {
        hide();
        event->ignore();
    } else {
        QMainWindow::closeEvent(event);
    }
}

void MainWindow::setupUi() {
    setWindowTitle("wekey-skf");
    setMinimumSize(900, 600);

    // Load global stylesheet
    QFile styleFile(":/style.qss");
    if (styleFile.open(QFile::ReadOnly | QFile::Text)) {
        qApp->setStyleSheet(QString::fromUtf8(styleFile.readAll()));
        styleFile.close();
    }

    navList_ = new QListWidget;
    navList_->setObjectName("navList");
    navList_->setFixedWidth(240);  // Material Design 3: wider navigation
    navList_->setIconSize(QSize(24, 24));  // Larger icons
    navList_->setSpacing(4);  // More spacing between items

    contentStack_ = new QStackedWidget;

    auto* splitter = new QSplitter(Qt::Horizontal);
    splitter->addWidget(navList_);
    splitter->addWidget(contentStack_);
    splitter->setStretchFactor(0, 0);
    splitter->setStretchFactor(1, 1);
    setCentralWidget(splitter);
}

void MainWindow::setupNavigation() {
    struct PageEntry {
        QString label;
        QString iconPath;
        QWidget* page;
    };

    PageEntry pages[] = {
        {"模块管理", ":/icons/nav_module.svg", new ModulePage},
        {"设备管理", ":/icons/nav_device.svg", new DevicePage},
        {"应用管理", ":/icons/nav_app.svg", new AppPage},
        {"容器管理", ":/icons/nav_container.svg", new ContainerPage},
        {"文件管理", ":/icons/nav_file.svg", new FilePage},
        {"配置管理", ":/icons/nav_config.svg", new ConfigPage},
        {"日志查看", ":/icons/nav_log.svg", new LogPage},
    };

    for (const auto& entry : pages) {
        auto* item = new QListWidgetItem(QIcon(entry.iconPath), entry.label);
        navList_->addItem(item);
        contentStack_->addWidget(entry.page);
    }

    connect(navList_, &QListWidget::currentRowChanged, contentStack_,
            &QStackedWidget::setCurrentIndex);
    navList_->setCurrentRow(0);
}

void MainWindow::setupStatusBar() {
    statusBar()->showMessage("就绪");
}

}  // namespace wekey
