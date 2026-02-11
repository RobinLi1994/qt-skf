/**
 * @file CsrDialog.h
 * @brief CSR 生成对话框 (M5.10)
 */

#pragma once

#include <QDialog>

#include <ElaCheckBox.h>
#include <ElaComboBox.h>
#include <ElaLineEdit.h>

namespace wekey {

class CsrDialog : public QDialog {
    Q_OBJECT

public:
    explicit CsrDialog(QWidget* parent = nullptr);

    ElaComboBox* keyTypeCombo() const;
    ElaLineEdit* cnEdit() const;
    ElaLineEdit* orgEdit() const;
    ElaLineEdit* ouEdit() const;
    ElaCheckBox* regenCheck() const;

    QString keyType() const;
    QString commonName() const;
    QString organization() const;
    QString unit() const;
    bool regenerateKey() const;

private:
    void setupUi();

    ElaComboBox* keyTypeCombo_ = nullptr;
    ElaLineEdit* cnEdit_ = nullptr;
    ElaLineEdit* orgEdit_ = nullptr;
    ElaLineEdit* ouEdit_ = nullptr;
    ElaCheckBox* regenCheck_ = nullptr;
};

}  // namespace wekey
