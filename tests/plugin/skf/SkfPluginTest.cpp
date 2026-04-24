#include <QtTest>

#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wkeyword-macro"
#define private public
#include "plugin/skf/SkfPlugin.h"
#undef private
#pragma clang diagnostic pop

namespace wekey {

namespace {

const auto kDeviceHandle = reinterpret_cast<skf::DEVHANDLE>(quintptr(0x1));
const auto kAppHandle = reinterpret_cast<skf::HAPPLICATION>(quintptr(0x2));
const auto kContainerHandle = reinterpret_cast<skf::HCONTAINER>(quintptr(0x3));
const auto kHashHandle = reinterpret_cast<skf::HANDLE>(quintptr(0x4));
constexpr int kRsaBitLen = 512;
constexpr int kRsaSigBytes = kRsaBitLen / 8;

skf::ULONG fakeGetContainerType(skf::HCONTAINER, skf::ULONG* containerType) {
    *containerType = 1;
    return skf::SAR_OK;
}

skf::ULONG fakeExportPublicKey(skf::HCONTAINER, skf::BOOL, skf::BYTE* keyBlob, skf::ULONG* keyLen) {
    auto* rsaBlob = reinterpret_cast<skf::RSAPUBLICKEYBLOB*>(keyBlob);
    std::memset(rsaBlob, 0, sizeof(*rsaBlob));
    rsaBlob->bitLen = kRsaBitLen;
    *keyLen = sizeof(*rsaBlob);
    return skf::SAR_OK;
}

skf::ULONG fakeDigestInit(skf::DEVHANDLE, skf::ULONG, skf::ECCPUBLICKEYBLOB*, skf::BYTE*, skf::ULONG,
                          skf::HANDLE* hashHandle) {
    *hashHandle = kHashHandle;
    return skf::SAR_OK;
}

skf::ULONG fakeDigest(skf::HANDLE, skf::BYTE*, skf::ULONG, skf::BYTE* digest, skf::ULONG* digestLen) {
    std::memset(digest, 0x5A, 32);
    *digestLen = 32;
    return skf::SAR_OK;
}

skf::ULONG fakeRsaVerify(skf::DEVHANDLE, skf::RSAPUBLICKEYBLOB*, skf::BYTE*, skf::ULONG, skf::BYTE*, skf::ULONG) {
    return skf::SAR_OK;
}

void primeActiveSession(SkfPlugin& plugin) {
    HandleInfo deviceInfo;
    deviceInfo.devHandle = kDeviceHandle;
    plugin.handles_.insert(plugin.makeKey("dev-1"), deviceInfo);

    HandleInfo appInfo;
    appInfo.appHandle = kAppHandle;
    plugin.handles_.insert(plugin.makeKey("dev-1", "app-1"), appInfo);

    HandleInfo containerInfo;
    containerInfo.containerHandle = kContainerHandle;
    plugin.handles_.insert(plugin.makeKey("dev-1", "app-1", "container-1"), containerInfo);

    LoginInfo loginInfo;
    loginInfo.pin = QStringLiteral("123456789");
    loginInfo.role = QStringLiteral("user");
    plugin.loginCache_.insert(QStringLiteral("dev-1/app-1"), loginInfo);
}

void primeVerifyLibrary(SkfPlugin& plugin) {
    plugin.lib_ = std::make_unique<SkfLibrary>(QStringLiteral("/nonexistent"));
    plugin.lib_->GetContainerType = fakeGetContainerType;
    plugin.lib_->ExportPublicKey = fakeExportPublicKey;
    plugin.lib_->DigestInit = fakeDigestInit;
    plugin.lib_->Digest = fakeDigest;
    plugin.lib_->RSAVerify = fakeRsaVerify;
}

}  // namespace

class SkfPluginTest : public QObject {
    Q_OBJECT

private slots:
    void hasActiveDeviceSessionLockedReturnsTrueWhenDeviceKeepsLoginState();
    void hasActiveDeviceSessionLockedReturnsFalseForStandaloneDeviceHandle();
    void verifyDoesNotTearDownLoggedInSession();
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

void SkfPluginTest::verifyDoesNotTearDownLoggedInSession() {
    SkfPlugin plugin;
    primeActiveSession(plugin);
    primeVerifyLibrary(plugin);

    const QByteArray payload("verify-payload");
    const QByteArray signature(kRsaSigBytes, '\x01');

    auto result = plugin.verify(QStringLiteral("dev-1"), QStringLiteral("app-1"),
                                QStringLiteral("container-1"), payload, signature);

    QVERIFY(result.isOk());
    QVERIFY(result.value());
    QVERIFY(plugin.loginCache_.contains(QStringLiteral("dev-1/app-1")));
    QVERIFY(plugin.handles_.contains(plugin.makeKey("dev-1")));
    QVERIFY(plugin.handles_.contains(plugin.makeKey("dev-1", "app-1")));
}

}  // namespace wekey

QTEST_MAIN(wekey::SkfPluginTest)

#include "SkfPluginTest.moc"
