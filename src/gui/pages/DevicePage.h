/**
 * @file DevicePage.h
 * @brief 设备管理页 (M5.5)
 */

#pragma once

#include <QGroupBox>
#include <QLabel>
#include <QList>
#include <QPushButton>
#include <QTableWidget>
#include <QWidget>

#include "plugin/interface/PluginTypes.h"

namespace wekey {

class DevicePage : public QWidget {
    Q_OBJECT

public:
    explicit DevicePage(QWidget* parent = nullptr);

    QTableWidget* table() const;
    QPushButton* refreshButton() const;
    QGroupBox* detailsGroup() const;

    void refreshTable();

private:
    void setupUi();
    void connectSignals();
    void onSetLabel(const QString& devName);
    void onChangeAuth(const QString& devName);
    void updateDetails(int row);

    QTableWidget* table_ = nullptr;
    QPushButton* refreshButton_ = nullptr;
    QGroupBox* detailsGroup_ = nullptr;

    QLabel* manufacturerValue_ = nullptr;
    QLabel* hwVersionValue_ = nullptr;
    QLabel* fwVersionValue_ = nullptr;

    QList<DeviceInfo> devices_;
    bool refreshing_ = false;
};

}  // namespace wekey
