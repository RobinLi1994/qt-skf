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
    auto valResult = req.validate();
    if (valResult.isErr()) {
        HttpResponse resp;
        resp.setError(valResult.error());
        return resp;
    }

    auto result = CertService::instance().exportCert(
        req.serialNumber, req.appName, req.containerName, true);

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
        data["cert"] = QString::fromUtf8(result.value());
        body["data"] = data;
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
    auto valResult = req.validate();
    if (valResult.isErr()) {
        HttpResponse resp;
        resp.setError(valResult.error());
        return resp;
    }

    auto data = QByteArray::fromBase64(req.data.toLatin1());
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
        QJsonObject respData;
        respData["signature"] = QString::fromLatin1(result.value().toHex());
        body["data"] = respData;
    }
    resp.setSuccess();
    resp.body = QString::fromUtf8(QJsonDocument(body).toJson(QJsonDocument::Compact));
    return resp;
}

HttpResponse BusinessHandlers::handleVerify(const HttpRequest& request) {
    auto jsonResult = request.jsonBody();
    if (jsonResult.isErr()) {
        HttpResponse resp;
        resp.setError(jsonResult.error());
        return resp;
    }

    auto reqResult = VerifyRequest::fromJson(jsonResult.value());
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

    auto data = QByteArray::fromBase64(req.data.toLatin1());
    auto sig = QByteArray::fromHex(req.signature.toLatin1());
    auto result = CertService::instance().verify(
        req.serialNumber, req.appName, req.containerName, data, sig, "SM3");

    HttpResponse resp;
    QJsonObject body;
    if (result.isErr()) {
        body["code"] = static_cast<int>(result.error().code());
        body["message"] = result.error().friendlyMessage();
        body["data"] = QJsonValue::Null;
    } else {
        body["code"] = 0;
        body["message"] = "success";
        QJsonObject respData;
        respData["valid"] = result.value();
        body["data"] = respData;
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

    auto result = FileService::instance().generateRandom(req.serialNumber, req.length);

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
        data["random"] = QString::fromLatin1(result.value().toHex());
        body["data"] = data;
    }
    resp.setSuccess();
    resp.body = QString::fromUtf8(QJsonDocument(body).toJson(QJsonDocument::Compact));
    return resp;
}

}  // namespace api
}  // namespace wekey
