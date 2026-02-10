/**
 * @file Response.cpp
 * @brief API 响应 DTO 实现 (M4.1.3I)
 */

#include "Response.h"

namespace wekey {
namespace api {

// ==============================================================================
// DeviceInfo 转换
// ==============================================================================

QJsonObject deviceInfoToJson(const DeviceInfo& info) {
    QJsonObject obj;
    obj["deviceName"] = info.deviceName;
    obj["serialNumber"] = info.serialNumber;
    obj["manufacturer"] = info.manufacturer;
    obj["label"] = info.label;
    obj["hwVersion"] = info.hardwareVersion;
    obj["firmwareVersion"] = info.firmwareVersion;
    obj["isLogin"] = info.isLoggedIn;
    return obj;
}

QJsonArray deviceInfoListToJson(const QList<DeviceInfo>& devices) {
    QJsonArray arr;
    for (const auto& device : devices) {
        arr.append(deviceInfoToJson(device));
    }
    return arr;
}

// ==============================================================================
// AppInfo 转换
// ==============================================================================

QJsonObject appInfoToJson(const AppInfo& info) {
    QJsonObject obj;
    obj["appName"] = info.appName;
    obj["isLogin"] = info.isLoggedIn;
    return obj;
}

QJsonArray appInfoListToJson(const QList<AppInfo>& apps) {
    QJsonArray arr;
    for (const auto& app : apps) {
        arr.append(appInfoToJson(app));
    }
    return arr;
}

// ==============================================================================
// ContainerInfo 转换
// ==============================================================================

QJsonObject containerInfoToJson(const ContainerInfo& info) {
    QJsonObject obj;
    obj["containerName"] = info.containerName;
    obj["keyGenerated"] = info.keyGenerated;
    obj["keyType"] = static_cast<int>(info.keyType);
    obj["certImported"] = info.certImported;
    return obj;
}

QJsonArray containerInfoListToJson(const QList<ContainerInfo>& containers) {
    QJsonArray arr;
    for (const auto& container : containers) {
        arr.append(containerInfoToJson(container));
    }
    return arr;
}

// ==============================================================================
// CertInfo 转换
// ==============================================================================

QJsonObject certInfoToJson(const CertInfo& info) {
    QJsonObject obj;
    obj["subject"] = info.subject;
    obj["issuer"] = info.issuer;
    obj["serialNumber"] = info.serialNumber;
    obj["notBefore"] = info.notBefore.toString(Qt::ISODate);
    obj["notAfter"] = info.notAfter.toString(Qt::ISODate);
    obj["algorithm"] = info.algorithm;
    obj["isSignCert"] = info.isSignCert;

    // rawData 转换为 base64 字符串
    if (!info.rawData.isEmpty()) {
        obj["rawData"] = QString::fromLatin1(info.rawData.toBase64());
    } else {
        obj["rawData"] = QString();
    }

    return obj;
}

QJsonArray certInfoListToJson(const QList<CertInfo>& certs) {
    QJsonArray arr;
    for (const auto& cert : certs) {
        arr.append(certInfoToJson(cert));
    }
    return arr;
}

}  // namespace api
}  // namespace wekey
