#pragma once

#include <string>
#include <QObject>
#include <QString>
#include <QTimer>
#include <pjsip/sip_module.h>
#include "pjsua2_compat.h"

/**
 * @brief PJSIP Endpoint 封装
 *
 * 管理 PJSIP 传输层的初始化、编解码器配置和 NAT 穿透设置。
 * 作为 SIP 协议栈的入口点。
 */
class SipEndpoint : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool initialized READ isInitialized NOTIFY initializedChanged)

public:
    explicit SipEndpoint(QObject* parent = nullptr);
    ~SipEndpoint() override;

    static SipEndpoint& instance();

    /**
     * @brief 初始化 PJSIP 协议栈
     * @return 初始化是否成功
     */
    bool initialize();

    /**
     * @brief 关闭 PJSIP 协议栈
     */
    void shutdown();

    bool isInitialized() const { return m_initialized; }

    /**
     * @brief 获取底层 pjsua2::Endpoint 指针
     */
    pjsua2::Endpoint* endpoint() { return m_endpoint.get(); }

    /**
     * @brief 获取 UDP/TCP/TLS 传输层 ID（未创建时为 -1），用于账号绑定传输层
     */
    pjsua2::TransportId udpTransportId() const { return m_udpTransportId; }
    pjsua2::TransportId tcpTransportId() const { return m_tcpTransportId; }
    pjsua2::TransportId tlsTransportId() const { return m_tlsTransportId; }

    /**
     * @brief 获取 UDP/TCP/TLS 实际绑定的本地端口（1xxxx 随机端口，未创建时为 0）
     */
    int udpPort() const { return m_udpPort; }
    int tcpPort() const { return m_tcpPort; }
    int tlsPort() const { return m_tlsPort; }

    /**
     * @brief 配置编解码器优先级
     */
    void configureCodecs(bool enableG729, bool enableH264);

    /**
     * @brief 配置 NAT 穿透 (STUN)
     */
    void configureNat(const QString& stunServer);

    /**
     * @brief 自定义模块的收包回调：处理 PJSIP 内置 dialog usage 不支持的 NOTIFY 等请求
     * @param rdata 收到的原始 SIP 请求
     * @return PJ_TRUE 表示已处理（不再交给后续模块），PJ_FALSE 表示继续分发
     */
    pj_bool_t handleRawRxRequest(pjsip_rx_data* rdata);

    /**
     * @brief 从收到的 SIP 消息中提取指定头的值（供回调中解析自定义头，如 V9-CALL-ID）
     * @param pjRxData pjsua2 SipRxData::pjRxData 指针（原始 pjsip_rx_data）
     * @param hdrName 头部名称（如 "V9-CALL-ID"）
     * @return 头值，未找到返回空字符串
     */
    static QString headerValueFromRxData(const void* pjRxData, const char* hdrName);

signals:
    void initializedChanged();
    // 每完成一次 PJSIP 事件轮询后发出，用于驱动通话计时等周期性逻辑
    void eventsProcessed();
    // 收到 NOTIFY 请求后发出，参数为 Event 头的值（如 "talk"）
    void notifyReceived(const QString& event);

private:
    // 视频编码目标：720p30，约 1.5Mbps（峰值 2.5Mbps）
    static constexpr unsigned kVideoWidth = 1280;
    static constexpr unsigned kVideoHeight = 720;
    static constexpr int kVideoFps = 30;
    static constexpr unsigned kVideoAvgBps = 1500000;
    static constexpr unsigned kVideoMaxBps = 2500000;

    void applyVideoCodecQuality(const std::string& codecId);

    std::unique_ptr<pjsua2::Endpoint> m_endpoint;
    QTimer* m_pollTimer = nullptr;
    bool m_initialized = false;
    bool m_notifyModuleRegistered = false;
    bool m_txModuleRegistered = false;
    pjsua2::TransportId m_udpTransportId = -1;
    pjsua2::TransportId m_tcpTransportId = -1;
    pjsua2::TransportId m_tlsTransportId = -1;
    int m_udpPort = 0;
    int m_tcpPort = 0;
    int m_tlsPort = 0;
};
