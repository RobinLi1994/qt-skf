/**
 * @file test_containerpage.cpp
 * @brief ContainerPage 单元测试
 */

#include <QApplication>
#include <QComboBox>
#include <QPushButton>
#include <QTableWidget>
#include <QTest>
#include <memory>

#include "gui/pages/ContainerPage.h"
#include "integration/MockPlugin.h"
#include "plugin/PluginManager.h"

using namespace wekey;
using wekey::test::MockPlugin;

class TestContainerPage : public QObject {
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
        ContainerPage page;
        QVERIFY(page.deviceCombo() != nullptr);
    }

    void testAppComboExists() {
        ContainerPage page;
        QVERIFY(page.appCombo() != nullptr);
    }

    void testTableExists() {
        ContainerPage page;
        QVERIFY(page.table() != nullptr);
    }

    void testCreateButtonExists() {
        ContainerPage page;
        QVERIFY(page.createButton() != nullptr);
    }

    void testTableColumnCount() {
        ContainerPage page;
        QCOMPARE(page.table()->columnCount(), 5);
    }

    void testTableHeaders() {
        ContainerPage page;
        struct TestCase {
            int col;
            QString expected;
        };
        TestCase cases[] = {
            {0, "容器名称"},
            {1, "密钥类型"},
            {2, "密钥状态"},
            {3, "证书状态"},
            {4, "操作"},
        };
        for (const auto& tc : cases) {
            QCOMPARE(page.table()->horizontalHeaderItem(tc.col)->text(), tc.expected);
        }
    }

    void testCreateButtonText() {
        ContainerPage page;
        QCOMPARE(page.createButton()->text(), "+ 创建容器");
    }

    // --- 功能测试 ---

    void testRefreshDevices() {
        auto mock = std::make_shared<MockPlugin>();
        mock->addDevice("DEV001");

        auto& pm = PluginManager::instance();
        pm.registerPluginInstance("mockCtn", mock);
        pm.setActivePlugin("mockCtn");

        ContainerPage page;
        page.refreshDevices();

        QCOMPARE(page.deviceCombo()->count(), 1);
        QCOMPARE(page.deviceCombo()->itemText(0), QString("DEV001"));
    }

    void testRefreshApps() {
        auto mock = std::make_shared<MockPlugin>();
        mock->addDevice("DEV001");
        mock->addApp("DEV001", "APP1");

        auto& pm = PluginManager::instance();
        pm.registerPluginInstance("mockCtn", mock);
        pm.setActivePlugin("mockCtn");

        ContainerPage page;
        page.refreshDevices();
        page.refreshApps();

        QCOMPARE(page.appCombo()->count(), 1);
        QCOMPARE(page.appCombo()->itemText(0), QString("APP1"));
    }

    void testRefreshContainers() {
        auto mock = std::make_shared<MockPlugin>();
        mock->addDevice("DEV001");
        mock->addApp("DEV001", "APP1");
        mock->addContainer("DEV001", "APP1", "CTN1");
        mock->addContainer("DEV001", "APP1", "CTN2");

        auto& pm = PluginManager::instance();
        pm.registerPluginInstance("mockCtn", mock);
        pm.setActivePlugin("mockCtn");

        ContainerPage page;
        page.refreshDevices();
        page.refreshApps();
        page.refreshContainers();

        QCOMPARE(page.table()->rowCount(), 2);

        QStringList names;
        for (int r = 0; r < page.table()->rowCount(); ++r) {
            names << page.table()->item(r, 0)->text();
        }
        QVERIFY(names.contains("CTN1"));
        QVERIFY(names.contains("CTN2"));
    }

    void testContainerTableColumns() {
        auto mock = std::make_shared<MockPlugin>();
        mock->addDevice("DEV001");
        mock->addApp("DEV001", "APP1");

        // 预置一个有详细信息的容器
        ContainerInfo c;
        c.containerName = "CTN1";
        c.keyType = ContainerInfo::KeyType::SM2;
        c.keyGenerated = true;
        c.certImported = true;
        mock->containers_["DEV001/APP1"] = {c};

        auto& pm = PluginManager::instance();
        pm.registerPluginInstance("mockCtn", mock);
        pm.setActivePlugin("mockCtn");

        ContainerPage page;
        page.refreshDevices();
        page.refreshApps();
        page.refreshContainers();

        QCOMPARE(page.table()->rowCount(), 1);

        struct TestCase {
            int col;
            QString expected;
        };
        TestCase cases[] = {
            {0, "CTN1"},
            {1, "SM2"},
            {2, "已生成"},
            {3, "已导入"},
        };
        for (const auto& tc : cases) {
            QCOMPARE(page.table()->item(0, tc.col)->text(), tc.expected);
        }
    }

    void testContainerTableColumnsDefault() {
        auto mock = std::make_shared<MockPlugin>();
        mock->addDevice("DEV001");
        mock->addApp("DEV001", "APP1");
        mock->addContainer("DEV001", "APP1", "CTN1");

        auto& pm = PluginManager::instance();
        pm.registerPluginInstance("mockCtn", mock);
        pm.setActivePlugin("mockCtn");

        ContainerPage page;
        page.refreshDevices();
        page.refreshApps();
        page.refreshContainers();

        QCOMPARE(page.table()->rowCount(), 1);

        // 默认容器: keyType=Unknown, keyGenerated=false, certImported=false
        struct TestCase {
            int col;
            QString expected;
        };
        TestCase cases[] = {
            {1, "未知"},
            {2, "未生成"},
            {3, "未导入"},
        };
        for (const auto& tc : cases) {
            QCOMPARE(page.table()->item(0, tc.col)->text(), tc.expected);
        }
    }

    void testOperationButtons() {
        auto mock = std::make_shared<MockPlugin>();
        mock->addDevice("DEV001");
        mock->addApp("DEV001", "APP1");
        mock->addContainer("DEV001", "APP1", "CTN1");

        auto& pm = PluginManager::instance();
        pm.registerPluginInstance("mockCtn", mock);
        pm.setActivePlugin("mockCtn");

        ContainerPage page;
        page.refreshDevices();
        page.refreshApps();
        page.refreshContainers();

        QCOMPARE(page.table()->rowCount(), 1);

        auto* cellWidget = page.table()->cellWidget(0, 4);
        QVERIFY(cellWidget != nullptr);

        struct TestCase {
            QString objectName;
        };
        TestCase cases[] = {
            {"genCsrButton"},
            {"importCertButton"},
            {"exportCertButton"},
            {"deleteButton"},
        };
        for (const auto& tc : cases) {
            auto* btn = cellWidget->findChild<QPushButton*>(tc.objectName);
            QVERIFY2(btn != nullptr, qPrintable("Missing button: " + tc.objectName));
        }
    }

    void testDeviceComboTriggersAppRefresh() {
        auto mock = std::make_shared<MockPlugin>();
        mock->addDevice("DEV001");
        mock->addDevice("DEV002");
        mock->addApp("DEV001", "APP_A");
        mock->addApp("DEV002", "APP_B");

        auto& pm = PluginManager::instance();
        pm.registerPluginInstance("mockCtn", mock);
        pm.setActivePlugin("mockCtn");

        ContainerPage page;
        page.refreshDevices();

        QCOMPARE(page.deviceCombo()->count(), 2);

        // 切换设备
        page.deviceCombo()->setCurrentIndex(1);

        // 应用下拉框应更新
        QCOMPARE(page.appCombo()->count(), 1);
        QCOMPARE(page.appCombo()->itemText(0), QString("APP_B"));
    }

    void testAppComboTriggersContainerRefresh() {
        auto mock = std::make_shared<MockPlugin>();
        mock->addDevice("DEV001");
        mock->addApp("DEV001", "APP1");
        mock->addApp("DEV001", "APP2");
        mock->addContainer("DEV001", "APP1", "CTN_A");
        mock->addContainer("DEV001", "APP2", "CTN_B");

        auto& pm = PluginManager::instance();
        pm.registerPluginInstance("mockCtn", mock);
        pm.setActivePlugin("mockCtn");

        ContainerPage page;
        page.refreshDevices();

        // 选中 APP2
        page.appCombo()->setCurrentIndex(1);

        QCOMPARE(page.table()->rowCount(), 1);
        QCOMPARE(page.table()->item(0, 0)->text(), QString("CTN_B"));
    }

    void testEmptyWhenNoDevice() {
        ContainerPage page;

        QCOMPARE(page.deviceCombo()->count(), 0);
        QCOMPARE(page.appCombo()->count(), 0);
        QCOMPARE(page.table()->rowCount(), 0);
    }
};

QTEST_MAIN(TestContainerPage)
#include "test_containerpage.moc"
