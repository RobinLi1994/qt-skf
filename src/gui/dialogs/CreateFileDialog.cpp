/**
 * @file CreateFileDialog.cpp
 * @brief 创建文件对话框实现
 */

#include "CreateFileDialog.h"

#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QFormLayout>
#include <QFileDialog>
#include <QFileInfo>

#include <ElaComboBox.h>
#include <ElaLineEdit.h>
#include <ElaPushButton.h>

#include "gui/UiHelper.h"

namespace wekey {

CreateFileDialog::CreateFileDialog(QWidget* parent) : QDialog(parent) {
    setupUi();
    setWindowTitle("创建文件");
    resize(500, 340);
    UiHelper::styleDialog(this);
}

void CreateFileDialog::setupUi() {
    auto* mainLayout = new QVBoxLayout(this);
    mainLayout->setContentsMargins(20, 20, 20, 20);
    mainLayout->setSpacing(15);

    // 表单区域
    auto* formLayout = new QFormLayout();
    formLayout->setSpacing(10);

    // 文件名
    nameEdit_ = new ElaLineEdit(this);
    UiHelper::styleLineEdit(nameEdit_);
    nameEdit_->setPlaceholderText("输入设备文件名");
    connect(nameEdit_, &ElaLineEdit::textChanged, this, &CreateFileDialog::validate);
    formLayout->addRow("文件名:", nameEdit_);

    // 本地文件路径
    auto* pathLayout = new QHBoxLayout();
    pathEdit_ = new ElaLineEdit(this);
    UiHelper::styleLineEdit(pathEdit_);
    pathEdit_->setPlaceholderText("选择要上传的本地文件");
    pathEdit_->setReadOnly(true);
    pathLayout->addWidget(pathEdit_);

    browseButton_ = new ElaPushButton("浏览...", this);
    UiHelper::styleDefaultButton(browseButton_);
    connect(browseButton_, &ElaPushButton::clicked, this, &CreateFileDialog::onBrowseClicked);
    pathLayout->addWidget(browseButton_);

    formLayout->addRow("本地文件:", pathLayout);

    // 文件大小
    sizeLabel_ = new QLabel("--", this);
    formLayout->addRow("文件大小:", sizeLabel_);

    // 读权限
    readRightsCombo_ = new ElaComboBox(this);
    UiHelper::styleComboBox(readRightsCombo_);
    readRightsCombo_->addItem("所有人可读", "Everyone");
    readRightsCombo_->addItem("仅用户可读", "UserOnly");
    readRightsCombo_->addItem("仅管理员可读", "AdminOnly");
    readRightsCombo_->setCurrentIndex(0);
    formLayout->addRow("读权限:", readRightsCombo_);

    // 写权限
    writeRightsCombo_ = new ElaComboBox(this);
    UiHelper::styleComboBox(writeRightsCombo_);
    writeRightsCombo_->addItem("所有人可写", "Everyone");
    writeRightsCombo_->addItem("仅用户可写", "UserOnly");
    writeRightsCombo_->addItem("仅管理员可写", "AdminOnly");
    writeRightsCombo_->setCurrentIndex(2);  // 默认仅管理员可写
    formLayout->addRow("写权限:", writeRightsCombo_);

    mainLayout->addLayout(formLayout);

    // 提示信息
    auto* hintLabel = new QLabel("* 文件大小不能超过 8KB", this);
    QFont hintFont = hintLabel->font();
    hintFont.setPointSize(hintFont.pointSize() - 1);
    hintLabel->setFont(hintFont);
    hintLabel->setStyleSheet("QLabel { color: #666; }");
    mainLayout->addWidget(hintLabel);

    mainLayout->addStretch();

    mainLayout->addWidget(UiHelper::createDivider(this));

    // 按钮
    auto* btnLayout = new QHBoxLayout;
    btnLayout->addStretch();
    cancelButton_ = new ElaPushButton("取消", this);
    UiHelper::styleDefaultButton(cancelButton_);
    connect(cancelButton_, &ElaPushButton::clicked, this, &QDialog::reject);
    btnLayout->addWidget(cancelButton_);
    okButton_ = new ElaPushButton("确定", this);
    UiHelper::stylePrimaryButton(okButton_);
    connect(okButton_, &ElaPushButton::clicked, this, &QDialog::accept);
    btnLayout->addWidget(okButton_);
    mainLayout->addLayout(btnLayout);

    // 初始状态：禁用确定按钮
    okButton_->setEnabled(false);
}

QString CreateFileDialog::fileName() const {
    return nameEdit_->text().trimmed();
}

QString CreateFileDialog::filePath() const {
    return pathEdit_->text().trimmed();
}

QString CreateFileDialog::readRights() const {
    return readRightsCombo_->currentData().toString();
}

QString CreateFileDialog::writeRights() const {
    return writeRightsCombo_->currentData().toString();
}

void CreateFileDialog::onBrowseClicked() {
    QString path = QFileDialog::getOpenFileName(this, "选择文件");
    if (!path.isEmpty()) {
        pathEdit_->setText(path);
        onFilePathChanged();

        // 如果文件名为空，自动填充为本地文件名
        if (nameEdit_->text().trimmed().isEmpty()) {
            QFileInfo fileInfo(path);
            nameEdit_->setText(fileInfo.fileName());
        }
    }
}

void CreateFileDialog::onFilePathChanged() {
    QString path = pathEdit_->text().trimmed();
    if (path.isEmpty()) {
        sizeLabel_->setText("--");
        validate();
        return;
    }

    QFileInfo fileInfo(path);
    if (!fileInfo.exists() || !fileInfo.isFile()) {
        sizeLabel_->setText("文件不存在");
        sizeLabel_->setStyleSheet("QLabel { color: red; }");
        validate();
        return;
    }

    qint64 size = fileInfo.size();
    if (size > MAX_FILE_SIZE) {
        sizeLabel_->setText(QString("%1 字节 (超出限制)").arg(size));
        sizeLabel_->setStyleSheet("QLabel { color: red; }");
    } else {
        sizeLabel_->setText(QString("%1 字节").arg(size));
        sizeLabel_->setStyleSheet("QLabel { color: green; }");
    }

    validate();
}

void CreateFileDialog::validate() {
    bool valid = true;

    // 检查文件名
    if (nameEdit_->text().trimmed().isEmpty()) {
        valid = false;
    }

    // 检查文件路径
    QString path = pathEdit_->text().trimmed();
    if (path.isEmpty()) {
        valid = false;
    } else {
        QFileInfo fileInfo(path);
        if (!fileInfo.exists() || !fileInfo.isFile()) {
            valid = false;
        } else if (fileInfo.size() > MAX_FILE_SIZE) {
            valid = false;
        }
    }

    okButton_->setEnabled(valid);
}

}  // namespace wekey
