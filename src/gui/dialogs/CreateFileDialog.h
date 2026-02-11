/**
 * @file CreateFileDialog.h
 * @brief 创建文件对话框
 *
 * 用于配置文件名、选择本地文件、设置读写权限
 */

#pragma once

#include <QDialog>
#include <QLabel>

#include <ElaComboBox.h>
#include <ElaLineEdit.h>
#include <ElaPushButton.h>

namespace wekey {

class CreateFileDialog : public QDialog {
    Q_OBJECT

public:
    explicit CreateFileDialog(QWidget* parent = nullptr);

    QString fileName() const;
    QString filePath() const;
    QString readRights() const;
    QString writeRights() const;

private slots:
    void onBrowseClicked();
    void onFilePathChanged();
    void validate();

private:
    void setupUi();

    ElaLineEdit* nameEdit_ = nullptr;
    ElaLineEdit* pathEdit_ = nullptr;
    ElaPushButton* browseButton_ = nullptr;
    ElaComboBox* readRightsCombo_ = nullptr;
    ElaComboBox* writeRightsCombo_ = nullptr;
    QLabel* sizeLabel_ = nullptr;
    ElaPushButton* okButton_ = nullptr;
    ElaPushButton* cancelButton_ = nullptr;

    static constexpr qint64 MAX_FILE_SIZE = 8192;  // 8KB
};

}  // namespace wekey
