/**
 * @file MainWindow.h
 * @brief 主窗口 (M5.2)
 *
 * 左侧导航栏 + 右侧内容区 + 状态栏
 */

#pragma once

#include <QListWidget>
#include <QMainWindow>
#include <QStackedWidget>
#include <QStatusBar>

namespace wekey {

class SystemTray;

class MainWindow : public QMainWindow {
    Q_OBJECT

public:
    explicit MainWindow(QWidget* parent = nullptr);
    ~MainWindow() override = default;

    QListWidget* navList() const;
    QStackedWidget* contentStack() const;

protected:
    void closeEvent(QCloseEvent* event) override;

private:
    void setupUi();
    void setupNavigation();
    void setupStatusBar();

    QListWidget* navList_ = nullptr;
    QStackedWidget* contentStack_ = nullptr;
    SystemTray* systemTray_ = nullptr;
};

}  // namespace wekey
