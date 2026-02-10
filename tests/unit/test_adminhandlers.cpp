/**
 * @file test_adminhandlers.cpp
 * @brief 管理接口处理器单元测试 (M4.6)
 *
 * 测试所有管理接口：模块、设备、应用、容器、文件、配置
 * 无真实设备时，设备/应用/容器/文件操作返回 NoActiveModule 错误
 * 模块和配置操作可以部分成功
 */

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTest>

#include "api/handlers/AdminHandlers.h"

using namespace wekey;
using namespace wekey::api;

class TestAdminHandlers : public QObject {
    Q_OBJECT

private:
    HttpRequest makeGet(const QString& path) {
        HttpRequest req;
        req.method = HttpMethod::GET;
        req.path = path;
        return req;
    }

    HttpRequest makePost(const QString& path, const QJsonObject& body) {
        HttpRequest req;
        req.method = HttpMethod::POST;
        req.path = path;
        req.body = QString::fromUtf8(QJsonDocument(body).toJson(QJsonDocument::Compact));
        return req;
    }

    HttpRequest makeDelete(const QString& path, const QJsonObject& body) {
        HttpRequest req;
        req.method = HttpMethod::DELETE;
        req.path = path;
        req.body = QString::fromUtf8(QJsonDocument(body).toJson(QJsonDocument::Compact));
        return req;
    }

    QJsonObject parseBody(const HttpResponse& resp) {
        return QJsonDocument::fromJson(resp.body.toUtf8()).object();
    }

private slots:
    void initTestCase() {}
    void cleanupTestCase() {}

    // ==================== Module Management ====================

    void testModList() {
        auto resp = AdminHandlers::handleModList(makeGet("/admin/mod/list"));
        QCOMPARE(resp.statusCode, 200);
        auto json = parseBody(resp);
        QCOMPARE(json["code"].toInt(), 0);
        QVERIFY(json["data"].isArray());
    }

    void testModCreateAndDelete() {
        // Create succeeds even with non-existent path (by design)
        QJsonObject body;
        body["modName"] = "test_mod";
        body["modPath"] = "/nonexistent/path/libskf.dylib";
        auto resp = AdminHandlers::handleModCreate(makePost("/admin/mod/create", body));
        auto json = parseBody(resp);
        QCOMPARE(json["code"].toInt(), 0);

        // Verify it appears in list
        auto listResp = AdminHandlers::handleModList(makeGet("/admin/mod/list"));
        auto listJson = parseBody(listResp);
        QVERIFY(listJson["data"].toArray().size() >= 1);

        // Duplicate create should fail
        auto dupResp = AdminHandlers::handleModCreate(makePost("/admin/mod/create", body));
        auto dupJson = parseBody(dupResp);
        QVERIFY(dupJson["code"].toInt() != 0);

        // Clean up
        QJsonObject delBody;
        delBody["modName"] = "test_mod";
        AdminHandlers::handleModDelete(makeDelete("/admin/mod/delete", delBody));
    }

    void testModCreateMissingParams() {
        QJsonObject body;
        body["modName"] = "test_mod";
        // missing modPath
        auto resp = AdminHandlers::handleModCreate(makePost("/admin/mod/create", body));
        auto json = parseBody(resp);
        QCOMPARE(json["code"].toInt(), static_cast<int>(Error::InvalidParam));
    }

    void testModActiveNotFound() {
        QJsonObject body;
        body["modName"] = "nonexistent_mod";
        auto resp = AdminHandlers::handleModActive(makePost("/admin/mod/active", body));
        auto json = parseBody(resp);
        QVERIFY(json["code"].toInt() != 0);
    }

    void testModDeleteNotFound() {
        QJsonObject body;
        body["modName"] = "nonexistent_mod";
        auto resp = AdminHandlers::handleModDelete(makeDelete("/admin/mod/delete", body));
        auto json = parseBody(resp);
        QVERIFY(json["code"].toInt() != 0);
    }

