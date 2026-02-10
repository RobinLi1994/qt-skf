/**
 * @file CreateFileDialog.h
 * @brief 创建文件对话框
 *
 * 用于配置文件名、选择本地文件、设置读写权限
 */

#pragma once

#include <QComboBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>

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

    QLineEdit* nameEdit_ = nullptr;
    QLineEdit* pathEdit_ = nullptr;
    QPushButton* browseButton_ = nullptr;
    QComboBox* readRightsCombo_ = nullptr;
    QComboBox* writeRightsCombo_ = nullptr;
    QLabel* sizeLabel_ = nullptr;
    QDialogButtonBox* buttonBox_ = nullptr;

    static constexpr qint64 MAX_FILE_SIZE = 8192;  // 8KB
};

}  // namespace wekey
