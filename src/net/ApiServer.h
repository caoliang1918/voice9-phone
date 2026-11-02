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
 * 提供外部触发 SIP 注册/注销/删除、外呼、挂断与状态查询的接口：
 * - POST   /api/register   使用 JSON body 中的账号信息注册到远程 SIP 服务器
 * - DELETE /api/register    删除指定账号（query: account_id）
 * - POST   /api/unregister  注销指定账号的 REGISTER（保留配置）
 * - POST   /api/invite      发起外呼（body: {"called": "号码", "account_id": "可选"}）
 * - POST   /api/answer      应答来电（body: {"username": "可选"}）
 * - POST   /api/hangup      挂断当前通话（无需 body）
 * - GET    /api/status      查询所有账号的注册状态与本地 SIP 端口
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
    void handleDeleteRegister(QTcpSocket* socket, const QByteArray& path);
    void handleUnregister(QTcpSocket* socket, const QByteArray& body);
    void handleInvite(QTcpSocket* socket, const QByteArray& body);
    void handleAnswer(QTcpSocket* socket, const QByteArray& body);
    void handleHangup(QTcpSocket* socket);
    void handleStatus(QTcpSocket* socket);

    void sendJson(QTcpSocket* socket, int statusCode, const QByteArray& statusText,
                  const QJsonObject& json);

    Application* m_app = nullptr;
    QTcpServer* m_server = nullptr;
    // 每个连接的接收缓冲（请求可能分多个 TCP 包到达）
    QHash<QTcpSocket*, QByteArray> m_buffers;
};
