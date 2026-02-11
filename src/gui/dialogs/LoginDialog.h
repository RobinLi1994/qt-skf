/**
 * @file LoginDialog.h
 * @brief 登录对话框 (M5.10)
 */

#pragma once

#include <QDialog>
#include <QLabel>

#include <ElaLineEdit.h>
#include <ElaRadioButton.h>

namespace wekey {

class LoginDialog : public QDialog {
    Q_OBJECT

public:
    explicit LoginDialog(QWidget* parent = nullptr);

    ElaLineEdit* pinEdit() const;
    ElaRadioButton* userRadio() const;
    ElaRadioButton* adminRadio() const;
    QLabel* retryLabel() const;

    void setRetryCount(int count);
    QString pin() const;
    QString role() const;

private:
    void setupUi();

    ElaLineEdit* pinEdit_ = nullptr;
    ElaRadioButton* userRadio_ = nullptr;
    ElaRadioButton* adminRadio_ = nullptr;
    QLabel* retryLabel_ = nullptr;
};

}  // namespace wekey
