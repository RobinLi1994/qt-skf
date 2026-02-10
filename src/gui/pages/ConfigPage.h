/**
 * @file ConfigPage.h
 * @brief 配置管理页 (M5.8)
 */

#pragma once

#include <QLineEdit>
#include <QPushButton>
#include <QRadioButton>
#include <QSpinBox>
#include <QWidget>

namespace wekey {

class ConfigPage : public QWidget {
    Q_OBJECT

public:
    explicit ConfigPage(QWidget* parent = nullptr);

    QLineEdit* appNameEdit() const;
    QLineEdit* containerNameEdit() const;
    QLineEdit* commonNameEdit() const;
    QLineEdit* organizationEdit() const;
    QLineEdit* unitEdit() const;
    QRadioButton* roleUserRadio() const;
    QRadioButton* roleAdminRadio() const;
    QSpinBox* portSpin() const;
    QRadioButton* errorSimpleRadio() const;
    QRadioButton* errorDetailedRadio() const;
    QPushButton* saveButton() const;
    QPushButton* resetButton() const;

private:
    void setupUi();
    void loadFromConfig();

    QLineEdit* appNameEdit_ = nullptr;
    QLineEdit* containerNameEdit_ = nullptr;
    QLineEdit* commonNameEdit_ = nullptr;
    QLineEdit* organizationEdit_ = nullptr;
    QLineEdit* unitEdit_ = nullptr;
    QRadioButton* roleUserRadio_ = nullptr;
    QRadioButton* roleAdminRadio_ = nullptr;
    QSpinBox* portSpin_ = nullptr;
    QRadioButton* errorSimpleRadio_ = nullptr;
    QRadioButton* errorDetailedRadio_ = nullptr;
    QPushButton* saveButton_ = nullptr;
    QPushButton* resetButton_ = nullptr;
};

}  // namespace wekey
