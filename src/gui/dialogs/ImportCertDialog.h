/**
 * @file ImportCertDialog.h
 * @brief 导入证书对话框 (M5.10)
 */

#pragma once

#include <QDialog>
#include <QPushButton>
#include <QTextEdit>

namespace wekey {

class ImportCertDialog : public QDialog {
    Q_OBJECT

public:
    explicit ImportCertDialog(QWidget* parent = nullptr);

    QTextEdit* certEdit() const;
    QPushButton* browseButton() const;

    QString certPem() const;

private:
    void setupUi();

    QTextEdit* certEdit_ = nullptr;
    QPushButton* browseButton_ = nullptr;
};

}  // namespace wekey
