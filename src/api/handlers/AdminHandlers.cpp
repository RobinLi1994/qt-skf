/**
 * @file AdminHandlers.cpp
 * @brief 管理接口处理器实现 (M4.6)
 */

#include "AdminHandlers.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>

#include "api/dto/Request.h"
#include "api/dto/Response.h"
#include "config/Config.h"
#include "core/application/AppService.h"
#include "core/container/ContainerService.h"
#include "core/crypto/CertService.h"
#include "core/device/DeviceService.h"
#include "core/file/FileService.h"
#include "plugin/PluginManager.h"

namespace wekey {
namespace api {

namespace {

HttpResponse makeOkResponse(const QJsonValue& data = QJsonValue::Null) {
    HttpResponse resp;
    QJsonObject body;
    body["code"] = 0;
    body["message"] = "success";
    body["data"] = data;
    resp.setSuccess();
    resp.body = QString::fromUtf8(QJsonDocument(body).toJson(QJsonDocument::Compact));
    return resp;
}

HttpResponse makeErrResponse(const Error& error) {
    HttpResponse resp;
    QJsonObject body;
    body["code"] = static_cast<int>(error.code());
    body["message"] = error.friendlyMessage();
    body["data"] = QJsonValue::Null;
    resp.setSuccess();
    resp.body = QString::fromUtf8(QJsonDocument(body).toJson(QJsonDocument::Compact));
    return resp;
}

HttpResponse makeInputError(const Error& error) {
    HttpResponse resp;
    resp.setError(error);
    return resp;
}

}  // namespace

// ==============================================================================
// Module Management
// ==============================================================================

HttpResponse AdminHandlers::handleModList(const HttpRequest& /*request*/) {
    auto& pm = PluginManager::instance();
    auto names = pm.listPlugins();

    QJsonArray arr;
    for (const auto& name : names) {
        QJsonObject mod;
        mod["modName"] = name;
        mod["modPath"] = pm.getPluginPath(name);
        mod["active"] = (name == pm.activePluginName());
        arr.append(mod);
    }

    return makeOkResponse(arr);
}

HttpResponse AdminHandlers::handleModCreate(const HttpRequest& request) {
    auto jsonResult = request.jsonBody();
    if (jsonResult.isErr()) return makeInputError(jsonResult.error());

    auto reqResult = CreateModuleRequest::fromJson(jsonResult.value());
    if (reqResult.isErr()) return makeInputError(reqResult.error());

    auto& req = reqResult.value();
    auto valResult = req.validate();
    if (valResult.isErr()) return makeInputError(valResult.error());

    auto result = PluginManager::instance().registerPlugin(req.modName, req.modPath, false);
    if (result.isErr()) return makeErrResponse(result.error());

    Config::instance().setModPath(req.modName, req.modPath);
    Config::instance().save();

    return makeOkResponse();
}

HttpResponse AdminHandlers::handleModActive(const HttpRequest& request) {
    auto jsonResult = request.jsonBody();
    if (jsonResult.isErr()) return makeInputError(jsonResult.error());

    auto reqResult = ActiveModuleRequest::fromJson(jsonResult.value());
    if (reqResult.isErr()) return makeInputError(reqResult.error());

    auto& req = reqResult.value();
    auto valResult = req.validate();
    if (valResult.isErr()) return makeInputError(valResult.error());

    auto result = PluginManager::instance().setActivePlugin(req.modName, false);
    if (result.isErr()) return makeErrResponse(result.error());

    Config::instance().setActivedModName(req.modName);
    Config::instance().save();

    return makeOkResponse();
}

HttpResponse AdminHandlers::handleModDelete(const HttpRequest& request) {
    auto jsonResult = request.jsonBody();
    if (jsonResult.isErr()) return makeInputError(jsonResult.error());

    auto reqResult = DeleteModuleRequest::fromJson(jsonResult.value());
    if (reqResult.isErr()) return makeInputError(reqResult.error());

    auto& req = reqResult.value();
    auto valResult = req.validate();
    if (valResult.isErr()) return makeInputError(valResult.error());

    auto result = PluginManager::instance().unregisterPlugin(req.modName, false);
    if (result.isErr()) return makeErrResponse(result.error());

    Config::instance().removeModPath(req.modName);
    Config::instance().save();

    return makeOkResponse();
}

// ==============================================================================
// Device Management
// ==============================================================================

HttpResponse AdminHandlers::handleDevList(const HttpRequest& /*request*/) {
    auto result = DeviceService::instance().enumDevices(false, false);
    if (result.isErr()) return makeErrResponse(result.error());

    return makeOkResponse(deviceInfoListToJson(result.value()));
}

HttpResponse AdminHandlers::handleDevChangeAuth(const HttpRequest& request) {
    auto jsonResult = request.jsonBody();
    if (jsonResult.isErr()) return makeInputError(jsonResult.error());

    auto reqResult = ChangeDeviceAuthRequest::fromJson(jsonResult.value());
    if (reqResult.isErr()) return makeInputError(reqResult.error());

    auto& req = reqResult.value();
    auto valResult = req.validate();
    if (valResult.isErr()) return makeInputError(valResult.error());

    auto result = DeviceService::instance().changeDeviceAuth(req.serialNumber, req.oldPin, req.newPin);
    if (result.isErr()) return makeErrResponse(result.error());

    return makeOkResponse();
}

HttpResponse AdminHandlers::handleDevSetLabel(const HttpRequest& request) {
    auto jsonResult = request.jsonBody();
    if (jsonResult.isErr()) return makeInputError(jsonResult.error());

    auto reqResult = SetDeviceLabelRequest::fromJson(jsonResult.value());
    if (reqResult.isErr()) return makeInputError(reqResult.error());

    auto& req = reqResult.value();
    auto valResult = req.validate();
    if (valResult.isErr()) return makeInputError(valResult.error());

    auto result = DeviceService::instance().setDeviceLabel(req.serialNumber, req.label);
    if (result.isErr()) return makeErrResponse(result.error());

    return makeOkResponse();
}

// ==============================================================================
// Application Management
// ==============================================================================

HttpResponse AdminHandlers::handleAppList(const HttpRequest& request) {
    auto serialNumber = request.queryParams.value("serialNumber");
    if (serialNumber.isEmpty()) {
        return makeInputError(Error(Error::InvalidParam, "serialNumber is required"));
    }

    auto result = AppService::instance().enumApps(serialNumber);
    if (result.isErr()) return makeErrResponse(result.error());

    return makeOkResponse(appInfoListToJson(result.value()));
}

HttpResponse AdminHandlers::handleAppCreate(const HttpRequest& request) {
    auto jsonResult = request.jsonBody();
    if (jsonResult.isErr()) return makeInputError(jsonResult.error());

    auto reqResult = CreateAppRequest::fromJson(jsonResult.value());
    if (reqResult.isErr()) return makeInputError(reqResult.error());

    auto& req = reqResult.value();
    auto valResult = req.validate();
    if (valResult.isErr()) return makeInputError(valResult.error());

    QVariantMap args;
    args["adminPin"] = req.adminPin;
    args["userPin"] = req.userPin;

    auto result = AppService::instance().createApp(req.serialNumber, req.appName, args);
    if (result.isErr()) return makeErrResponse(result.error());

    return makeOkResponse();
}

HttpResponse AdminHandlers::handleAppDelete(const HttpRequest& request) {
    auto jsonResult = request.jsonBody();
    if (jsonResult.isErr()) return makeInputError(jsonResult.error());

    auto reqResult = DeleteAppRequest::fromJson(jsonResult.value());
    if (reqResult.isErr()) return makeInputError(reqResult.error());

    auto& req = reqResult.value();
    auto valResult = req.validate();
    if (valResult.isErr()) return makeInputError(valResult.error());

    auto result = AppService::instance().deleteApp(req.serialNumber, req.appName);
    if (result.isErr()) return makeErrResponse(result.error());

    return makeOkResponse();
}

HttpResponse AdminHandlers::handleAppLogin(const HttpRequest& request) {
    auto jsonResult = request.jsonBody();
    if (jsonResult.isErr()) return makeInputError(jsonResult.error());

    auto reqResult = LoginRequest::fromJson(jsonResult.value());
    if (reqResult.isErr()) return makeInputError(reqResult.error());

    auto& req = reqResult.value();
    auto valResult = req.validate();
    if (valResult.isErr()) return makeInputError(valResult.error());

    auto result = AppService::instance().login(req.serialNumber, req.appName, req.role, req.pin, false);
    if (result.isErr()) return makeErrResponse(result.error());

    return makeOkResponse();
}

HttpResponse AdminHandlers::handleAppLogout(const HttpRequest& request) {
    auto jsonResult = request.jsonBody();
    if (jsonResult.isErr()) return makeInputError(jsonResult.error());

    auto json = jsonResult.value();
    auto serialNumber = json["serialNumber"].toString();
    auto appName = json["appName"].toString();
    if (serialNumber.isEmpty() || appName.isEmpty()) {
        return makeInputError(Error(Error::InvalidParam, "serialNumber and appName are required"));
    }

    auto result = AppService::instance().logout(serialNumber, appName, false);
    if (result.isErr()) return makeErrResponse(result.error());

    return makeOkResponse();
}

HttpResponse AdminHandlers::handleAppUpdatePin(const HttpRequest& request) {
    auto jsonResult = request.jsonBody();
    if (jsonResult.isErr()) return makeInputError(jsonResult.error());

    auto reqResult = UpdateAppPinRequest::fromJson(jsonResult.value());
    if (reqResult.isErr()) return makeInputError(reqResult.error());

    auto& req = reqResult.value();
    auto valResult = req.validate();
    if (valResult.isErr()) return makeInputError(valResult.error());

    auto result = AppService::instance().changePin(
        req.serialNumber, req.appName, req.role, req.oldPin, req.newPin);
    if (result.isErr()) return makeErrResponse(result.error());

    return makeOkResponse();
}

HttpResponse AdminHandlers::handleAppUnblock(const HttpRequest& request) {
    auto jsonResult = request.jsonBody();
    if (jsonResult.isErr()) return makeInputError(jsonResult.error());

    auto reqResult = UnblockAppRequest::fromJson(jsonResult.value());
    if (reqResult.isErr()) return makeInputError(reqResult.error());

    auto& req = reqResult.value();
    auto valResult = req.validate();
    if (valResult.isErr()) return makeInputError(valResult.error());

    QVariantMap args;
    auto result = AppService::instance().unlockPin(
        req.serialNumber, req.appName, req.adminPin, "", args);
    if (result.isErr()) return makeErrResponse(result.error());

    return makeOkResponse();
}

// ==============================================================================
// Container Management
// ==============================================================================

HttpResponse AdminHandlers::handleContainerList(const HttpRequest& request) {
    auto serialNumber = request.queryParams.value("serialNumber");
    auto appName = request.queryParams.value("appName");
    if (serialNumber.isEmpty() || appName.isEmpty()) {
        return makeInputError(Error(Error::InvalidParam, "serialNumber and appName are required"));
    }

    auto result = ContainerService::instance().enumContainers(serialNumber, appName);
    if (result.isErr()) return makeErrResponse(result.error());

    return makeOkResponse(containerInfoListToJson(result.value()));
}

HttpResponse AdminHandlers::handleContainerCreate(const HttpRequest& request) {
    auto jsonResult = request.jsonBody();
    if (jsonResult.isErr()) return makeInputError(jsonResult.error());

    auto reqResult = CreateContainerRequest::fromJson(jsonResult.value());
    if (reqResult.isErr()) return makeInputError(reqResult.error());

    auto& req = reqResult.value();
    auto valResult = req.validate();
    if (valResult.isErr()) return makeInputError(valResult.error());

    auto result = ContainerService::instance().createContainer(
        req.serialNumber, req.appName, req.containerName);
    if (result.isErr()) return makeErrResponse(result.error());

    return makeOkResponse();
}

HttpResponse AdminHandlers::handleContainerDelete(const HttpRequest& request) {
    auto jsonResult = request.jsonBody();
    if (jsonResult.isErr()) return makeInputError(jsonResult.error());

    auto reqResult = DeleteContainerRequest::fromJson(jsonResult.value());
    if (reqResult.isErr()) return makeInputError(reqResult.error());

    auto& req = reqResult.value();
    auto valResult = req.validate();
    if (valResult.isErr()) return makeInputError(valResult.error());

    auto result = ContainerService::instance().deleteContainer(
        req.serialNumber, req.appName, req.containerName);
    if (result.isErr()) return makeErrResponse(result.error());

    return makeOkResponse();
}

HttpResponse AdminHandlers::handleContainerGenCsr(const HttpRequest& request) {
    auto jsonResult = request.jsonBody();
    if (jsonResult.isErr()) return makeInputError(jsonResult.error());

    auto reqResult = CsrRequest::fromJson(jsonResult.value());
    if (reqResult.isErr()) return makeInputError(reqResult.error());

    auto& req = reqResult.value();
    auto valResult = req.validate();
    if (valResult.isErr()) return makeInputError(valResult.error());

    auto result = CertService::instance().generateKeyPair(
        req.serialNumber, req.appName, req.containerName, req.keyPairType);
    if (result.isErr()) return makeErrResponse(result.error());

    QJsonObject data;
    data["csr"] = QString::fromLatin1(result.value().toBase64());
    return makeOkResponse(data);
}

HttpResponse AdminHandlers::handleContainerImportCert(const HttpRequest& request) {
    auto jsonResult = request.jsonBody();
    if (jsonResult.isErr()) return makeInputError(jsonResult.error());

    auto reqResult = ImportCertRequest::fromJson(jsonResult.value());
    if (reqResult.isErr()) return makeInputError(reqResult.error());

    auto& req = reqResult.value();
    auto valResult = req.validate();
    if (valResult.isErr()) return makeInputError(valResult.error());

    auto result = CertService::instance().importCert(
        req.serialNumber, req.appName, req.containerName,
        req.cert.toUtf8(), true);
    if (result.isErr()) return makeErrResponse(result.error());

    return makeOkResponse();
}

HttpResponse AdminHandlers::handleContainerExportCert(const HttpRequest& request) {
    auto reqResult = ExportCertRequest::fromQuery(request.queryParams);
    if (reqResult.isErr()) return makeInputError(reqResult.error());

    auto& req = reqResult.value();
    auto valResult = req.validate();
    if (valResult.isErr()) return makeInputError(valResult.error());

    auto result = CertService::instance().exportCert(
        req.serialNumber, req.appName, req.containerName, true);
    if (result.isErr()) return makeErrResponse(result.error());

    QJsonObject data;
    data["cert"] = QString::fromUtf8(result.value());
    return makeOkResponse(data);
}

HttpResponse AdminHandlers::handleContainerVerify(const HttpRequest& request) {
    auto jsonResult = request.jsonBody();
    if (jsonResult.isErr()) return makeInputError(jsonResult.error());

    auto json = jsonResult.value();
    auto serialNumber = json["serialNumber"].toString();
    auto appName = json["appName"].toString();
    auto containerName = json["containerName"].toString();
    if (serialNumber.isEmpty() || appName.isEmpty() || containerName.isEmpty()) {
        return makeInputError(
            Error(Error::InvalidParam, "serialNumber, appName and containerName are required"));
    }

    auto result = CertService::instance().getCertInfo(serialNumber, appName, containerName, true);
    if (result.isErr()) return makeErrResponse(result.error());

    return makeOkResponse(certInfoToJson(result.value()));
}

// ==============================================================================
// File Management
// ==============================================================================

HttpResponse AdminHandlers::handleFileList(const HttpRequest& request) {
    auto serialNumber = request.queryParams.value("serialNumber");
    auto appName = request.queryParams.value("appName");
    if (serialNumber.isEmpty() || appName.isEmpty()) {
        return makeInputError(Error(Error::InvalidParam, "serialNumber and appName are required"));
    }

    auto result = FileService::instance().enumFiles(serialNumber, appName);
    if (result.isErr()) return makeErrResponse(result.error());

    QJsonArray arr;
    for (const auto& name : result.value()) {
        arr.append(name);
    }
    return makeOkResponse(arr);
}

HttpResponse AdminHandlers::handleFileCreate(const HttpRequest& request) {
    auto jsonResult = request.jsonBody();
    if (jsonResult.isErr()) return makeInputError(jsonResult.error());

    auto reqResult = CreateFileRequest::fromJson(jsonResult.value());
    if (reqResult.isErr()) return makeInputError(reqResult.error());

    auto& req = reqResult.value();
    auto valResult = req.validate();
    if (valResult.isErr()) return makeInputError(valResult.error());

    QByteArray data(req.size, '\0');
    auto result = FileService::instance().writeFile(
        req.serialNumber, req.appName, req.fileName, data);
    if (result.isErr()) return makeErrResponse(result.error());

    return makeOkResponse();
}

HttpResponse AdminHandlers::handleFileRead(const HttpRequest& request) {
    auto reqResult = ReadFileRequest::fromQuery(request.queryParams);
    if (reqResult.isErr()) return makeInputError(reqResult.error());

    auto& req = reqResult.value();
    auto valResult = req.validate();
    if (valResult.isErr()) return makeInputError(valResult.error());

    auto result = FileService::instance().readFile(req.serialNumber, req.appName, req.fileName);
    if (result.isErr()) return makeErrResponse(result.error());

    QJsonObject data;
    data["content"] = QString::fromLatin1(result.value().toBase64());
    return makeOkResponse(data);
}

HttpResponse AdminHandlers::handleFileDelete(const HttpRequest& request) {
    auto jsonResult = request.jsonBody();
    if (jsonResult.isErr()) return makeInputError(jsonResult.error());

    auto reqResult = DeleteFileRequest::fromJson(jsonResult.value());
    if (reqResult.isErr()) return makeInputError(reqResult.error());

    auto& req = reqResult.value();
    auto valResult = req.validate();
    if (valResult.isErr()) return makeInputError(valResult.error());

    auto result = FileService::instance().deleteFile(
        req.serialNumber, req.appName, req.fileName);
    if (result.isErr()) return makeErrResponse(result.error());

    return makeOkResponse();
}

// ==============================================================================
// Settings Management
// ==============================================================================

HttpResponse AdminHandlers::handleSettingsGetDefaults(const HttpRequest& /*request*/) {
    auto& config = Config::instance();
    QJsonObject data;
    data["appName"] = config.defaultAppName();
    data["containerName"] = config.defaultContainerName();
    data["commonName"] = config.defaultCommonName();
    data["organization"] = config.defaultOrganization();
    data["unit"] = config.defaultUnit();
    data["role"] = config.defaultRole();
    return makeOkResponse(data);
}

HttpResponse AdminHandlers::handleSettingsSetDefaults(const HttpRequest& request) {
    auto jsonResult = request.jsonBody();
    if (jsonResult.isErr()) return makeInputError(jsonResult.error());

    auto reqResult = SetDefaultsRequest::fromJson(jsonResult.value());
    if (reqResult.isErr()) return makeInputError(reqResult.error());

    auto& req = reqResult.value();
    auto valResult = req.validate();
    if (valResult.isErr()) return makeInputError(valResult.error());

    auto& config = Config::instance();
    if (!req.appName.isEmpty()) config.setDefault("appName", req.appName);
    if (!req.containerName.isEmpty()) config.setDefault("containerName", req.containerName);
    if (!req.commonName.isEmpty()) config.setDefault("commonName", req.commonName);
    if (!req.organization.isEmpty()) config.setDefault("organization", req.organization);
    if (!req.unit.isEmpty()) config.setDefault("unit", req.unit);
    if (!req.role.isEmpty()) config.setDefault("role", req.role);
    config.save();

    return makeOkResponse();
}

}  // namespace api
}  // namespace wekey
