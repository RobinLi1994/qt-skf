/**
 * @file ContainerPage.h
 * @brief 容器管理页 (M5.7)
 */

#pragma once

#include <QTableWidget>

#include <ElaComboBox.h>
#include <ElaPushButton.h>
#include <ElaScrollPage.h>

namespace wekey {

class ContainerPage : public ElaScrollPage {
    Q_OBJECT

public:
    explicit ContainerPage(QWidget* parent = nullptr);

    ElaComboBox* deviceCombo() const;
    ElaComboBox* appCombo() const;
    QTableWidget* table() const;
    ElaPushButton* createButton() const;

    void refreshDevices();
    void refreshApps();
    void refreshContainers();

private:
    void setupUi();
    void connectSignals();
    void onCreateContainer();
    void onDeleteContainer(const QString& devName, const QString& appName, const QString& containerName);
    void onGenCsr(const QString& devName, const QString& appName, const QString& containerName);
    void onImportCert(const QString& devName, const QString& appName, const QString& containerName);
    void onExportCert(const QString& devName, const QString& appName, const QString& containerName);

    QString currentDevice() const;
    QString currentApp() const;

    ElaComboBox* deviceCombo_ = nullptr;
    ElaComboBox* appCombo_ = nullptr;
    QTableWidget* table_ = nullptr;
    ElaPushButton* createButton_ = nullptr;
    bool refreshingDevices_ = false;
    bool refreshingApps_ = false;
    bool refreshingContainers_ = false;
};

}  // namespace wekey
