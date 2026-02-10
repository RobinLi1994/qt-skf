/**
 * @file ModulePage.cpp
 * @brief 模块管理页实现
 */

#include "ModulePage.h"

#include <QFileDialog>
#include <QFileInfo>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QPushButton>
#include <QVBoxLayout>

#include "config/Config.h"
#include "gui/dialogs/MessageBox.h"
#include "plugin/PluginManager.h"

namespace wekey {

ModulePage::ModulePage(QWidget* parent) : QWidget(parent) {
    setupUi();
    connectSignals();
    refreshTable();
}

QTableWidget* ModulePage::table() const { return table_; }

QPushButton* ModulePage::addButton() const { return addButton_; }

void ModulePage::setupUi() {
    auto* layout = new QVBoxLayout(this);

    auto* titleLabel = new QLabel("驱动模块管理");
    titleLabel->setObjectName("pageTitle");
    layout->addWidget(titleLabel);

    addButton_ = new QPushButton("+ 添加模块");
    addButton_->setObjectName("primaryButton");
    layout->addWidget(addButton_, 0, Qt::AlignLeft);

    table_ = new QTableWidget(0, 4);
    table_->setHorizontalHeaderLabels({"名称", "路径", "状态", "操作"});
    table_->verticalHeader()->setVisible(false);
    table_->verticalHeader()->setDefaultSectionSize(36);
    table_->horizontalHeader()->setSectionResizeMode(0, QHeaderView::ResizeToContents);
    table_->horizontalHeader()->setSectionResizeMode(1, QHeaderView::Stretch);
    table_->horizontalHeader()->setSectionResizeMode(2, QHeaderView::ResizeToContents);
    table_->horizontalHeader()->setSectionResizeMode(3, QHeaderView::ResizeToContents);
    table_->setSelectionBehavior(QAbstractItemView::SelectRows);
    table_->setEditTriggers(QAbstractItemView::NoEditTriggers);
    layout->addWidget(table_);
}

void ModulePage::connectSignals() {
    auto& pm = PluginManager::instance();
    connect(addButton_, &QPushButton::clicked, this, &ModulePage::onAddModule);
    connect(&pm, &PluginManager::pluginRegistered, this, &ModulePage::refreshTable);
    connect(&pm, &PluginManager::pluginUnregistered, this, &ModulePage::refreshTable);
    connect(&pm, &PluginManager::activePluginChanged, this, &ModulePage::refreshTable);
}

void ModulePage::onAddModule() {
    QString filter = "SKF 库文件 (*.dll *.dylib *.so);;所有文件 (*)";
    QString filePath = QFileDialog::getOpenFileName(this, "选择 SKF 库文件", QString(), filter);
    if (filePath.isEmpty()) {
        return;
    }

    QFileInfo fi(filePath);
    QString name = fi.completeBaseName();
    if (name.startsWith("lib")) {
        name = name.mid(3);
    }

    auto result = PluginManager::instance().registerPlugin(name, filePath);
    if (!result.isOk()) {
        MessageBox::error(this, "添加模块失败", result.error());
    } else {
        Config::instance().setModPath(name, filePath);
        Config::instance().save();
    }
}

void ModulePage::refreshTable() {
    table_->setRowCount(0);

    auto& pm = PluginManager::instance();
    QStringList plugins = pm.listPlugins();
    QString activeName = pm.activePluginName();

    for (const auto& name : plugins) {
        int row = table_->rowCount();
        table_->insertRow(row);

        table_->setItem(row, 0, new QTableWidgetItem(name));
        table_->setItem(row, 1, new QTableWidgetItem(pm.getPluginPath(name)));

        bool isActive = (name == activeName);
        table_->setItem(row, 2, new QTableWidgetItem(isActive ? "已激活" : "未激活"));

        // 操作列
        auto* actionWidget = new QWidget();
        auto* actionLayout = new QHBoxLayout(actionWidget);
        actionLayout->setContentsMargins(2, 2, 2, 2);

        if (!isActive) {
            auto* activateBtn = new QPushButton("激活");
            activateBtn->setObjectName("activateButton");
            connect(activateBtn, &QPushButton::clicked, this, [this, name]() {
                onActivateModule(name);
            });
            actionLayout->addWidget(activateBtn);
        }

        auto* deleteBtn = new QPushButton("删除");
        deleteBtn->setObjectName("deleteButton");
        connect(deleteBtn, &QPushButton::clicked, this, [this, name]() {
            onDeleteModule(name);
        });
        actionLayout->addWidget(deleteBtn);

        table_->setCellWidget(row, 3, actionWidget);
    }
}

void ModulePage::onDeleteModule(const QString& name) {
    auto result = PluginManager::instance().unregisterPlugin(name);
    if (!result.isOk()) {
        MessageBox::error(this, "删除模块失败", result.error());
    } else {
        auto& config = Config::instance();
        config.removeModPath(name);
        if (config.activedModName() == name) {
            config.setActivedModName(QString());
        }
        config.save();
    }
}

void ModulePage::onActivateModule(const QString& name) {
    auto result = PluginManager::instance().setActivePlugin(name);
    if (!result.isOk()) {
        MessageBox::error(this, "激活模块失败", result.error());
    } else {
        Config::instance().setActivedModName(name);
        Config::instance().save();
    }
}

}  // namespace wekey
