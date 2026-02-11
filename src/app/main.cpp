/**
 * @file main.cpp
 * @brief 应用程序入口点
 */

#include <QMessageBox>

#include <ElaApplication.h>

#include "api/ApiRouter.h"
#include "api/HttpServer.h"
#include "api/handlers/PublicHandlers.h"
#include "app/Application.h"
#include "config/Config.h"
#include "gui/MainWindow.h"
#include "log/Logger.h"

using namespace wekey;

int main(int argc, char* argv[]) {
    Application app(argc, argv);

    // 初始化 ElaWidgetTools 主题引擎
    eApp->init();

    if (!app.initialize()) {
        QMessageBox::critical(nullptr, "错误", "应用程序初始化失败");
        return 1;
    }

    if (!app.isPrimaryInstance()) {
        QMessageBox::warning(nullptr, "提示", "程序已在运行中");
        return 0;
    }

    LOG_INFO("wekey-skf 启动");

    // 启动 HTTP API 服务器
    auto* publicHandlers = new api::PublicHandlers(&app);
    auto* router = new api::ApiRouter;
    router->setupRoutes(publicHandlers);

    auto* httpServer = new api::HttpServer(&app);
    httpServer->setRouter(router);

    QString portStr = Config::instance().listenPort();
    portStr.remove(':');
    int port = portStr.toInt();
    if (port == 0) port = 9001;

    auto result = httpServer->start(port);
    if (result.isOk()) {
        LOG_INFO(QString("HTTP API 已启动: :%1").arg(port));
    } else {
        LOG_ERROR(QString("HTTP API 启动失败: %1").arg(result.error().message()));
    }

    QObject::connect(publicHandlers, &api::PublicHandlers::exitRequested, &app, &QApplication::quit);

    // 创建并显示主窗口
    MainWindow mainWindow;
    mainWindow.show();

    int exitCode = app.exec();

    httpServer->stop();
    app.shutdown();
    return exitCode;
}
