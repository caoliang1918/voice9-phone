#pragma once

#include <QByteArray>
#include <QHash>
#include <QObject>

class QTcpServer;
class QTcpSocket;
class Application;

/**
 * @brief 本地轻量 HTTP API 服务
 *
 * 提供外部触发 SIP 注册与查询注册状态的接口：
 * - POST /api/register  使用 JSON body 中的账号信息注册到远程 SIP 服务器
 * - GET  /api/status    查询当前注册状态与本地 SIP 端口
 * - POST /api/invite    发起外呼（body: {"called": "号码"}）
 * - POST /api/hangup    挂断当前通话（无需 body）
 *
 * 基于 QTcpServer 手写 HTTP/1.1 请求解析（Content-Length 定长），
 * 仅服务小体积 JSON 接口，不引入额外依赖。
 */
class ApiServer : public QObject
{
    Q_OBJECT

public:
    explicit ApiServer(Application* app, QObject* parent = nullptr);
    ~ApiServer() override;

    /**
     * @brief 启动 HTTP 监听
     * @param port 监听端口
     * @return 是否启动成功
     */
    bool listen(quint16 port);

    /**
     * @brief 当前监听端口（未启动时为 0）
     */
    quint16 port() const;

private:
    void onNewConnection();
    void onReadyRead(QTcpSocket* socket);

    void handleRequest(QTcpSocket* socket, const QByteArray& method,
                       const QByteArray& path, const QByteArray& body);
    void handleRegister(QTcpSocket* socket, const QByteArray& body);
    void handleInvite(QTcpSocket* socket, const QByteArray& body);
    void handleHangup(QTcpSocket* socket);
    void handleStatus(QTcpSocket* socket);

    void sendJson(QTcpSocket* socket, int statusCode, const QByteArray& statusText,
                  const QJsonObject& json);

    Application* m_app = nullptr;
    QTcpServer* m_server = nullptr;
    // 每个连接的接收缓冲（请求可能分多个 TCP 包到达）
    QHash<QTcpSocket*, QByteArray> m_buffers;
};
