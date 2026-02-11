/**
 * @file ImportCertDialog.h
 * @brief 导入证书对话框 (M5.10)
 */

#pragma once

#include <QDialog>
#include <QTextEdit>

#include <ElaPushButton.h>

namespace wekey {

class ImportCertDialog : public QDialog {
    Q_OBJECT

public:
    explicit ImportCertDialog(QWidget* parent = nullptr);

    QTextEdit* certEdit() const;
    ElaPushButton* browseButton() const;

    QString certPem() const;

private:
    void setupUi();

    QTextEdit* certEdit_ = nullptr;
    ElaPushButton* browseButton_ = nullptr;
};

}  // namespace wekey
