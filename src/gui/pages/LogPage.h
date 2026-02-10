/**
 * @file LogPage.h
 * @brief 日志查看页 (M5.9)
 */

#pragma once

#include <QComboBox>
#include <QLineEdit>
#include <QPushButton>
#include <QTableView>
#include <QWidget>

#include "log/LogModel.h"

namespace wekey {

class LogPage : public QWidget {
    Q_OBJECT

public:
    explicit LogPage(QWidget* parent = nullptr);

    QLineEdit* searchEdit() const;
    QComboBox* levelCombo() const;
    QPushButton* clearButton() const;
    QTableView* tableView() const;
    LogModel* logModel() const;

private:
    void setupUi();

    QLineEdit* searchEdit_ = nullptr;
    QComboBox* levelCombo_ = nullptr;
    QPushButton* clearButton_ = nullptr;
    QTableView* tableView_ = nullptr;
    LogModel* logModel_ = nullptr;
};

}  // namespace wekey
