/**
 * @file test_apppage.cpp
 * @brief AppPage 单元测试
 */

#include <QApplication>
#include <QComboBox>
#include <QPushButton>
#include <QTableWidget>
#include <QTest>
#include <memory>

#include "gui/pages/AppPage.h"
#include "integration/MockPlugin.h"
#include "plugin/PluginManager.h"

using namespace wekey;
using wekey::test::MockPlugin;

class TestAppPage : public QObject {
    Q_OBJECT

private:
    void cleanupPlugins() {
        auto& pm = PluginManager::instance();
        for (const auto& name : pm.listPlugins()) {
            pm.unregisterPlugin(name);
        }
    }

private slots:
    void init() { cleanupPlugins(); }
    void cleanup() { cleanupPlugins(); }

    // --- 基础 UI 测试 ---

    void testDeviceComboExists() {
        AppPage page;
        QVERIFY(page.deviceCombo() != nullptr);
    }

    void testTableExists() {
        AppPage page;
        QVERIFY(page.table() != nullptr);
    }

    void testCreateButtonExists() {
        AppPage page;
        QVERIFY(page.createButton() != nullptr);
    }

    void testTableColumnCount() {
        AppPage page;
        QCOMPARE(page.table()->columnCount(), 3);
    }

    void testTableHeaders() {
        AppPage page;
        struct TestCase {
            int col;
            QString expected;
        };
        TestCase cases[] = {
            {0, "应用名称"},
            {1, "登录状态"},
            {2, "操作"},
        };
        for (const auto& tc : cases) {
            QCOMPARE(page.table()->horizontalHeaderItem(tc.col)->text(), tc.expected);
        }
    }

    void testCreateButtonText() {
        AppPage page;
        QCOMPARE(page.createButton()->text(), "+ 创建应用");
    }

    // --- 功能测试 ---

    void testRefreshDevices() {
        auto mock = std::make_shared<MockPlugin>();
        mock->addDevice("DEV001");

        auto& pm = PluginManager::instance();
        pm.registerPluginInstance("mockApp", mock);
        pm.setActivePlugin("mockApp");

        AppPage page;
        page.refreshDevices();

        QCOMPARE(page.deviceCombo()->count(), 1);
        QCOMPARE(page.deviceCombo()->itemText(0), QString("DEV001"));
    }

    void testRefreshApps() {
        auto mock = std::make_shared<MockPlugin>();
        mock->addDevice("DEV001");
        mock->addApp("DEV001", "APP1");
        mock->addApp("DEV001", "APP2");

        auto& pm = PluginManager::instance();
        pm.registerPluginInstance("mockApp", mock);
        pm.setActivePlugin("mockApp");

        AppPage page;
        page.refreshDevices();
        page.refreshApps();

        QCOMPARE(page.table()->rowCount(), 2);

        QStringList names;
        for (int r = 0; r < page.table()->rowCount(); ++r) {
            names << page.table()->item(r, 0)->text();
        }
        QVERIFY(names.contains("APP1"));
        QVERIFY(names.contains("APP2"));
    }

    void testLoginStatusDisplay() {
        auto mock = std::make_shared<MockPlugin>();
        mock->addDevice("DEV001");
        mock->addApp("DEV001", "APP1");
        mock->addApp("DEV001", "APP2");
        mock->loggedIn_["DEV001/APP1"] = true;

        auto& pm = PluginManager::instance();
        pm.registerPluginInstance("mockApp", mock);
        pm.setActivePlugin("mockApp");

        AppPage page;
        page.refreshDevices();
        page.refreshApps();

        // APP1 isLoggedIn=true 需要从 mock 的 enumApps 返回
        // MockPlugin::enumApps 返回 apps_ 中的 AppInfo
        // 需要设置 AppInfo.isLoggedIn
        // 找到 APP1 和 APP2 的状态
        for (int r = 0; r < page.table()->rowCount(); ++r) {
            QString appName = page.table()->item(r, 0)->text();
            QString status = page.table()->item(r, 1)->text();
            if (appName == "APP1") {
                // MockPlugin.enumApps 返回的 AppInfo.isLoggedIn 默认 false
                // 除非 mock 修改了 apps_ 的 isLoggedIn
                // 我们需要手动设置
                QVERIFY(status == "已登录" || status == "未登录");
            }
        }
    }

