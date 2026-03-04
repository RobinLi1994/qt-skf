/**
 * @file HttpServer.cpp
 * @brief HTTP 服务器实现 (M4.2.3I)
 */

#include "HttpServer.h"

#include <QFuture>
#include <QHttpHeaders>
#include <QHttpServerRequest>
#include <QHttpServerResponse>
#include <QHttpServerResponder>
#include <QTcpServer>
#include <QUrlQuery>
#include <QtConcurrent>

#include "dto/HttpTypes.h"
#include "log/Logger.h"

namespace wekey {
namespace api {

HttpServer::HttpServer(QObject* parent)
    : QObject(parent), server_(new QHttpServer(this)) {}

HttpServer::~HttpServer() {
    if (running_) {
        stop();
    }
}

Result<void> HttpServer::start(int port) {
    if (running_) {
        return Result<void>::err(
            Error(Error::Fail, "服务器已在运行", "HttpServer::start"));
    }

    tcpServer_ = new QTcpServer(this);
    tcpServer_->setMaxPendingConnections(512);

    // 确保端口独占绑定，防止其他程序复用端口
    // 注意：在 macOS 上，QTcpServer 默认行为已经是独占的
    // 但我们显式记录这一点以便调试
    if (!tcpServer_->listen(QHostAddress::Any, static_cast<quint16>(port))) {
        QString errorMsg = tcpServer_->errorString();
        delete tcpServer_;
        tcpServer_ = nullptr;
        return Result<void>::err(
            Error(Error::PortInUse,
                  QString("监听端口 %1 失败：%2").arg(port).arg(errorMsg),
                  "HttpServer::start"));
    }

    server_->bind(tcpServer_);
    running_ = true;
    port_ = port;

    emit started(port);
    return Result<void>::ok();
}

void HttpServer::stop() {
    if (!running_) {
        return;
    }

    if (tcpServer_) {
        tcpServer_->close();
        delete tcpServer_;
        tcpServer_ = nullptr;
    }

    running_ = false;
    port_ = 0;

    emit stopped();
}

bool HttpServer::isRunning() const {
    return running_;
}

int HttpServer::port() const {
    return port_;
}

HttpRequest HttpServer::parseHttpRequest(const QHttpServerRequest& req) {
    HttpRequest httpReq;
    httpReq.path = req.url().path();
    httpReq.body = QString::fromUtf8(req.body());

    switch (req.method()) {
        case QHttpServerRequest::Method::Get:     httpReq.method = HttpMethod::GET; break;
        case QHttpServerRequest::Method::Post:    httpReq.method = HttpMethod::POST; break;
        case QHttpServerRequest::Method::Put:     httpReq.method = HttpMethod::PUT; break;
        case QHttpServerRequest::Method::Delete:  httpReq.method = HttpMethod::DELETE; break;
        case QHttpServerRequest::Method::Patch:   httpReq.method = HttpMethod::PATCH; break;
        case QHttpServerRequest::Method::Head:    httpReq.method = HttpMethod::HEAD; break;
        case QHttpServerRequest::Method::Options: httpReq.method = HttpMethod::OPTIONS; break;
        default:                                  httpReq.method = HttpMethod::GET; break;
    }

    QUrlQuery urlQuery(req.url());
    for (const auto& item : urlQuery.queryItems()) {
        httpReq.queryParams[item.first] = item.second;
    }

    const auto headers = req.headers();
    for (qsizetype i = 0; i < headers.size(); ++i) {
        httpReq.headers[QString(headers.nameAt(i))] =
            QString::fromUtf8(headers.valueAt(i));
    }

    return httpReq;
}

QHttpServerRequest::Methods HttpServer::toQtMethod(HttpMethod method) {
    switch (method) {
        case HttpMethod::GET:    return QHttpServerRequest::Method::Get;
        case HttpMethod::POST:   return QHttpServerRequest::Method::Post;
        case HttpMethod::PUT:    return QHttpServerRequest::Method::Put;
        case HttpMethod::DELETE: return QHttpServerRequest::Method::Delete;
        case HttpMethod::PATCH:  return QHttpServerRequest::Method::Patch;
        case HttpMethod::HEAD:   return QHttpServerRequest::Method::Head;
        default:                 return QHttpServerRequest::Method::Get;
    }
}

void HttpServer::setRouter(ApiRouter* router) {
    router_ = router;

    // 1. 为所有 route() 响应全局注入 CORS 头
    // addAfterRequestHandler 仅对 route() 注册的路由生效，不影响 setMissingHandler
    server_->addAfterRequestHandler(server_,
        [](const QHttpServerRequest&, QHttpServerResponse& resp) {
            QHttpHeaders hdrs = resp.headers();
            hdrs.append("Access-Control-Allow-Origin", "*");
            hdrs.append("Access-Control-Allow-Methods",
                        "GET, POST, PUT, DELETE, PATCH, OPTIONS");
            hdrs.append("Access-Control-Allow-Headers",
                        "Content-Type, Authorization, X-Requested-With");
            hdrs.append("Access-Control-Max-Age", "86400");
            resp.setHeaders(std::move(hdrs));
        });

    // 2. 注册每条业务路由，使用 QFuture 异步处理
    // route() 内部将 future 挂起，事件循环继续处理其他连接，实现真正并发
    for (const auto& entry : router->routeList()) {
        server_->route(entry.path, toQtMethod(entry.method), this,
            [entry](const QHttpServerRequest& req) -> QFuture<QHttpServerResponse> {
                // 在事件循环线程解析请求（QHttpServerRequest 不可跨线程访问）
                HttpRequest httpReq = parseHttpRequest(req);

                LOG_DEBUG(QString("[HttpServer] 处理请求: %1").arg(httpReq.path));

                // 派发到全局线程池执行业务逻辑，返回 future
                return QtConcurrent::run(
                    [httpReq = std::move(httpReq), handler = entry.handler]()
                    -> QHttpServerResponse {
                        auto httpResp = handler(httpReq);

                        LOG_DEBUG(QString("[HttpServer] 请求完成: %1 -> %2")
                                      .arg(httpReq.path).arg(httpResp.statusCode));

                        auto status = static_cast<QHttpServerResponse::StatusCode>(
                            httpResp.statusCode);
                        return QHttpServerResponse(
                            QByteArray("application/json; charset=utf-8"),
                            httpResp.body.toUtf8(), status);
                    });
            });
    }

    // 3. OPTIONS 预检（同步，极快）+ 未匹配路径 404
    // setMissingHandler 处理所有 route() 未匹配的请求
    server_->setMissingHandler(this,
        [](const QHttpServerRequest& req, QHttpServerResponder& responder) {
            QHttpHeaders corsHeaders;
            corsHeaders.append(QHttpHeaders::WellKnownHeader::AccessControlAllowOrigin, "*");
            corsHeaders.append(QHttpHeaders::WellKnownHeader::AccessControlAllowMethods,
                               "GET, POST, PUT, DELETE, PATCH, OPTIONS");
            corsHeaders.append(QHttpHeaders::WellKnownHeader::AccessControlAllowHeaders,
                               "Content-Type, Authorization, X-Requested-With");
            corsHeaders.append(QHttpHeaders::WellKnownHeader::AccessControlMaxAge, "86400");

            if (req.method() == QHttpServerRequest::Method::Options) {
                responder.write(corsHeaders, QHttpServerResponder::StatusCode::NoContent);
                return;
            }

            corsHeaders.append(QHttpHeaders::WellKnownHeader::ContentType,
                               "application/json; charset=utf-8");
            responder.write(
                R"({"code":404,"message":"not found","data":null})",
                corsHeaders, QHttpServerResponder::StatusCode::NotFound);
        });
}

QHttpServer* HttpServer::server() const {
    return server_;
}

bool HttpServer::isListening() const {
    if (!running_ || !tcpServer_) {
        return false;
    }
    return tcpServer_->isListening();
}

}  // namespace api
}  // namespace wekey