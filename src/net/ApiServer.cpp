#include "ApiServer.h"
#include "app/Application.h"
#include "config/AppConfig.h"
#include "sip/CallManager.h"
#include "sip/AccountManager.h"
#include "sip/SipEndpoint.h"
#include "utils/Logger.h"

#include <QHostAddress>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTcpServer>
#include <QTcpSocket>

namespace {
// POST 请求体大小上限，防止恶意大请求占满内存
constexpr int kMaxBodySize = 64 * 1024;
}

ApiServer::ApiServer(Application* app, QObject* parent)
    : QObject(parent)
    , m_app(app)
{
}

ApiServer::~ApiServer() = default;

bool ApiServer::listen(quint16 port)
{
    if (m_server) {
        return true;
    }

    m_server = new QTcpServer(this);
    connect(m_server, &QTcpServer::newConnection, this, &ApiServer::onNewConnection);

    // 仅监听本机回环地址，HTTP API 不接受外部网络请求
    if (!m_server->listen(QHostAddress::LocalHost, port)) {
        LOG_ERROR("API server failed to listen on port " + QString::number(port) +
                  ": " + m_server->errorString());
        return false;
    }

    LOG_INFO("API server listening on port " + QString::number(m_server->serverPort()));
    return true;
}

quint16 ApiServer::port() const
{
    return m_server ? m_server->serverPort() : 0;
}

void ApiServer::onNewConnection()
{
    while (m_server->hasPendingConnections()) {
        QTcpSocket* socket = m_server->nextPendingConnection();
        m_buffers.insert(socket, QByteArray());

        connect(socket, &QTcpSocket::readyRead, this, [this, socket]() {
            onReadyRead(socket);
        });
        connect(socket, &QTcpSocket::disconnected, socket, [this, socket]() {
            m_buffers.remove(socket);
            socket->deleteLater();
        });
    }
}

void ApiServer::onReadyRead(QTcpSocket* socket)
{
    QByteArray& buffer = m_buffers[socket];
    buffer.append(socket->readAll());

    // 头部以 \r\n\r\n 结束，未收全则等待后续数据
    int headerEnd = buffer.indexOf("\r\n\r\n");
    if (headerEnd < 0) {
        if (buffer.size() > kMaxBodySize) {
            QJsonObject err;
            err["success"] = false;
            err["message"] = "Request too large";
            sendJson(socket, 413, "Payload Too Large", err);
        }
        return;
    }

    QByteArray headerBlock = buffer.left(headerEnd);
    QByteArray requestLine = headerBlock.left(headerBlock.indexOf("\r\n"));
    QList<QByteArray> parts = requestLine.split(' ');
    if (parts.size() < 2) {
        QJsonObject err;
        err["success"] = false;
        err["message"] = "Bad request";
        sendJson(socket, 400, "Bad Request", err);
        return;
    }

    // 解析 Content-Length（POST 定长请求体）
    int contentLength = 0;
    const QList<QByteArray> headerLines = headerBlock.split('\n');
    for (const QByteArray& line : headerLines) {
        QByteArray trimmed = line.trimmed();
        if (trimmed.toLower().startsWith("content-length:")) {
            contentLength = trimmed.mid(trimmed.indexOf(':') + 1).trimmed().toInt();
        }
    }

    if (contentLength > kMaxBodySize) {
        QJsonObject err;
        err["success"] = false;
        err["message"] = "Request too large";
        sendJson(socket, 413, "Payload Too Large", err);
        return;
    }

    int bodyStart = headerEnd + 4;
    if (buffer.size() < bodyStart + contentLength) {
        return;  // 请求体尚未收全
    }

    QByteArray body = buffer.mid(bodyStart, contentLength);
    QByteArray method = parts.at(0);
    QByteArray path = parts.at(1);

    m_buffers.remove(socket);
    handleRequest(socket, method, path, body);
}

void ApiServer::handleRequest(QTcpSocket* socket, const QByteArray& method,
                              const QByteArray& path, const QByteArray& body)
{
    LOG_INFO("API request: " + method + " " + path);

    if (method == "POST" && path == "/api/register") {
        handleRegister(socket, body);
    } else if (method == "POST" && path == "/api/invite") {
        handleInvite(socket, body);
    } else if (method == "POST" && path == "/api/hangup") {
        handleHangup(socket);
    } else if (method == "GET" && path == "/api/status") {
        handleStatus(socket);
    } else {
        QJsonObject err;
        err["success"] = false;
        err["message"] = "Not found";
        sendJson(socket, 404, "Not Found", err);
    }
}

