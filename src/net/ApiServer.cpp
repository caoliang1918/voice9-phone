#include "ApiServer.h"
#include "app/Application.h"
#include "config/AppConfig.h"
#include "sip/CallManager.h"
#include "sip/AccountManager.h"
#include "sip/SipEndpoint.h"
#include "utils/Logger.h"

#include <QHostAddress>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QUrl>
#include <QUrlQuery>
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
    } else if (method == "DELETE" && path.startsWith("/api/register")) {
        handleDeleteRegister(socket, path);
    } else if (method == "POST" && path == "/api/unregister") {
        handleUnregister(socket, body);
    } else if (method == "POST" && path == "/api/invite") {
        handleInvite(socket, body);
    } else if (method == "POST" && path == "/api/answer") {
        handleAnswer(socket, body);
    } else if (method == "POST" && path == "/api/hangup") {
        handleHangup(socket);
    } else if (method == "GET" && path == "/api/status") {
        handleStatus(socket);
    } else if (method == "OPTIONS") {
        // CORS 预检请求：返回 204 空响应（sendJson 会自动带 CORS 头）
        QJsonObject empty;
        sendJson(socket, 204, "No Content", empty);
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
    QString server      = obj.value("domain").toString().trimmed();

    // 兼容 domain 中携带传输前缀的写法（如 "tls:dev.voice9.com:7481"）：
    // tls/tcp/udp 前缀（不区分大小写）会被剥离，并作为 transport 的缺省值
    QString prefixTransport;
    const int prefixColon = server.indexOf(':');
    if (prefixColon > 0) {
        const QString prefix = server.left(prefixColon).toLower();
        if (prefix == "tls" || prefix == "tcp" || prefix == "udp") {
            prefixTransport = prefix.toUpper();
            server = server.mid(prefixColon + 1).trimmed();
        }
    }

    if (username.isEmpty() || secret.isEmpty() || server.isEmpty()) {
        QJsonObject err;
        err["success"] = false;
        err["message"] = "Missing required field: username/secret/domain";
        sendJson(socket, 400, "Bad Request", err);
        return;
    }

    // 字段长度校验（与设置页输入框上限一致）：超长直接拒绝，避免 UI 显示被撑爆
    if (server.length() > 32) {
        QJsonObject err;
        err["success"] = false;
        err["message"] = QString("Field 'domain' too long: %1 chars (max 32)").arg(server.length());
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
        transport = prefixTransport;  // domain 前缀（tls:/tcp:/udp:）优先于默认 TCP
    }
    if (transport.isEmpty()) {
        transport = "TCP";
    }
    QString accountId = AccountManager::instance().addAccount(
        server, username, secret, transport, displayName);
    if (accountId.isEmpty()) {
        QJsonObject err;
        err["success"] = false;
        const QString reason = AccountManager::instance().lastError();
        err["message"] = reason.isEmpty() ? QStringLiteral("Failed to add account") : reason;
        // 通话中 configure 拒绝等属于状态冲突，409 提示调用方通话结束后重试
        sendJson(socket, 409, "Conflict", err);
        return;
    }

    QJsonObject resp;
    resp["success"] = true;
    resp["message"] = "Register initiated";
    resp["account_id"] = accountId;
    resp["username"] = username;
    resp["server"] = server;
    resp["transport"] = transport;

    // 查询刚注册账号的当前注册状态
    if (SipAccount* acc = AccountManager::instance().findAccount(accountId)) {
        resp["reg_state"] = acc->regStateText();
    }

    sendJson(socket, 200, "OK", resp);
}

void ApiServer::handleDeleteRegister(QTcpSocket* socket, const QByteArray& path)
{
    // 解析 query 参数：?account_id=xxx@yyy
    // 不用 QUrlQuery::queryItemValue：account_id 含未编码的 @ 和 : 时，
    // Qt 6 判定 item 非 FullyDecoded 会返回空值（实测复现），改为手动拆分
    // + fromPercentEncoding，同时兼容编码/未编码两种调用方
    QString accountId;
    const int qPos = path.indexOf('?');
    if (qPos >= 0) {
        const QString query = QString::fromUtf8(path.mid(qPos + 1));
        const QStringList pairs = query.split('&', Qt::SkipEmptyParts);
        for (const QString& pair : pairs) {
            const int eq = pair.indexOf('=');
            if (eq > 0 && pair.left(eq) == QLatin1String("account_id")) {
                accountId = QUrl::fromPercentEncoding(pair.mid(eq + 1).toUtf8()).trimmed();
                break;
            }
        }
    }

    if (accountId.isEmpty()) {
        QJsonObject err;
        err["success"] = false;
        err["message"] = "Missing query parameter: account_id";
        sendJson(socket, 400, "Bad Request", err);
        return;
    }

    if (!AccountManager::instance().hasAccount(accountId)) {
        QJsonObject err;
        err["success"] = false;
        err["message"] = "Account not found: " + accountId;
        sendJson(socket, 404, "Not Found", err);
        return;
    }

    AccountManager::instance().removeAccount(accountId);

    QJsonObject resp;
    resp["success"] = true;
    resp["message"] = "Account removed";
    sendJson(socket, 200, "OK", resp);
}

