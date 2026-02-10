/**
 * @file MessageBox.cpp
 * @brief 自定义消息框实现
 */

#include "MessageBox.h"

#include <QMessageBox>

#include "config/Config.h"

namespace wekey {

void MessageBox::info(QWidget* parent, const QString& title, const QString& message) {
    QMessageBox::information(parent, title, message);
}

void MessageBox::error(QWidget* parent, const QString& title, const Error& err) {
    bool detailed = Config::instance().errorMode() == "detailed";
    QString message = err.toString(detailed);
    QMessageBox::warning(parent, title, message);
}

void MessageBox::error(QWidget* parent, const QString& title, const QString& message) {
    QMessageBox::warning(parent, title, message);
}

}  // namespace wekey