    // ==================== Device Management ====================

    void testDevListNoModule() {
        auto resp = AdminHandlers::handleDevList(makeGet("/admin/dev/list"));
        QCOMPARE(resp.statusCode, 200);
        auto json = parseBody(resp);
        QCOMPARE(json["code"].toInt(), static_cast<int>(Error::NoActiveModule));
    }

    void testDevChangeAuthNoModule() {
        QJsonObject body;
        body["serialNumber"] = "SN12345";
        body["oldPin"] = "123456";
        body["newPin"] = "654321";
        auto resp = AdminHandlers::handleDevChangeAuth(makePost("/admin/dev/change-auth", body));
        auto json = parseBody(resp);
        QCOMPARE(json["code"].toInt(), static_cast<int>(Error::NoActiveModule));
    }

    void testDevSetLabelNoModule() {
        QJsonObject body;
        body["serialNumber"] = "SN12345";
        body["label"] = "My Device";
        auto resp = AdminHandlers::handleDevSetLabel(makePost("/admin/dev/set-label", body));
        auto json = parseBody(resp);
        QCOMPARE(json["code"].toInt(), static_cast<int>(Error::NoActiveModule));
    }

    // ==================== Application Management ====================

    void testAppListNoModule() {
        HttpRequest req = makeGet("/admin/app/list");
        req.queryParams["serialNumber"] = "SN12345";
        auto resp = AdminHandlers::handleAppList(req);
        auto json = parseBody(resp);
        QCOMPARE(json["code"].toInt(), static_cast<int>(Error::NoActiveModule));
    }

    void testAppCreateNoModule() {
        QJsonObject body;
        body["serialNumber"] = "SN12345";
        body["appName"] = "TestApp";
        body["adminPin"] = "123456";
        body["userPin"] = "654321";
        auto resp = AdminHandlers::handleAppCreate(makePost("/admin/app/create", body));
        auto json = parseBody(resp);
        QCOMPARE(json["code"].toInt(), static_cast<int>(Error::NoActiveModule));
    }

    void testAppDeleteNoModule() {
        QJsonObject body;
        body["serialNumber"] = "SN12345";
        body["appName"] = "TestApp";
        auto resp = AdminHandlers::handleAppDelete(makeDelete("/admin/app/delete", body));
        auto json = parseBody(resp);
        QCOMPARE(json["code"].toInt(), static_cast<int>(Error::NoActiveModule));
    }

    void testAppLoginNoModule() {
        QJsonObject body;
        body["serialNumber"] = "SN12345";
        body["appName"] = "TAGM";
        body["role"] = "user";
        body["pin"] = "123456";
        auto resp = AdminHandlers::handleAppLogin(makePost("/admin/app/login", body));
        auto json = parseBody(resp);
        QVERIFY(json["code"].toInt() != 0);
    }

    void testAppLogoutNoModule() {
        QJsonObject body;
        body["serialNumber"] = "SN12345";
        body["appName"] = "TAGM";
        auto resp = AdminHandlers::handleAppLogout(makePost("/admin/app/logout", body));
        auto json = parseBody(resp);
        QCOMPARE(json["code"].toInt(), static_cast<int>(Error::NoActiveModule));
    }

    void testAppUpdatePinNoModule() {
        QJsonObject body;
        body["serialNumber"] = "SN12345";
        body["appName"] = "TAGM";
        body["role"] = "user";
        body["oldPin"] = "123456";
        body["newPin"] = "654321";
        auto resp = AdminHandlers::handleAppUpdatePin(makePost("/admin/app/update-pin", body));
        auto json = parseBody(resp);
        QCOMPARE(json["code"].toInt(), static_cast<int>(Error::NoActiveModule));
    }