void ApiServer::handleUnregister(QTcpSocket* socket, const QByteArray& body)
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

    QString accountId = doc.object().value("account_id").toString().trimmed();
    if (accountId.isEmpty()) {
        QJsonObject err;
        err["success"] = false;
        err["message"] = "Missing required field: account_id";
        sendJson(socket, 400, "Bad Request", err);
        return;
    }

    if (!AccountManager::instance().hasAccount(accountId)) {
        QJsonObject err;
        err["success"] = false;
        err["message"] = "Account not found: " + accountId;
        sendJson(socket, 404, "Not Found", err);
        return;
    }

    AccountManager::instance().unregisterAccount(accountId);

    QJsonObject resp;
    resp["success"] = true;
    resp["message"] = "Unregister initiated";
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

    QJsonObject obj = doc.object();
    QString called = obj.value("called").toString().trimmed();
    if (called.isEmpty()) {
        QJsonObject err;
        err["success"] = false;
        err["message"] = "Missing required field: called";
        sendJson(socket, 400, "Bad Request", err);
        return;
    }

    // 可选：指定外呼账号；不传则走默认账号（向后兼容）
    QString accountId = obj.value("account_id").toString().trimmed();
    // 可选：是否发起视频通话（默认 false，纯音频）
    const bool video = obj.value("video").toBool(false);
    CallManager::instance().makeCall(called, video, accountId);

    QJsonObject resp;
    resp["success"] = true;
    resp["message"] = "Invite initiated";
    resp["called"] = called;
    resp["video"] = video;
    if (!accountId.isEmpty()) {
        resp["account_id"] = accountId;
    }
    sendJson(socket, 200, "OK", resp);
}

void ApiServer::handleAnswer(QTcpSocket* socket, const QByteArray& body)
{
    QJsonObject obj;
    if (!body.isEmpty()) {
        QJsonParseError parseErr;
        QJsonDocument doc = QJsonDocument::fromJson(body, &parseErr);
        if (parseErr.error == QJsonParseError::NoError && doc.isObject()) {
            obj = doc.object();
        }
    }

    // 可选：指定应答哪个账号的来电（用 username 匹配）；不传则应答当前活跃通话（向后兼容）
    QString username = obj.value("username").toString().trimmed();

    // 检查是否有可应答的来电
    bool hasIncomingCall = false;
    if (username.isEmpty()) {
        hasIncomingCall = CallManager::instance().hasActiveCall();
    } else {
        // 指定 username 时，检查该账号是否有振铃中的来话
        hasIncomingCall = CallManager::instance().hasIncomingCallForUsername(username);
    }

    if (!hasIncomingCall) {
        QJsonObject err;
        err["success"] = false;
        err["message"] = username.isEmpty() ? "No active call" : "No incoming call for username: " + username;
        sendJson(socket, 409, "Conflict", err);
        return;
    }

    CallManager::instance().answerCallByUsername(username);

    QJsonObject resp;
    resp["success"] = true;
    resp["message"] = "Answer initiated";
    if (!username.isEmpty()) {
        resp["username"] = username;
    }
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
    resp["transport"] = AppConfig::instance().transport();
    resp["udp_port"] = SipEndpoint::instance().udpPort();
    resp["tcp_port"] = SipEndpoint::instance().tcpPort();
    resp["tls_port"] = SipEndpoint::instance().tlsPort();

    // 多账号列表
    QJsonArray accounts;
    const auto& am = AccountManager::instance();
    for (int i = 0; i < am.count(); ++i) {
        QJsonObject acc;
        acc["account_id"] = am.accountIdAt(i);
        acc["username"] = am.data(am.index(i), AccountManager::UsernameRole).toString();
        acc["display_name"] = am.data(am.index(i), AccountManager::DisplayNameRole).toString();
        acc["server"] = am.data(am.index(i), AccountManager::ServerRole).toString();
        acc["transport"] = am.data(am.index(i), AccountManager::TransportRole).toString();
        acc["reg_state"] = am.data(am.index(i), AccountManager::RegStateTextRole).toString();
        acc["is_default"] = am.data(am.index(i), AccountManager::IsDefaultRole).toBool();
        accounts.append(acc);
    }
    resp["accounts"] = accounts;

    sendJson(socket, 200, "OK", resp);
}

void ApiServer::sendJson(QTcpSocket* socket, int statusCode, const QByteArray& statusText,
                         const QJsonObject& json)
{
    QByteArray body = QJsonDocument(json).toJson(QJsonDocument::Compact);

    QByteArray response;
    response += "HTTP/1.1 " + QByteArray::number(statusCode) + " " + statusText + "\r\n";
    response += "Content-Type: application/json; charset=utf-8\r\n";
    response += "Access-Control-Allow-Origin: *\r\n";
    response += "Access-Control-Allow-Methods: GET, POST, DELETE, OPTIONS\r\n";
    response += "Access-Control-Allow-Headers: Content-Type\r\n";
    response += "Content-Length: " + QByteArray::number(body.size()) + "\r\n";
    response += "Connection: close\r\n\r\n";
    response += body;

    socket->write(response);
    socket->disconnectFromHost();
}