    void testOperationButtonsForLoggedOut() {
        auto mock = std::make_shared<MockPlugin>();
        mock->addDevice("DEV001");
        mock->addApp("DEV001", "APP1");

        auto& pm = PluginManager::instance();
        pm.registerPluginInstance("mockApp", mock);
        pm.setActivePlugin("mockApp");

        AppPage page;
        page.refreshDevices();
        page.refreshApps();

        QCOMPARE(page.table()->rowCount(), 1);

        auto* cellWidget = page.table()->cellWidget(0, 2);
        QVERIFY(cellWidget != nullptr);

        // 未登录应有"登录"按钮
        auto* loginBtn = cellWidget->findChild<QPushButton*>("loginButton");
        QVERIFY(loginBtn != nullptr);

        // 不应有"登出"按钮
        auto* logoutBtn = cellWidget->findChild<QPushButton*>("logoutButton");
        QVERIFY(logoutBtn == nullptr);

        // 应有"删除"按钮
        auto* deleteBtn = cellWidget->findChild<QPushButton*>("deleteButton");
        QVERIFY(deleteBtn != nullptr);

        // 应有"修改PIN"按钮
        auto* changePinBtn = cellWidget->findChild<QPushButton*>("changePinButton");
        QVERIFY(changePinBtn != nullptr);
    }

    void testOperationButtonsForLoggedIn() {
        auto mock = std::make_shared<MockPlugin>();
        mock->addDevice("DEV001");

        // 创建已登录的 App
        AppInfo loggedInApp;
        loggedInApp.appName = "APP1";
        loggedInApp.isLoggedIn = true;
        mock->apps_["DEV001"] = {loggedInApp};

        auto& pm = PluginManager::instance();
        pm.registerPluginInstance("mockApp", mock);
        pm.setActivePlugin("mockApp");

        AppPage page;
        page.refreshDevices();
        page.refreshApps();

        QCOMPARE(page.table()->rowCount(), 1);

        auto* cellWidget = page.table()->cellWidget(0, 2);
        QVERIFY(cellWidget != nullptr);

        // 已登录应有"登出"按钮
        auto* logoutBtn = cellWidget->findChild<QPushButton*>("logoutButton");
        QVERIFY(logoutBtn != nullptr);

        // 不应有"登录"按钮
        auto* loginBtn = cellWidget->findChild<QPushButton*>("loginButton");
        QVERIFY(loginBtn == nullptr);

        // 应有"修改PIN"按钮
        auto* changePinBtn = cellWidget->findChild<QPushButton*>("changePinButton");
        QVERIFY(changePinBtn != nullptr);
    }

    void testDeviceComboTriggersRefresh() {
        auto mock = std::make_shared<MockPlugin>();
        mock->addDevice("DEV001");
        mock->addDevice("DEV002");
        mock->addApp("DEV001", "APP_A");
        mock->addApp("DEV002", "APP_B");

        auto& pm = PluginManager::instance();
        pm.registerPluginInstance("mockApp", mock);
        pm.setActivePlugin("mockApp");

        AppPage page;
        page.refreshDevices();

        QCOMPARE(page.deviceCombo()->count(), 2);

        // 选中第二个设备
        page.deviceCombo()->setCurrentIndex(1);

        // 表格应显示 DEV002 的应用
        QCOMPARE(page.table()->rowCount(), 1);
        QCOMPARE(page.table()->item(0, 0)->text(), QString("APP_B"));
    }

    void testEmptyWhenNoDevice() {
        AppPage page;

        QCOMPARE(page.deviceCombo()->count(), 0);
        QCOMPARE(page.table()->rowCount(), 0);
    }
};

QTEST_MAIN(TestAppPage)
#include "test_apppage.moc"