    void testAppUnblockNoModule() {
        QJsonObject body;
        body["serialNumber"] = "SN12345";
        body["appName"] = "TAGM";
        body["adminPin"] = "123456";
        auto resp = AdminHandlers::handleAppUnblock(makePost("/admin/app/unblock", body));
        auto json = parseBody(resp);
        QCOMPARE(json["code"].toInt(), static_cast<int>(Error::NoActiveModule));
    }

    // ==================== Container Management ====================

    void testContainerListNoModule() {
        HttpRequest req = makeGet("/admin/container/list");
        req.queryParams["serialNumber"] = "SN12345";
        req.queryParams["appName"] = "TAGM";
        auto resp = AdminHandlers::handleContainerList(req);
        auto json = parseBody(resp);
        QCOMPARE(json["code"].toInt(), static_cast<int>(Error::NoActiveModule));
    }

    void testContainerCreateNoModule() {
        QJsonObject body;
        body["serialNumber"] = "SN12345";
        body["appName"] = "TAGM";
        body["containerName"] = "TrustAsia";
        auto resp = AdminHandlers::handleContainerCreate(makePost("/admin/container/create", body));
        auto json = parseBody(resp);
        QCOMPARE(json["code"].toInt(), static_cast<int>(Error::NoActiveModule));
    }

    void testContainerDeleteNoModule() {
        QJsonObject body;
        body["serialNumber"] = "SN12345";
        body["appName"] = "TAGM";
        body["containerName"] = "TrustAsia";
        auto resp = AdminHandlers::handleContainerDelete(
            makeDelete("/admin/container/delete", body));
        auto json = parseBody(resp);
        QCOMPARE(json["code"].toInt(), static_cast<int>(Error::NoActiveModule));
    }

    void testContainerGenCsrNoModule() {
        QJsonObject body;
        body["serialNumber"] = "SN12345";
        body["appName"] = "TAGM";
        body["containerName"] = "TrustAsia";
        body["keyPairType"] = "SM2_sm2p256v1";
        body["cname"] = "CN";
        auto resp = AdminHandlers::handleContainerGenCsr(
            makePost("/admin/container/gen-csr", body));
        auto json = parseBody(resp);
        QVERIFY(json["code"].toInt() != 0);
    }

    void testContainerImportCertNoModule() {
        QJsonObject body;
        body["serialNumber"] = "SN12345";
        body["appName"] = "TAGM";
        body["containerName"] = "TrustAsia";
        body["cert"] = "-----BEGIN CERTIFICATE-----\ntest\n-----END CERTIFICATE-----";
        auto resp = AdminHandlers::handleContainerImportCert(
            makePost("/admin/container/import-cert", body));
        auto json = parseBody(resp);
        QVERIFY(json["code"].toInt() != 0);
    }

    void testContainerExportCertNoModule() {
        HttpRequest req = makeGet("/admin/container/export-cert");
        req.queryParams["serialNumber"] = "SN12345";
        req.queryParams["appName"] = "TAGM";
        req.queryParams["containerName"] = "TrustAsia";
        auto resp = AdminHandlers::handleContainerExportCert(req);
        auto json = parseBody(resp);
        QVERIFY(json["code"].toInt() != 0);
    }

    void testContainerVerifyNoModule() {
        QJsonObject body;
        body["serialNumber"] = "SN12345";
        body["appName"] = "TAGM";
        body["containerName"] = "TrustAsia";
        auto resp = AdminHandlers::handleContainerVerify(
            makePost("/admin/container/verify", body));
        auto json = parseBody(resp);
        QVERIFY(json["code"].toInt() != 0);
    }

    // ==================== File Management ====================

    void testFileListNoModule() {
        HttpRequest req = makeGet("/admin/file/list");
        req.queryParams["serialNumber"] = "SN12345";
        req.queryParams["appName"] = "TAGM";
        auto resp = AdminHandlers::handleFileList(req);
        auto json = parseBody(resp);
        QCOMPARE(json["code"].toInt(), static_cast<int>(Error::NoActiveModule));
    }

