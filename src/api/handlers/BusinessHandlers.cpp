/**
 * @file BusinessHandlers.cpp
 * @brief 业务接口处理器实现 (M4.5)
 */

#include "BusinessHandlers.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>

#include "api/dto/Request.h"
#include "api/dto/Response.h"
#include "config/Config.h"
#include "core/application/AppService.h"
#include "core/crypto/CertService.h"
#include "core/device/DeviceService.h"
#include "core/file/FileService.h"

namespace wekey {
namespace api {

HttpResponse BusinessHandlers::handleEnumDev(const HttpRequest& /*request*/) {
    auto result = DeviceService::instance().enumDevices(false, false);
    HttpResponse resp;
    if (result.isErr()) {
        QJsonObject body;
        body["code"] = static_cast<int>(result.error().code());
        body["message"] = result.error().friendlyMessage();
        body["data"] = QJsonValue::Null;
        resp.setSuccess();  // keep 200 status
        resp.body = QString::fromUtf8(QJsonDocument(body).toJson(QJsonDocument::Compact));
        return resp;
    }
    QJsonObject body;
    body["code"] = 0;
    body["message"] = "success";
    body["data"] = deviceInfoListToJson(result.value());
    resp.setSuccess();
    resp.body = QString::fromUtf8(QJsonDocument(body).toJson(QJsonDocument::Compact));
    return resp;
}

HttpResponse BusinessHandlers::handleLogin(const HttpRequest& request) {
    auto jsonResult = request.jsonBody();
    if (jsonResult.isErr()) {
        HttpResponse resp;
        resp.setError(jsonResult.error());
        return resp;
    }

    auto reqResult = LoginRequest::fromJson(jsonResult.value());
    if (reqResult.isErr()) {
        HttpResponse resp;
        resp.setError(reqResult.error());
        return resp;
    }

    auto& req = reqResult.value();

    // 填充默认值
    if (req.appName.isEmpty()) {
        req.appName = Config::instance().defaultAppName();
    }
    if (req.role.isEmpty()) {
        req.role = Config::instance().defaultRole();
    }

    auto valResult = req.validate();
    if (valResult.isErr()) {
        HttpResponse resp;
        resp.setError(valResult.error());
        return resp;
    }

    auto result = AppService::instance().login(req.serialNumber, req.appName, req.role, req.pin, false);

    HttpResponse resp;
    QJsonObject body;
    if (result.isErr()) {
        body["code"] = static_cast<int>(result.error().code());
        body["message"] = result.error().friendlyMessage();
        body["data"] = QJsonValue::Null;
    } else {
        body["code"] = 0;
        body["message"] = "success";
        body["data"] = QJsonValue::Null;
    }
    resp.setSuccess();
    resp.body = QString::fromUtf8(QJsonDocument(body).toJson(QJsonDocument::Compact));
    return resp;
}

HttpResponse BusinessHandlers::handleLogout(const HttpRequest& request) {
    auto jsonResult = request.jsonBody();
    if (jsonResult.isErr()) {
        HttpResponse resp;
        resp.setError(jsonResult.error());
        return resp;
    }

    auto reqResult = LogoutRequest::fromJson(jsonResult.value());
    if (reqResult.isErr()) {
        HttpResponse resp;
        resp.setError(reqResult.error());
        return resp;
    }

    auto& req = reqResult.value();

    // 填充默认值
    if (req.appName.isEmpty()) {
        req.appName = Config::instance().defaultAppName();
    }

    auto valResult = req.validate();
    if (valResult.isErr()) {
        HttpResponse resp;
        resp.setError(valResult.error());
        return resp;
    }

    auto result = AppService::instance().logout(req.serialNumber, req.appName, false);

    HttpResponse resp;
    QJsonObject body;
    if (result.isErr()) {
        body["code"] = static_cast<int>(result.error().code());
        body["message"] = result.error().friendlyMessage();
        body["data"] = QJsonValue::Null;
    } else {
        body["code"] = 0;
        body["message"] = "success";
        body["data"] = QJsonValue::Null;
    }
    resp.setSuccess();
    resp.body = QString::fromUtf8(QJsonDocument(body).toJson(QJsonDocument::Compact));
    return resp;
}

HttpResponse BusinessHandlers::handleGenCsr(const HttpRequest& request) {
    auto jsonResult = request.jsonBody();
    if (jsonResult.isErr()) {
        HttpResponse resp;
        resp.setError(jsonResult.error());
        return resp;
    }

    auto reqResult = CsrRequest::fromJson(jsonResult.value());
    if (reqResult.isErr()) {
        HttpResponse resp;
        resp.setError(reqResult.error());
        return resp;
    }

    auto& req = reqResult.value();

    // 填充默认值
    if (req.appName.isEmpty()) {
        req.appName = Config::instance().defaultAppName();
    }
    if (req.containerName.isEmpty()) {
        req.containerName = Config::instance().defaultContainerName();
    }

    auto valResult = req.validate();
    if (valResult.isErr()) {
        HttpResponse resp;
        resp.setError(valResult.error());
        return resp;
    }

    auto result = CertService::instance().generateKeyPair(
        req.serialNumber, req.appName, req.containerName, req.keyPairType);

    HttpResponse resp;
    QJsonObject body;
    if (result.isErr()) {
        body["code"] = static_cast<int>(result.error().code());
        body["message"] = result.error().friendlyMessage();
        body["data"] = QJsonValue::Null;
    } else {
        body["code"] = 0;
        body["message"] = "success";
        QJsonObject data;
        data["csr"] = QString::fromLatin1(result.value().toBase64());
        body["data"] = data;
    }
    resp.setSuccess();
    resp.body = QString::fromUtf8(QJsonDocument(body).toJson(QJsonDocument::Compact));
    return resp;
}

HttpResponse BusinessHandlers::handleImportCert(const HttpRequest& request) {
    auto jsonResult = request.jsonBody();
    if (jsonResult.isErr()) {
        HttpResponse resp;
        resp.setError(jsonResult.error());
        return resp;
    }

    auto reqResult = ImportCertRequest::fromJson(jsonResult.value());
    if (reqResult.isErr()) {
        HttpResponse resp;
        resp.setError(reqResult.error());
        return resp;
    }

    auto& req = reqResult.value();

    // 填充默认值
    if (req.appName.isEmpty()) {
        req.appName = Config::instance().defaultAppName();
    }
    if (req.containerName.isEmpty()) {
        req.containerName = Config::instance().defaultContainerName();
    }

    auto valResult = req.validate();
    if (valResult.isErr()) {
        HttpResponse resp;
        resp.setError(valResult.error());
        return resp;
    }

    auto result = CertService::instance().importCert(
        req.serialNumber, req.appName, req.containerName,
        req.cert.toUtf8(), true);

    HttpResponse resp;
    QJsonObject body;
    if (result.isErr()) {
        body["code"] = static_cast<int>(result.error().code());
        body["message"] = result.error().friendlyMessage();
        body["data"] = QJsonValue::Null;
    } else {
        body["code"] = 0;
        body["message"] = "success";
        body["data"] = QJsonValue::Null;
    }
    resp.setSuccess();
    resp.body = QString::fromUtf8(QJsonDocument(body).toJson(QJsonDocument::Compact));
    return resp;
}

HttpResponse BusinessHandlers::handleExportCert(const HttpRequest& request) {
    auto reqResult = ExportCertRequest::fromQuery(request.queryParams);
    if (reqResult.isErr()) {
        HttpResponse resp;
        resp.setError(reqResult.error());
        return resp;
    }

    auto& req = reqResult.value();

    // 填充默认值
    if (req.appName.isEmpty()) {
        req.appName = Config::instance().defaultAppName();
    }
    if (req.containerName.isEmpty()) {
        req.containerName = Config::instance().defaultContainerName();
    }

    auto valResult = req.validate();
    if (valResult.isErr()) {
        HttpResponse resp;
        resp.setError(valResult.error());
        return resp;
    }

    // 获取签名证书 (certType=0) 和加密证书 (certType=1)
    auto signCertResult = CertService::instance().getCertInfo(
        req.serialNumber, req.appName, req.containerName, true);  // 签名证书
    auto encCertResult = CertService::instance().getCertInfo(
        req.serialNumber, req.appName, req.containerName, false); // 加密证书

    HttpResponse resp;
    QJsonObject body;
    
    // 转换证书信息为 JSON 对象的 lambda
    auto certToJson = [](const CertInfo& certInfo) -> QJsonObject {
        QJsonObject certObj;
        certObj["subjectDn"] = certInfo.subjectDn;
        certObj["commonName"] = certInfo.commonName;
        certObj["issuerDn"] = certInfo.issuerDn;
        certObj["certType"] = certInfo.certType;
        certObj["pubKeyHash"] = certInfo.pubKeyHash;
        certObj["cert"] = certInfo.cert;
        certObj["serialNumber"] = certInfo.serialNumber;
        
        QJsonArray validity;
        validity.append(certInfo.notBefore.toString("yyyy-MM-dd HH:mm:ss"));
        validity.append(certInfo.notAfter.toString("yyyy-MM-dd HH:mm:ss"));
        certObj["validity"] = validity;
        
        return certObj;
    };
    
    // 构建证书数组
    QJsonArray dataArray;
    
    // 添加加密证书 (certType=0 在前)
    if (encCertResult.isOk()) {
        dataArray.append(certToJson(encCertResult.value()));
    }
    
    // 添加签名证书 (certType=1 在后)
    if (signCertResult.isOk()) {
        dataArray.append(certToJson(signCertResult.value()));
    }
    
    if (dataArray.isEmpty()) {
        // 两个证书都获取失败，返回签名证书的错误
        auto& err = signCertResult.isErr() ? signCertResult.error() : encCertResult.error();
        body["code"] = static_cast<int>(err.code());
        body["message"] = err.friendlyMessage();
        body["data"] = QJsonValue::Null;
    } else {
        body["code"] = 0;
        body["message"] = "success";
        body["data"] = dataArray;
    }
    resp.setSuccess();
    resp.body = QString::fromUtf8(QJsonDocument(body).toJson(QJsonDocument::Compact));
    return resp;
}

HttpResponse BusinessHandlers::handleSign(const HttpRequest& request) {
    auto jsonResult = request.jsonBody();
    if (jsonResult.isErr()) {
        HttpResponse resp;
        resp.setError(jsonResult.error());
        return resp;
    }

    auto reqResult = SignRequest::fromJson(jsonResult.value());
    if (reqResult.isErr()) {
        HttpResponse resp;
        resp.setError(reqResult.error());
        return resp;
    }

    auto& req = reqResult.value();

    // 填充默认值
    if (req.appName.isEmpty()) {
        req.appName = Config::instance().defaultAppName();
    }
    if (req.containerName.isEmpty()) {
        req.containerName = Config::instance().defaultContainerName();
    }

    auto valResult = req.validate();
    if (valResult.isErr()) {
        HttpResponse resp;
        resp.setError(valResult.error());
        return resp;
    }

    auto data = req.data.toUtf8();
    auto result = CertService::instance().sign(
        req.serialNumber, req.appName, req.containerName, data, "SM3");

    HttpResponse resp;
    QJsonObject body;
    if (result.isErr()) {
        body["code"] = static_cast<int>(result.error().code());
        body["message"] = result.error().friendlyMessage();
        body["data"] = QJsonValue::Null;
    } else {
        body["code"] = 0;
        body["message"] = "success";
        body["data"] = QString::fromLatin1(result.value().toBase64());
    }
    resp.setSuccess();
    resp.body = QString::fromUtf8(QJsonDocument(body).toJson(QJsonDocument::Compact));
    return resp;
}


HttpResponse BusinessHandlers::handleRandom(const HttpRequest& request) {
    auto jsonResult = request.jsonBody();
    if (jsonResult.isErr()) {
        HttpResponse resp;
        resp.setError(jsonResult.error());
        return resp;
    }

    auto reqResult = RandomRequest::fromJson(jsonResult.value());
    if (reqResult.isErr()) {
        HttpResponse resp;
        resp.setError(reqResult.error());
        return resp;
    }

    auto& req = reqResult.value();
    auto valResult = req.validate();
    if (valResult.isErr()) {
        HttpResponse resp;
        resp.setError(valResult.error());
        return resp;
    }

    // count <= 0 时使用默认值
    int count = req.count;
    if (count <= 0) {
        count = Config::instance().defaultRandomLength();
    }

    auto result = FileService::instance().generateRandom(req.serialNumber, count);

    HttpResponse resp;
    QJsonObject body;
    if (result.isErr()) {
        body["code"] = static_cast<int>(result.error().code());
        body["message"] = result.error().friendlyMessage();
        body["data"] = QJsonValue::Null;
    } else {
        body["code"] = 0;
        body["message"] = "success";
        QJsonObject data;
        data["randomNum"] = QString::fromLatin1(result.value().toHex());
        body["data"] = data;
    }
    resp.setSuccess();
    resp.body = QString::fromUtf8(QJsonDocument(body).toJson(QJsonDocument::Compact));
    return resp;
}

}  // namespace api
}  // namespace wekey
