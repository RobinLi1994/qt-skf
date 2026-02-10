/**
 * @file CsrDialog.h
 * @brief CSR 生成对话框 (M5.10)
 */

#pragma once

#include <QCheckBox>
#include <QComboBox>
#include <QDialog>
#include <QLineEdit>

namespace wekey {

class CsrDialog : public QDialog {
    Q_OBJECT

public:
    explicit CsrDialog(QWidget* parent = nullptr);

    QComboBox* keyTypeCombo() const;
    QLineEdit* cnEdit() const;
    QLineEdit* orgEdit() const;
    QLineEdit* ouEdit() const;
    QCheckBox* regenCheck() const;

    QString keyType() const;
    QString commonName() const;
    QString organization() const;
    QString unit() const;
    bool regenerateKey() const;

private:
    void setupUi();

    QComboBox* keyTypeCombo_ = nullptr;
    QLineEdit* cnEdit_ = nullptr;
    QLineEdit* orgEdit_ = nullptr;
    QLineEdit* ouEdit_ = nullptr;
    QCheckBox* regenCheck_ = nullptr;
};

}  // namespace wekey
