/**
 * @file AdminHandlers.h
 * @brief 管理接口处理器 (M4.6)
 *
 * 处理 /admin/ 管理端点，委托给核心服务层和插件管理器
 */

#pragma once

#include "api/dto/HttpTypes.h"

namespace wekey {
namespace api {

class AdminHandlers {
public:
    // Module management
    static HttpResponse handleModList(const HttpRequest& request);
    static HttpResponse handleModCreate(const HttpRequest& request);
    static HttpResponse handleModActive(const HttpRequest& request);
    static HttpResponse handleModDelete(const HttpRequest& request);

    // Device management
    static HttpResponse handleDevList(const HttpRequest& request);
    static HttpResponse handleDevChangeAuth(const HttpRequest& request);
    static HttpResponse handleDevSetLabel(const HttpRequest& request);

    // Application management
    static HttpResponse handleAppList(const HttpRequest& request);
    static HttpResponse handleAppCreate(const HttpRequest& request);
    static HttpResponse handleAppDelete(const HttpRequest& request);
    static HttpResponse handleAppLogin(const HttpRequest& request);
    static HttpResponse handleAppLogout(const HttpRequest& request);
    static HttpResponse handleAppUpdatePin(const HttpRequest& request);
    static HttpResponse handleAppUnblock(const HttpRequest& request);

    // Container management
    static HttpResponse handleContainerList(const HttpRequest& request);
    static HttpResponse handleContainerCreate(const HttpRequest& request);
    static HttpResponse handleContainerDelete(const HttpRequest& request);
    static HttpResponse handleContainerGenCsr(const HttpRequest& request);
    static HttpResponse handleContainerImportCert(const HttpRequest& request);
    static HttpResponse handleContainerExportCert(const HttpRequest& request);
    static HttpResponse handleContainerVerify(const HttpRequest& request);

    // File management
    static HttpResponse handleFileList(const HttpRequest& request);
    static HttpResponse handleFileCreate(const HttpRequest& request);
    static HttpResponse handleFileRead(const HttpRequest& request);
    static HttpResponse handleFileDelete(const HttpRequest& request);

    // Settings management
    static HttpResponse handleSettingsGetDefaults(const HttpRequest& request);
    static HttpResponse handleSettingsSetDefaults(const HttpRequest& request);
};

}  // namespace api
}  // namespace wekey
