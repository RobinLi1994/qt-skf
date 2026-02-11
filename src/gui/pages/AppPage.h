/**
 * @file AppPage.h
 * @brief 应用管理页 (M5.6)
 */

#pragma once

#include <QTableWidget>

#include <ElaComboBox.h>
#include <ElaPushButton.h>
#include <ElaScrollPage.h>

namespace wekey {

class AppPage : public ElaScrollPage {
    Q_OBJECT

public:
    explicit AppPage(QWidget* parent = nullptr);

    ElaComboBox* deviceCombo() const;
    QTableWidget* table() const;
    ElaPushButton* createButton() const;

    void refreshDevices();
    void refreshApps();

private:
    void setupUi();
    void connectSignals();
    void onCreateApp();
    void onDeleteApp(const QString& devName, const QString& appName);
    void onLogin(const QString& devName, const QString& appName);
    void onLogout(const QString& devName, const QString& appName);
    void onChangePin(const QString& devName, const QString& appName);
    void onUnlockPin(const QString& devName, const QString& appName);

    QString currentDevice() const;

    ElaComboBox* deviceCombo_ = nullptr;
    QTableWidget* table_ = nullptr;
    ElaPushButton* createButton_ = nullptr;
    bool refreshingApps_ = false;
    bool refreshingDevices_ = false;
};

}  // namespace wekey
