/**
 * @file FilePage.h
 * @brief 文件管理页
 *
 * 提供设备内文件的枚举、创建、读取、删除功能
 */

#pragma once

#include <QWidget>
#include <QComboBox>
#include <QTableWidget>
#include <QPushButton>

namespace wekey {

class FilePage : public QWidget {
    Q_OBJECT

public:
    explicit FilePage(QWidget* parent = nullptr);

public slots:
    void refresh();

private slots:
    void onDeviceChanged(int index);
    void onAppChanged(int index);
    void onCreateFileClicked();
    void onReadFileClicked();
    void onDeleteFileClicked();
    void onRefreshClicked();

private:
    void setupUi();
    void loadDevices();
    void loadApps();
    void loadFiles();

    QComboBox* deviceComboBox_ = nullptr;
    QComboBox* appComboBox_ = nullptr;
    QTableWidget* fileTable_ = nullptr;
    QPushButton* createButton_ = nullptr;
    QPushButton* readButton_ = nullptr;
    QPushButton* deleteButton_ = nullptr;
    QPushButton* refreshButton_ = nullptr;

    QString currentDevice_;
    QString currentApp_;
};

}  // namespace wekey
