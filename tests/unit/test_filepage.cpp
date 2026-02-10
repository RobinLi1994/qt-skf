/**
 * @file test_filepage.cpp
 * @brief FilePage 单元测试
 */

#include <QApplication>
#include <QComboBox>
#include <QLabel>
#include <QPushButton>
#include <QTableWidget>
#include <QTest>
#include <memory>

#include "gui/pages/FilePage.h"
#include "integration/MockPlugin.h"
#include "plugin/PluginManager.h"

using namespace wekey;
using wekey::test::MockPlugin;

class TestFilePage : public QObject {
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

    void testConstructor() {
        FilePage page;
        // 构造函数不应崩溃
        QVERIFY(true);
    }

    void testTableExists() {
        FilePage page;
        auto* table = page.findChild<QTableWidget*>();
        QVERIFY(table != nullptr);
    }

    void testDeviceComboBoxExists() {
        FilePage page;
        auto combos = page.findChildren<QComboBox*>();
        QVERIFY(combos.size() >= 2);
    }

    void testButtonsExist() {
        FilePage page;
        auto buttons = page.findChildren<QPushButton*>();
        // 至少应该有"创建文件"和"刷新"按钮
        QVERIFY(buttons.size() >= 2);
    }

    void testTableColumnCount() {
        FilePage page;
        auto* table = page.findChild<QTableWidget*>();
        QVERIFY(table != nullptr);
        QCOMPARE(table->columnCount(), 3);
    }

    void testTableHeaders() {
        FilePage page;
        auto* table = page.findChild<QTableWidget*>();
        QVERIFY(table != nullptr);

        struct TestCase {
            int col;
            QString expected;
        };
        TestCase cases[] = {
            {0, "文件名"},
            {1, "大小"},
            {2, "操作"},
        };
        for (const auto& tc : cases) {
            QCOMPARE(table->horizontalHeaderItem(tc.col)->text(), tc.expected);
        }
    }

    // --- 功能测试 ---

    void testInitialStateButtonsDisabled() {
        FilePage page;
        auto buttons = page.findChildren<QPushButton*>();

        // 查找"创建文件"按钮
        QPushButton* createButton = nullptr;
        for (auto* btn : buttons) {
            if (btn->text() == "创建文件") {
                createButton = btn;
                break;
            }
        }

        QVERIFY(createButton != nullptr);
        // 初始状态应该禁用
        QVERIFY(!createButton->isEnabled());
    }

    void testLoadDevicesPopulatesComboBox() {
        auto mock = std::make_shared<MockPlugin>();
        DeviceInfo d1;
        d1.deviceName = "DEV001";
        d1.serialNumber = "SN001";
        DeviceInfo d2;
        d2.deviceName = "DEV002";
        d2.serialNumber = "SN002";
        mock->devices_ = {d1, d2};

        auto& pm = PluginManager::instance();
        pm.registerPluginInstance("mockFile", mock);
        pm.setActivePlugin("mockFile");

        FilePage page;

        // 查找设备下拉框（第一个 QComboBox）
        auto combos = page.findChildren<QComboBox*>();
        QVERIFY(combos.size() >= 2);

        auto* deviceCombo = combos[0];
        QCOMPARE(deviceCombo->count(), 2);
        QCOMPARE(deviceCombo->itemText(0), "SN001");
        QCOMPARE(deviceCombo->itemText(1), "SN002");
    }

    void testSelectDeviceLoadsApps() {
        auto mock = std::make_shared<MockPlugin>();
        mock->addDevice("DEV001");
        mock->addApp("DEV001", "TestApp1");
        mock->addApp("DEV001", "TestApp2");

        auto& pm = PluginManager::instance();
        pm.registerPluginInstance("mockFile", mock);
        pm.setActivePlugin("mockFile");

        FilePage page;

        auto combos = page.findChildren<QComboBox*>();
        QVERIFY(combos.size() >= 2);

        auto* deviceCombo = combos[0];
        auto* appCombo = combos[1];

        // 触发设备选择
        deviceCombo->setCurrentIndex(0);

        // 应该加载应用列表
        QCOMPARE(appCombo->count(), 2);
        QCOMPARE(appCombo->itemText(0), "TestApp1");
        QCOMPARE(appCombo->itemText(1), "TestApp2");
    }

