/**
 * @file AppPage.h
 * @brief 应用管理页 (M5.6)
 */

#pragma once

#include <QComboBox>
#include <QPushButton>
#include <QTableWidget>
#include <QWidget>

namespace wekey {

class AppPage : public QWidget {
    Q_OBJECT

public:
    explicit AppPage(QWidget* parent = nullptr);

    QComboBox* deviceCombo() const;
    QTableWidget* table() const;
    QPushButton* createButton() const;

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

    QComboBox* deviceCombo_ = nullptr;
    QTableWidget* table_ = nullptr;
    QPushButton* createButton_ = nullptr;
    bool refreshingApps_ = false;
    bool refreshingDevices_ = false;
};

}  // namespace wekey
