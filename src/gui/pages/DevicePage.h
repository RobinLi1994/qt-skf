/**
 * @file DevicePage.h
 * @brief 设备管理页 (M5.5)
 */

#pragma once

#include <QList>
#include <QTableWidget>

#include <ElaPushButton.h>
#include <ElaScrollPage.h>
#include <ElaScrollPageArea.h>
#include <ElaText.h>

#include "plugin/interface/PluginTypes.h"

namespace wekey {

class DevicePage : public ElaScrollPage {
    Q_OBJECT

public:
    explicit DevicePage(QWidget* parent = nullptr);

    QTableWidget* table() const;
    ElaPushButton* refreshButton() const;
    ElaScrollPageArea* detailsGroup() const;

    void refreshTable();

private:
    void setupUi();
    void connectSignals();
    void onSetLabel(const QString& devName);
    void onChangeAuth(const QString& devName);
    void updateDetails(int row);

    QTableWidget* table_ = nullptr;
    ElaPushButton* refreshButton_ = nullptr;
    ElaScrollPageArea* detailsGroup_ = nullptr;

    ElaText* manufacturerValue_ = nullptr;
    ElaText* hwVersionValue_ = nullptr;
    ElaText* fwVersionValue_ = nullptr;

    QList<DeviceInfo> devices_;
    bool refreshing_ = false;
};

}  // namespace wekey