    void testSelectAppLoadsFiles() {
        auto mock = std::make_shared<MockPlugin>();
        mock->addDevice("DEV001");
        mock->addApp("DEV001", "APP001", "TestApp");
        mock->writeFile("DEV001", "APP001", "file1.txt", "data1");
        mock->writeFile("DEV001", "APP001", "file2.dat", "data2");

        auto& pm = PluginManager::instance();
        pm.registerPluginInstance("mockFile", mock);
        pm.setActivePlugin("mockFile");

        FilePage page;

        auto combos = page.findChildren<QComboBox*>();
        auto* deviceCombo = combos[0];
        auto* appCombo = combos[1];
        auto* table = page.findChild<QTableWidget*>();

        // 选择设备和应用
        deviceCombo->setCurrentIndex(0);
        appCombo->setCurrentIndex(0);

        // 应该加载文件列表
        QCOMPARE(table->rowCount(), 2);
        QCOMPARE(table->item(0, 0)->text(), "file1.txt");
        QCOMPARE(table->item(1, 0)->text(), "file2.dat");
    }

    void testFileRowHasOperationButtons() {
        auto mock = std::make_shared<MockPlugin>();
        mock->addDevice("DEV001");
        mock->addApp("DEV001", "APP001", "TestApp");
        mock->writeFile("DEV001", "APP001", "test.txt", "test data");

        auto& pm = PluginManager::instance();
        pm.registerPluginInstance("mockFile", mock);
        pm.setActivePlugin("mockFile");

        FilePage page;

        auto combos = page.findChildren<QComboBox*>();
        auto* deviceCombo = combos[0];
        auto* appCombo = combos[1];
        auto* table = page.findChild<QTableWidget*>();

        deviceCombo->setCurrentIndex(0);
        appCombo->setCurrentIndex(0);

        QCOMPARE(table->rowCount(), 1);

        // 检查操作列是否有按钮
        auto* cellWidget = table->cellWidget(0, 2);
        QVERIFY(cellWidget != nullptr);

        auto buttons = cellWidget->findChildren<QPushButton*>();
        QVERIFY(buttons.size() >= 2);  // 至少有"读取"和"删除"按钮
    }

    void testRefreshMethod() {
        auto mock = std::make_shared<MockPlugin>();
        mock->addDevice("DEV001");

        auto& pm = PluginManager::instance();
        pm.registerPluginInstance("mockFile", mock);
        pm.setActivePlugin("mockFile");

        FilePage page;

        // 添加新设备后刷新
        mock->addDevice("DEV002");
        page.refresh();

        auto combos = page.findChildren<QComboBox*>();
        auto* deviceCombo = combos[0];

        QCOMPARE(deviceCombo->count(), 2);
    }

    void testEmptyWhenNoDevices() {
        FilePage page;

        auto combos = page.findChildren<QComboBox*>();
        auto* deviceCombo = combos[0];
        auto* table = page.findChild<QTableWidget*>();

        QCOMPARE(deviceCombo->count(), 0);
        QCOMPARE(table->rowCount(), 0);
    }

    void testCreateButtonEnabledWhenAppSelected() {
        auto mock = std::make_shared<MockPlugin>();
        mock->addDevice("DEV001");
        mock->addApp("DEV001", "APP001");

        auto& pm = PluginManager::instance();
        pm.registerPluginInstance("mockFile", mock);
        pm.setActivePlugin("mockFile");

        FilePage page;

        auto combos = page.findChildren<QComboBox*>();
        auto* deviceCombo = combos[0];
        auto* appCombo = combos[1];

        // 查找"创建文件"按钮
        QPushButton* createButton = nullptr;
        auto buttons = page.findChildren<QPushButton*>();
        for (auto* btn : buttons) {
            if (btn->text() == "创建文件") {
                createButton = btn;
                break;
            }
        }
        QVERIFY(createButton != nullptr);

        // 构造时已自动选择第一个设备和应用，按钮应该启用
        QCOMPARE(deviceCombo->currentIndex(), 0);
        QCOMPARE(appCombo->currentIndex(), 0);
        QVERIFY(createButton->isEnabled());
    }
};

QTEST_MAIN(TestFilePage)
#include "test_filepage.moc"
