/**
 * @file LogPage.cpp
 * @brief 日志查看页实现
 */

#include "LogPage.h"

#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QVBoxLayout>

namespace wekey {

LogPage::LogPage(QWidget* parent) : QWidget(parent) { setupUi(); }

QLineEdit* LogPage::searchEdit() const { return searchEdit_; }

QComboBox* LogPage::levelCombo() const { return levelCombo_; }

QPushButton* LogPage::clearButton() const { return clearButton_; }

QTableView* LogPage::tableView() const { return tableView_; }

LogModel* LogPage::logModel() const { return logModel_; }

void LogPage::setupUi() {
    auto* layout = new QVBoxLayout(this);

    auto* titleLabel = new QLabel("日志查看");
    titleLabel->setObjectName("pageTitle");
    layout->addWidget(titleLabel);

    auto* filterLayout = new QHBoxLayout;
    filterLayout->addWidget(new QLabel("搜索:"));
    searchEdit_ = new QLineEdit;
    searchEdit_->setPlaceholderText("搜索日志...");
    filterLayout->addWidget(searchEdit_, 1);
    filterLayout->addWidget(new QLabel("级别:"));
    levelCombo_ = new QComboBox;
    levelCombo_->addItems({"All", "Debug", "Info", "Warn", "Error"});
    filterLayout->addWidget(levelCombo_);
    clearButton_ = new QPushButton("清空");
    clearButton_->setObjectName("secondaryButton");
    filterLayout->addWidget(clearButton_);
    layout->addLayout(filterLayout);

    logModel_ = new LogModel(this);
    logModel_->connectToLogger();

    tableView_ = new QTableView;
    tableView_->setModel(logModel_);
    tableView_->verticalHeader()->setVisible(false);
    tableView_->verticalHeader()->setDefaultSectionSize(36);
    tableView_->horizontalHeader()->setStretchLastSection(true);
    tableView_->setSelectionBehavior(QAbstractItemView::SelectRows);
    tableView_->setEditTriggers(QAbstractItemView::NoEditTriggers);
    layout->addWidget(tableView_);

    connect(searchEdit_, &QLineEdit::textChanged, logModel_, &LogModel::setSearchText);

    connect(levelCombo_, &QComboBox::currentIndexChanged, this, [this](int index) {
        LogLevel level = LogLevel::Debug;
        switch (index) {
            case 1: level = LogLevel::Debug; break;
            case 2: level = LogLevel::Info; break;
            case 3: level = LogLevel::Warn; break;
            case 4: level = LogLevel::Error; break;
            default: level = LogLevel::Debug; break;
        }
        logModel_->setFilterLevel(level);
    });

    connect(clearButton_, &QPushButton::clicked, logModel_, &LogModel::clear);
}

}  // namespace wekey
