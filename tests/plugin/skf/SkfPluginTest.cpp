#include <QtTest>

#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wkeyword-macro"
#define private public
#include "plugin/skf/SkfPlugin.h"
#undef private
#pragma clang diagnostic pop

namespace wekey {

class SkfPluginTest : public QObject {
    Q_OBJECT

private slots:
    void hasActiveDeviceSessionLockedReturnsTrueWhenDeviceKeepsLoginState();
    void hasActiveDeviceSessionLockedReturnsFalseForStandaloneDeviceHandle();
};

void SkfPluginTest::hasActiveDeviceSessionLockedReturnsTrueWhenDeviceKeepsLoginState() {
    SkfPlugin plugin;

    HandleInfo deviceInfo;
    deviceInfo.devHandle = reinterpret_cast<skf::DEVHANDLE>(quintptr(0x1));
    plugin.handles_.insert(plugin.makeKey("dev-1"), deviceInfo);

    HandleInfo appInfo;
    appInfo.appHandle = reinterpret_cast<skf::HAPPLICATION>(quintptr(0x2));
    plugin.handles_.insert(plugin.makeKey("dev-1", "app-1"), appInfo);

    HandleInfo containerInfo;
    containerInfo.containerHandle = reinterpret_cast<skf::HCONTAINER>(quintptr(0x3));
    plugin.handles_.insert(plugin.makeKey("dev-1", "app-1", "container-1"), containerInfo);

    LoginInfo loginInfo;
    loginInfo.pin = QStringLiteral("123456789");
    loginInfo.role = QStringLiteral("user");
    plugin.loginCache_.insert(QStringLiteral("dev-1/app-1"), loginInfo);

    QVERIFY(plugin.hasActiveDeviceSessionLocked(QStringLiteral("dev-1")));
}

void SkfPluginTest::hasActiveDeviceSessionLockedReturnsFalseForStandaloneDeviceHandle() {
    SkfPlugin plugin;

    HandleInfo deviceInfo;
    deviceInfo.devHandle = reinterpret_cast<skf::DEVHANDLE>(quintptr(0x1));
    plugin.handles_.insert(plugin.makeKey("dev-1"), deviceInfo);

    QVERIFY(!plugin.hasActiveDeviceSessionLocked(QStringLiteral("dev-1")));
}

}  // namespace wekey

QTEST_MAIN(wekey::SkfPluginTest)

#include "SkfPluginTest.moc"
