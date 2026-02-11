/**
 * @file FilePage.h
 * @brief 文件管理页
 *
 * 提供设备内文件的枚举、创建、读取、删除功能
 */

#pragma once

#include <QTableWidget>

#include <ElaComboBox.h>
#include <ElaPushButton.h>
#include <ElaScrollPage.h>

namespace wekey {

class FilePage : public ElaScrollPage {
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

    ElaComboBox* deviceComboBox_ = nullptr;
    ElaComboBox* appComboBox_ = nullptr;
    QTableWidget* fileTable_ = nullptr;
    ElaPushButton* createButton_ = nullptr;
    ElaPushButton* readButton_ = nullptr;
    ElaPushButton* deleteButton_ = nullptr;
    ElaPushButton* refreshButton_ = nullptr;

    QString currentDevice_;
    QString currentApp_;
};

}  // namespace wekey