void ApiServer::handleRegister(QTcpSocket* socket, const QByteArray& body)
{
    QJsonParseError parseErr;
    QJsonDocument doc = QJsonDocument::fromJson(body, &parseErr);
    if (parseErr.error != QJsonParseError::NoError || !doc.isObject()) {
        QJsonObject err;
        err["success"] = false;
        err["message"] = "Invalid JSON body: " + parseErr.errorString();
        sendJson(socket, 400, "Bad Request", err);
        return;
    }

    QJsonObject obj = doc.object();
    QString username    = obj.value("username").toString().trimmed();
    QString displayName = obj.value("display_name").toString().trimmed();
    QString secret      = obj.value("secret").toString().trimmed();
    // 调用方 body 字段为 "domian"，同时兼容标准拼写 "domain"
    QString server      = obj.value("domian").toString().trimmed();
    if (server.isEmpty()) {
        server = obj.value("domain").toString().trimmed();
    }

    if (username.isEmpty() || secret.isEmpty() || server.isEmpty()) {
        QJsonObject err;
        err["success"] = false;
        err["message"] = "Missing required field: username/secret/domian";
        sendJson(socket, 400, "Bad Request", err);
        return;
    }

    // 字段长度校验（与设置页输入框上限一致）：超长直接拒绝，避免 UI 显示被撑爆
    if (server.length() > 32) {
        QJsonObject err;
        err["success"] = false;
        err["message"] = QString("Field 'domian' too long: %1 chars (max 32)").arg(server.length());
        sendJson(socket, 400, "Bad Request", err);
        return;
    }
    if (username.length() > 18) {
        QJsonObject err;
        err["success"] = false;
        err["message"] = QString("Field 'username' too long: %1 chars (max 18)").arg(username.length());
        sendJson(socket, 400, "Bad Request", err);
        return;
    }
    if (displayName.length() > 18) {
        QJsonObject err;
        err["success"] = false;
        err["message"] = QString("Field 'display_name' too long: %1 chars (max 18)").arg(displayName.length());
        sendJson(socket, 400, "Bad Request", err);
        return;
    }

    // 账号数量上限
    if (AccountManager::instance().count() >= AccountManager::MaxAccounts) {
        QJsonObject err;
        err["success"] = false;
        err["message"] = QString("Maximum number of accounts reached: %1").arg(AccountManager::MaxAccounts);
        sendJson(socket, 400, "Bad Request", err);
        return;
    }

    // 多账号：走 AccountManager 新增/更新账号（同 username@server 覆盖重配）
    // 兼容多种字段名："transport"（标准）、"protocal"（客户端历史拼写）、"protocol"
    QString transport = obj.value("transport").toString().trimmed();
    if (transport.isEmpty()) {
        transport = obj.value("protocol").toString().trimmed();
    }
    if (transport.isEmpty()) {
        transport = obj.value("protocal").toString().trimmed();
    }
    if (transport.isEmpty()) {
        transport = "TCP";
    }
    QString accountId = AccountManager::instance().addAccount(
        server, username, secret, transport, displayName);
    if (accountId.isEmpty()) {
        QJsonObject err;
        err["success"] = false;
        err["message"] = "Failed to add account";
        sendJson(socket, 500, "Internal Server Error", err);
        return;
    }

    QJsonObject resp;
    resp["success"] = true;
    resp["message"] = "Register initiated";
    resp["username"] = username;
    resp["server"] = server;
    resp["account_id"] = accountId;
    sendJson(socket, 200, "OK", resp);
}

void ApiServer::handleInvite(QTcpSocket* socket, const QByteArray& body)
{
    // 未注册时外呼必然失败，提前返回明确错误（避免 UI 停在异常状态）
    if (!m_app->sipRegistered()) {
        QJsonObject err;
        err["success"] = false;
        err["message"] = "Not registered, register first";
        sendJson(socket, 409, "Conflict", err);
        return;
    }

    QJsonParseError parseErr;
    QJsonDocument doc = QJsonDocument::fromJson(body, &parseErr);
    if (parseErr.error != QJsonParseError::NoError || !doc.isObject()) {
        QJsonObject err;
        err["success"] = false;
        err["message"] = "Invalid JSON body: " + parseErr.errorString();
        sendJson(socket, 400, "Bad Request", err);
        return;
    }

    QString called = doc.object().value("called").toString().trimmed();
    if (called.isEmpty()) {
        QJsonObject err;
        err["success"] = false;
        err["message"] = "Missing required field: called";
        sendJson(socket, 400, "Bad Request", err);
        return;
    }

    CallManager::instance().makeCall(called);

    QJsonObject resp;
    resp["success"] = true;
    resp["message"] = "Invite initiated";
    resp["called"] = called;
    sendJson(socket, 200, "OK", resp);
}

void ApiServer::handleHangup(QTcpSocket* socket)
{
    // 无活动通话时返回明确错误，避免调用方误以为挂断成功
    if (!CallManager::instance().hasActiveCall()) {
        QJsonObject err;
        err["success"] = false;
        err["message"] = "No active call";
        sendJson(socket, 409, "Conflict", err);
        return;
    }

    CallManager::instance().hangupCall();

    QJsonObject resp;
    resp["success"] = true;
    resp["message"] = "Hangup initiated";
    sendJson(socket, 200, "OK", resp);
}

void ApiServer::handleStatus(QTcpSocket* socket)
{
    QJsonObject resp;
    resp["success"] = true;
    resp["registered"] = m_app->sipRegistered();
    resp["reg_state"] = m_app->sipRegStateText();
    resp["username"] = AppConfig::instance().sipUsername();
    resp["server"] = AppConfig::instance().sipServer();
    resp["udp_port"] = SipEndpoint::instance().udpPort();
    resp["tcp_port"] = SipEndpoint::instance().tcpPort();
    resp["tls_port"] = SipEndpoint::instance().tlsPort();
    sendJson(socket, 200, "OK", resp);
}

void ApiServer::sendJson(QTcpSocket* socket, int statusCode, const QByteArray& statusText,
                         const QJsonObject& json)
{
    QByteArray body = QJsonDocument(json).toJson(QJsonDocument::Compact);

    QByteArray response;
    response += "HTTP/1.1 " + QByteArray::number(statusCode) + " " + statusText + "\r\n";
    response += "Content-Type: application/json; charset=utf-8\r\n";
    response += "Content-Length: " + QByteArray::number(body.size()) + "\r\n";
    response += "Connection: close\r\n\r\n";
    response += body;

    socket->write(response);
    socket->disconnectFromHost();
}