    void testFileCreateNoModule() {
        QJsonObject body;
        body["serialNumber"] = "SN12345";
        body["appName"] = "TAGM";
        body["fileName"] = "test.dat";
        body["size"] = 1024;
        auto resp = AdminHandlers::handleFileCreate(makePost("/admin/file/create", body));
        auto json = parseBody(resp);
        QCOMPARE(json["code"].toInt(), static_cast<int>(Error::NoActiveModule));
    }

    void testFileReadNoModule() {
        HttpRequest req = makeGet("/admin/file/read");
        req.queryParams["serialNumber"] = "SN12345";
        req.queryParams["appName"] = "TAGM";
        req.queryParams["fileName"] = "test.dat";
        auto resp = AdminHandlers::handleFileRead(req);
        auto json = parseBody(resp);
        QCOMPARE(json["code"].toInt(), static_cast<int>(Error::NoActiveModule));
    }

    void testFileDeleteNoModule() {
        QJsonObject body;
        body["serialNumber"] = "SN12345";
        body["appName"] = "TAGM";
        body["fileName"] = "test.dat";
        auto resp = AdminHandlers::handleFileDelete(makeDelete("/admin/file/delete", body));
        auto json = parseBody(resp);
        QCOMPARE(json["code"].toInt(), static_cast<int>(Error::NoActiveModule));
    }

    // ==================== Settings Management ====================

    void testSettingsGetDefaults() {
        auto resp = AdminHandlers::handleSettingsGetDefaults(
            makeGet("/admin/settings/defaults"));
        QCOMPARE(resp.statusCode, 200);
        auto json = parseBody(resp);
        QCOMPARE(json["code"].toInt(), 0);
        QVERIFY(json["data"].isObject());
    }

    void testSettingsSetDefaults() {
        QJsonObject body;
        body["appName"] = "TestApp";
        body["containerName"] = "TestContainer";
        body["commonName"] = "Test CN";
        body["organization"] = "Test Org";
        body["unit"] = "Test Unit";
        body["role"] = "user";
        auto resp = AdminHandlers::handleSettingsSetDefaults(
            makePost("/admin/settings/defaults", body));
        auto json = parseBody(resp);
        QCOMPARE(json["code"].toInt(), 0);
    }

    // ==================== Parameter Validation ====================

    void testDevChangeAuthInvalidBody() {
        HttpRequest req;
        req.method = HttpMethod::POST;
        req.path = "/admin/dev/change-auth";
        req.body = "not json";
        auto resp = AdminHandlers::handleDevChangeAuth(req);
        auto json = parseBody(resp);
        QCOMPARE(json["code"].toInt(), static_cast<int>(Error::InvalidParam));
    }

    void testAppCreateMissingFields() {
        QJsonObject body;
        body["serialNumber"] = "SN12345";
        // missing appName, adminPin, userPin
        auto resp = AdminHandlers::handleAppCreate(makePost("/admin/app/create", body));
        auto json = parseBody(resp);
        QCOMPARE(json["code"].toInt(), static_cast<int>(Error::InvalidParam));
    }

    void testContainerCreateMissingFields() {
        QJsonObject body;
        body["serialNumber"] = "SN12345";
        // missing appName, containerName
        auto resp = AdminHandlers::handleContainerCreate(
            makePost("/admin/container/create", body));
        auto json = parseBody(resp);
        QCOMPARE(json["code"].toInt(), static_cast<int>(Error::InvalidParam));
    }

    void testFileCreateMissingFields() {
        QJsonObject body;
        body["serialNumber"] = "SN12345";
        // missing appName, fileName, size
        auto resp = AdminHandlers::handleFileCreate(makePost("/admin/file/create", body));
        auto json = parseBody(resp);
        QCOMPARE(json["code"].toInt(), static_cast<int>(Error::InvalidParam));
    }
};

QTEST_MAIN(TestAdminHandlers)
#include "test_adminhandlers.moc"
