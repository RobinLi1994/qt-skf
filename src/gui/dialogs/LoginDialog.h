/**
 * @file LoginDialog.h
 * @brief 登录对话框 (M5.10)
 */

#pragma once

#include <QDialog>
#include <QLabel>
#include <QLineEdit>
#include <QRadioButton>

namespace wekey {

class LoginDialog : public QDialog {
    Q_OBJECT

public:
    explicit LoginDialog(QWidget* parent = nullptr);

    QLineEdit* pinEdit() const;
    QRadioButton* userRadio() const;
    QRadioButton* adminRadio() const;
    QLabel* retryLabel() const;

    void setRetryCount(int count);
    QString pin() const;
    QString role() const;

private:
    void setupUi();

    QLineEdit* pinEdit_ = nullptr;
    QRadioButton* userRadio_ = nullptr;
    QRadioButton* adminRadio_ = nullptr;
    QLabel* retryLabel_ = nullptr;
};

}  // namespace wekey
