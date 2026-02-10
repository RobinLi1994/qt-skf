/**
 * @file ContainerPage.h
 * @brief 容器管理页 (M5.7)
 */

#pragma once

#include <QComboBox>
#include <QPushButton>
#include <QTableWidget>
#include <QWidget>

namespace wekey {

class ContainerPage : public QWidget {
    Q_OBJECT

public:
    explicit ContainerPage(QWidget* parent = nullptr);

    QComboBox* deviceCombo() const;
    QComboBox* appCombo() const;
    QTableWidget* table() const;
    QPushButton* createButton() const;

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

    QComboBox* deviceCombo_ = nullptr;
    QComboBox* appCombo_ = nullptr;
    QTableWidget* table_ = nullptr;
    QPushButton* createButton_ = nullptr;
    bool refreshingDevices_ = false;
    bool refreshingApps_ = false;
    bool refreshingContainers_ = false;
};

}  // namespace wekey
