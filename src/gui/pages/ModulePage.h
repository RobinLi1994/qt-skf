/**
 * @file ModulePage.h
 * @brief 模块管理页 (M5.4)
 */

#pragma once

#include <QPushButton>
#include <QTableWidget>
#include <QWidget>

namespace wekey {

class ModulePage : public QWidget {
    Q_OBJECT

public:
    explicit ModulePage(QWidget* parent = nullptr);

    QTableWidget* table() const;
    QPushButton* addButton() const;

    void refreshTable();

private:
    void setupUi();
    void connectSignals();
    void onAddModule();
    void onDeleteModule(const QString& name);
    void onActivateModule(const QString& name);

    QTableWidget* table_ = nullptr;
    QPushButton* addButton_ = nullptr;
};

}  // namespace wekey
