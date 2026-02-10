/**
 * @file ApiRouter.cpp
 * @brief API 路由器实现 (M4.3.3I)
 */

#include "ApiRouter.h"

#include <QJsonDocument>
#include <QJsonObject>

#include "handlers/AdminHandlers.h"
#include "handlers/BusinessHandlers.h"
#include "handlers/PublicHandlers.h"

namespace wekey {
namespace api {

namespace {

HttpResponse makeErrorResponse(int statusCode, const QString& statusText, const QString& message) {
    HttpResponse resp;
    resp.statusCode = statusCode;
    resp.statusText = statusText;
    resp.headers["Content-Type"] = "application/json; charset=utf-8";

    QJsonObject body;
    body["code"] = statusCode;
    body["message"] = message;
    body["data"] = QJsonValue::Null;

    QJsonDocument doc(body);
    resp.body = QString::fromUtf8(doc.toJson(QJsonDocument::Compact));
    return resp;
}

}  // namespace

void ApiRouter::setupRoutes(PublicHandlers* publicHandlers) {
    // Public
    addRoute(HttpMethod::GET, "/health", PublicHandlers::handleHealth);
    addRoute(HttpMethod::GET, "/exit",
             [publicHandlers](const HttpRequest& req) { return publicHandlers->handleExit(req); });

    // Business
    addRoute(HttpMethod::GET, "/api/v1/enum-dev", BusinessHandlers::handleEnumDev);
    addRoute(HttpMethod::POST, "/api/v1/login", BusinessHandlers::handleLogin);
    addRoute(HttpMethod::POST, "/api/v1/csr", BusinessHandlers::handleGenCsr);
    addRoute(HttpMethod::POST, "/api/v1/import-cert", BusinessHandlers::handleImportCert);
    addRoute(HttpMethod::GET, "/api/v1/export-cert", BusinessHandlers::handleExportCert);
    addRoute(HttpMethod::POST, "/api/v1/sign", BusinessHandlers::handleSign);
    addRoute(HttpMethod::POST, "/api/v1/verify", BusinessHandlers::handleVerify);
    addRoute(HttpMethod::POST, "/api/v1/random", BusinessHandlers::handleRandom);

    // Admin - Module
    addRoute(HttpMethod::GET, "/admin/mod/list", AdminHandlers::handleModList);
    addRoute(HttpMethod::POST, "/admin/mod/create", AdminHandlers::handleModCreate);
    addRoute(HttpMethod::POST, "/admin/mod/active", AdminHandlers::handleModActive);
    addRoute(HttpMethod::DELETE, "/admin/mod/delete", AdminHandlers::handleModDelete);

    // Admin - Device
    addRoute(HttpMethod::GET, "/admin/dev/list", AdminHandlers::handleDevList);
    addRoute(HttpMethod::POST, "/admin/dev/change-auth", AdminHandlers::handleDevChangeAuth);
    addRoute(HttpMethod::POST, "/admin/dev/set-label", AdminHandlers::handleDevSetLabel);

    // Admin - Application
    addRoute(HttpMethod::GET, "/admin/app/list", AdminHandlers::handleAppList);
    addRoute(HttpMethod::POST, "/admin/app/create", AdminHandlers::handleAppCreate);
    addRoute(HttpMethod::DELETE, "/admin/app/delete", AdminHandlers::handleAppDelete);
    addRoute(HttpMethod::POST, "/admin/app/login", AdminHandlers::handleAppLogin);
    addRoute(HttpMethod::POST, "/admin/app/logout", AdminHandlers::handleAppLogout);
    addRoute(HttpMethod::POST, "/admin/app/update-pin", AdminHandlers::handleAppUpdatePin);
    addRoute(HttpMethod::POST, "/admin/app/unblock", AdminHandlers::handleAppUnblock);

    // Admin - Container
    addRoute(HttpMethod::GET, "/admin/container/list", AdminHandlers::handleContainerList);
    addRoute(HttpMethod::POST, "/admin/container/create", AdminHandlers::handleContainerCreate);
    addRoute(HttpMethod::DELETE, "/admin/container/delete", AdminHandlers::handleContainerDelete);
    addRoute(HttpMethod::POST, "/admin/container/gen-csr", AdminHandlers::handleContainerGenCsr);
    addRoute(HttpMethod::POST, "/admin/container/import-cert",
             AdminHandlers::handleContainerImportCert);
    addRoute(HttpMethod::GET, "/admin/container/export-cert",
             AdminHandlers::handleContainerExportCert);
    addRoute(HttpMethod::POST, "/admin/container/verify", AdminHandlers::handleContainerVerify);

    // Admin - File
    addRoute(HttpMethod::GET, "/admin/file/list", AdminHandlers::handleFileList);
    addRoute(HttpMethod::POST, "/admin/file/create", AdminHandlers::handleFileCreate);
    addRoute(HttpMethod::GET, "/admin/file/read", AdminHandlers::handleFileRead);
    addRoute(HttpMethod::DELETE, "/admin/file/delete", AdminHandlers::handleFileDelete);

    // Admin - Settings
    addRoute(HttpMethod::GET, "/admin/settings/defaults", AdminHandlers::handleSettingsGetDefaults);
    addRoute(HttpMethod::POST, "/admin/settings/defaults",
             AdminHandlers::handleSettingsSetDefaults);
}

void ApiRouter::addRoute(HttpMethod method, const QString& path, RouteHandler handler) {
    routes_[makeKey(method, path)] = std::move(handler);
    knownPaths_[path] = true;
}

HttpResponse ApiRouter::handleRequest(const HttpRequest& request) {
    auto key = makeKey(request.method, request.path);
    auto it = routes_.find(key);

    if (it != routes_.end()) {
        return it.value()(request);
    }

    if (knownPaths_.contains(request.path)) {
        return makeErrorResponse(405, "Method Not Allowed", "method not allowed");
    }

    return makeErrorResponse(404, "Not Found", "not found");
}

QString ApiRouter::makeKey(HttpMethod method, const QString& path) {
    return httpMethodToString(method) + " " + path;
}

}  // namespace api
}  // namespace wekey
