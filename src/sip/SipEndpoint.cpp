#include "SipEndpoint.h"
#include "config/AppConfig.h"
#include "utils/Logger.h"

#include <pjsip/sip_config.h>
#include <pjsip/sip_endpoint.h>
#include <pjsip/sip_msg.h>
#include <pjsip/sip_transaction.h>
#include <pjsip/sip_util.h>
#include <pjsua-lib/pjsua.h>
#include <pjmedia/echo.h>
#ifdef VOICE9_HAS_BCG729
#include <pjmedia-codec/bcg729.h>
#endif
#ifdef VOICE9_HAS_OPUS
#include <pjmedia-codec/opus.h>
#endif

#include <QByteArray>
#include <QRandomGenerator>

#include <algorithm>
#include <cctype>

// 版本号单一数据源：由 CMake 的 project(VERSION) 经 VOICE9_VERSION 宏传入；
// 未经 CMake 构建时（如 IDE 静态分析）回退到默认值
#ifndef VOICE9_VERSION
#define VOICE9_VERSION "1.0.0"
#endif

// 随机生成 1 开头的五位数本地 SIP 端口（10000-19999），避开 5060 等知名端口
static int randomSipPort()
{
    return 10000 + static_cast<int>(QRandomGenerator::global()->bounded(10000));
}

// 自定义模块：拦截 PJSIP 内置 dialog usage 不处理的 NOTIFY 请求
// （否则 pjsua 会自动回复 500 Unhandled by dialog usages）。
// 优先级设在事务层之后、UA/dialog usage 层之前，确保先于默认 500 逻辑收到请求。
static char s_notifyModuleName[] = "mod-voice9-notify";
static pjsip_module s_notifyModule;

static pj_bool_t voice9NotifyOnRxRequest(pjsip_rx_data* rdata)
{
    return SipEndpoint::instance().handleRawRxRequest(rdata);
}

static QString printPjsipMsg(const pjsip_msg* msg);

// 自定义模块：打印发出的 INVITE 完整报文。
// 用于排查 From/To 等头域是否被本端正确构建（与收到 INVITE 的日志对齐，
// 便于区分问题出在本端报文还是服务器转发环节）。仅观察不拦截。
static char s_txModuleName[] = "mod-voice9-tx-trace";
static pjsip_module s_txModule;

static pj_bool_t voice9TxOnRequest(pjsip_tx_data* tdata)
{
    if (!tdata || !tdata->msg || tdata->msg->type != PJSIP_REQUEST_MSG) {
        return PJ_FALSE;
    }
    const pj_str_t* methodName = &tdata->msg->line.req.method.name;
    if (pj_stricmp2(methodName, "INVITE") == 0) {
        LOG_INFO("Sending INVITE:\n" + printPjsipMsg(tdata->msg));
    }
    return PJ_FALSE;
}

// 将 pjsip 消息序列化为字符串（缓冲不足时自动扩容，便于打印完整 INVITE/SDP）
static QString printPjsipMsg(const pjsip_msg* msg)
{
    if (!msg) {
        return QString();
    }
    int size = 4096;
    while (size <= 256 * 1024) {
        QByteArray buf(size, Qt::Uninitialized);
        pj_ssize_t printed = pjsip_msg_print(msg, buf.data(), static_cast<pj_size_t>(size));
        if (printed >= 0) {
            return QString::fromUtf8(buf.constData(), static_cast<int>(printed));
        }
        size *= 2;
    }
    return QString();
}

SipEndpoint::SipEndpoint(QObject* parent)
    : QObject(parent)
{
}

SipEndpoint::~SipEndpoint()
{
    shutdown();
}

SipEndpoint& SipEndpoint::instance()
{
    static SipEndpoint inst;
    return inst;
}

bool SipEndpoint::initialize()
{
    if (m_initialized) {
        return true;
    }

    try {
        m_endpoint = std::make_unique<pjsua2::Endpoint>();

        // 创建 Endpoint 实例 (pjsua2 使用 create 工厂方法)
        m_endpoint->libCreate();

        // 配置 Endpoint 参数（传输层在下方通过 transportCreate 单独创建）
        pjsua2::EpConfig epConfig;

        // 日志配置 - 排查信令问题时可临时将 level 调到 5 并设置 filename 抓完整报文：
        //   epConfig.logConfig.filename = (...logs/pjsip_trace.log).toStdString();
        epConfig.logConfig.level = 3;
        epConfig.logConfig.consoleLevel = 2;

        // 媒体配置：提升通话音质并启用 3A 处理（AEC/NS/AGC）
        epConfig.medConfig.clockRate = 16000;         // 会议桥采样率提升到 16kHz（宽带），告别 8kHz 的闷/杂音
        epConfig.medConfig.audioFramePtime = 20;        // 帧时长 (ms)
        epConfig.medConfig.noVad = true;                // 关闭 VAD：避免舒适噪声和语音截断，让声音更连续干净
        epConfig.medConfig.ecTailLen = 200;             // 回声消除尾长 (ms)
        // 强制使用 PJSIP 软件回声消除（PJMEDIA_ECHO_USE_SW_ECHO）：
        // 否则 macOS 会改用系统 VoiceProcessingIO 音频单元，它会
        // ① 压低其他应用的音量（ducking）；② 忽略指定设备、只走系统默认设备
        epConfig.medConfig.ecOptions = PJMEDIA_ECHO_USE_SW_ECHO
                                     | PJMEDIA_ECHO_USE_NOISE_SUPPRESSOR
                                     | PJMEDIA_ECHO_USE_GAIN_CONTROLLER;

        // 用户代理字符串（版本号来自 CMake 的 VOICE9_VERSION 宏，与 General 页面显示一致）
        epConfig.uaConfig.userAgent = "Voice9Phone/" VOICE9_VERSION;

        // 所有 PJSIP 事件/回调在主线程处理，由 QTimer 轮询驱动。
        // 使用 libHandleEvents(0) 非阻塞模式，锁持有时间极短，
        // 保证 answer() 等 API 调用能立即获取 PJSUA_LOCK，无延迟。
        // 必须同时把 threadCnt 设为 0：mainThreadOnly 只在无 pjsua 工作线程时生效，
        // 否则 pjsua_0 线程会在持有 PJSUA 锁时做 SDP 协商并同步等待主线程创建
        // Metal 视频窗口（dispatch_sync_on_main_queue），与主线程互锁死锁
        epConfig.uaConfig.threadCnt = 0;
        epConfig.uaConfig.mainThreadOnly = true;

        // 应用配置
        m_endpoint->libInit(epConfig);

        // 不在面向连接传输（TCP）的请求 Via 里附加空值 ;alias 参数（PJSIP 默认开启），
        // Kamailio 不认客户端自带的 alias 参数，留着只会干扰服务端 NAT 处理
        pjsip_cfg()->endpt.req_has_via_alias = PJ_FALSE;

        // From/To 头携带端口（PJSIP 默认省略，见 ticket #1141）。
        // 服务器按完整 URI 做账号/路由匹配，与标准 IP 话机（如 Fanvil）保持一致，
        // 避免 From/To 里的账号地址与注册地址端口不一致引起歧义
        pjsip_cfg()->endpt.allow_port_in_fromto_hdr = PJ_TRUE;

        // 启动传输层：优先使用用户配置的端口，失败时随机重试
        auto& cfg = AppConfig::instance();
        auto createTransport = [this](pjsip_transport_type_e type, const char* typeName,
                                      int configuredPort,
                                      pjsua2::TransportId& outId, int& outPort) -> bool {
            int startPort = configuredPort > 0 ? configuredPort : randomSipPort();
            for (int attempt = 0; attempt < 10; ++attempt) {
                pjsua2::TransportConfig tcfg;
                tcfg.port = static_cast<unsigned>(startPort + attempt);
                try {
                    outId = m_endpoint->transportCreate(type, tcfg);
                    outPort = static_cast<int>(tcfg.port);
                    LOG_INFO(QString("%1 transport created on local port %2")
                             .arg(typeName).arg(outPort));
                    return true;
                } catch (const pjsua2::Error& err) {
                    LOG_WARNING(QString("Failed to bind %1 transport on port %2: %3, retrying")
                                .arg(typeName).arg(tcfg.port)
                                .arg(QString::fromStdString(err.reason)));
                }
            }
            return false;
        };

        if (!createTransport(PJSIP_TRANSPORT_UDP, "UDP", cfg.sipUdpPort(), m_udpTransportId, m_udpPort) ||
            !createTransport(PJSIP_TRANSPORT_TCP, "TCP", cfg.sipTcpPort(), m_tcpTransportId, m_tcpPort)) {
            LOG_ERROR("Failed to create SIP transport with random port");
            return false;
        }

        // TLS 传输层（可选，依赖 OpenSSL；创建失败不影响 UDP/TCP 正常工作）
        try {
            pjsua2::TransportConfig tlsCfg;
            tlsCfg.port = static_cast<unsigned>(randomSipPort());
            m_tlsTransportId = m_endpoint->transportCreate(PJSIP_TRANSPORT_TLS, tlsCfg);
            m_tlsPort = static_cast<int>(tlsCfg.port);
            LOG_INFO(QString("TLS transport created on local port %1").arg(m_tlsPort));
        } catch (const pjsua2::Error& tlsErr) {
            // OpenSSL 未编译或证书不可用时 TLS 传输层创建会失败，属正常情况
            LOG_WARNING(QString("TLS transport not available (non-fatal): %1")
                        .arg(QString::fromStdString(tlsErr.reason)));
            m_tlsTransportId = -1;
            m_tlsPort = 0;
        }

        // 启动库
        m_endpoint->libStart();

#ifdef VOICE9_HAS_BCG729
        // 注册 G.729 编解码器（bcg729 需要运行时手动初始化）
        pj_status_t g729Status = pjmedia_codec_bcg729_init(pjsua_get_pjmedia_endpt());
        if (g729Status == PJ_SUCCESS) {
            LOG_INFO("G.729 codec (bcg729) registered successfully");
        } else {
            LOG_WARNING("Failed to register G.729 codec, status: " + QString::number(g729Status));
        }
#endif

#ifdef VOICE9_HAS_OPUS
        // 注册 Opus 编解码器（PJSIP 内置但需要运行时手动初始化）
        pj_status_t opusStatus = pjmedia_codec_opus_init(pjsua_get_pjmedia_endpt());
        if (opusStatus == PJ_SUCCESS) {
            LOG_INFO("Opus codec registered successfully");
        } else {
            LOG_WARNING("Failed to register Opus codec, status: " + QString::number(opusStatus));
        }
#endif

        // 注意：不再预热音频设备，因为打开 CoreAudio 设备会导致
        // macOS 其他音频应用的声音被压低（ducking）。
        // 首次来电时可能会有 1-2 秒延迟，但这是可接受的权衡。

        // 注册自定义模块处理 NOTIFY（pjsua 默认只处理已有订阅关系的 NOTIFY，
        // 其他 NOTIFY 会被回复 500 Unhandled by dialog usages）
        if (!m_notifyModuleRegistered) {
            pj_bzero(&s_notifyModule, sizeof(s_notifyModule));
            s_notifyModule.name = pj_str(s_notifyModuleName);
            s_notifyModule.id = -1;
            s_notifyModule.priority = PJSIP_MOD_PRIORITY_TSX_LAYER + 1;
            s_notifyModule.on_rx_request = &voice9NotifyOnRxRequest;
            pj_status_t status = pjsip_endpt_register_module(
                pjsua_get_pjsip_endpt(), &s_notifyModule);
            if (status == PJ_SUCCESS) {
                m_notifyModuleRegistered = true;
            } else {
                LOG_ERROR("Failed to register NOTIFY handler module, status: "
                          + QString::number(status));
            }
        }

        // 发出 INVITE 的跟踪模块（仅打印日志，观察者角色，优先级放最低不影响处理链）
        if (!m_txModuleRegistered) {
            pj_bzero(&s_txModule, sizeof(s_txModule));
            s_txModule.name = pj_str(s_txModuleName);
            s_txModule.id = -1;
            s_txModule.priority = PJSIP_MOD_PRIORITY_TRANSPORT_LAYER - 1;
            s_txModule.on_tx_request = &voice9TxOnRequest;
            pj_status_t txStatus = pjsip_endpt_register_module(
                pjsua_get_pjsip_endpt(), &s_txModule);
            if (txStatus == PJ_SUCCESS) {
                m_txModuleRegistered = true;
            } else {
                LOG_ERROR("Failed to register tx trace module, status: "
                          + QString::number(txStatus));
            }
        }

        // 非阻塞轮询 PJSIP 事件（libHandleEvents(0) 立即返回，锁持有极短）
        // 10ms 间隔平衡响应性和 Qt 事件循环健康
        m_pollTimer = new QTimer(this);
        m_pollTimer->setInterval(10);
        QObject::connect(m_pollTimer, &QTimer::timeout, [this]() {
            if (m_endpoint) {
                m_endpoint->libHandleEvents(0);
                emit eventsProcessed();
            }
        });
        m_pollTimer->start();

        m_initialized = true;
        emit initializedChanged();

        LOG_INFO("PJSIP endpoint initialized successfully");
        return true;

    } catch (const pjsua2::Error& err) {
        LOG_ERROR("Failed to initialize PJSIP: " + QString::fromStdString(err.reason));
        return false;
    }
}

void SipEndpoint::shutdown()
{
    if (!m_initialized) {
        return;
    }

    try {
        if (m_pollTimer) {
            m_pollTimer->stop();
            delete m_pollTimer;
            m_pollTimer = nullptr;
        }
        if (m_endpoint) {
            if (m_notifyModuleRegistered) {
                pjsip_endpt_unregister_module(pjsua_get_pjsip_endpt(),
                                              &s_notifyModule);
                m_notifyModuleRegistered = false;
            }
            if (m_txModuleRegistered) {
                pjsip_endpt_unregister_module(pjsua_get_pjsip_endpt(),
                                              &s_txModule);
                m_txModuleRegistered = false;
            }
            // 反注册 G.729 编解码器
#ifdef VOICE9_HAS_BCG729
            pjmedia_codec_bcg729_deinit();
#endif
            m_endpoint->libDestroy();
            m_endpoint.reset();
        }
        m_initialized = false;
        emit initializedChanged();
        LOG_INFO("PJSIP endpoint shut down");
    } catch (const pjsua2::Error& err) {
        LOG_ERROR("Error during PJSIP shutdown: " + QString::fromStdString(err.reason));
    }
}

void SipEndpoint::applyVideoCodecQuality(const std::string& codecId)
{
    // VideoToolbox 默认 720x480@15fps/384kbps，画质偏低。这里提到 720p30，
    // 码率随用户配置的上传带宽（kbps）封顶；对端按 SDP 协商后可能下调
    try {
        pjsua2::VidCodecParam param = m_endpoint->getVideoCodecParam(codecId);

        param.encFmt.width = kVideoWidth;
        param.encFmt.height = kVideoHeight;
        param.encFmt.fpsNum = kVideoFps;
        param.encFmt.fpsDenum = 1;

        unsigned avgBps = kVideoAvgBps;
        unsigned maxBps = kVideoMaxBps;
        const int uploadKbps = AppConfig::instance().uploadBandwidth();
        if (uploadKbps > 0) {
            const unsigned cap = static_cast<unsigned>(uploadKbps) * 1000;
            maxBps = std::min(maxBps, cap);
            avgBps = std::min(avgBps, maxBps * 2 / 3);
        }
        param.encFmt.avgBps = avgBps;
        param.encFmt.maxBps = maxBps;

        // 解码侧同样声明 720p，且 profile-level-id 提到 Level 3.1（720p30 所需）；
        // 默认 42e01e（Level 3.0）只够 480p，对端会据此限制我们的发送分辨率
        param.decFmt.width = kVideoWidth;
        param.decFmt.height = kVideoHeight;
        param.decFmt.fpsNum = kVideoFps;
        param.decFmt.fpsDenum = 1;
        bool levelSet = false;
        for (auto& f : param.decFmtp) {
            if (f.name == "profile-level-id") {
                f.val = "42e01f";
                levelSet = true;
            }
        }
        if (!levelSet) {
            pjsua2::CodecFmtp fmtp;
            fmtp.name = "profile-level-id";
            fmtp.val = "42e01f";
            param.decFmtp.push_back(fmtp);
        }

        m_endpoint->setVideoCodecParam(codecId, param);
        LOG_INFO(QString("Video codec %1 quality: %2x%3@%4fps avg=%5kbps max=%6kbps")
                     .arg(QString::fromStdString(codecId))
                     .arg(kVideoWidth).arg(kVideoHeight).arg(kVideoFps)
                     .arg(avgBps / 1000).arg(maxBps / 1000));
    } catch (const pjsua2::Error& err) {
        LOG_WARNING("Failed to apply video codec quality: " + QString::fromStdString(err.reason));
    }
}

void SipEndpoint::configureCodecs(bool enableG729, bool enableH264)
{
    if (!m_initialized) {
        return;
    }

    try {
        // 获取所有编解码器
        pjsua2::CodecInfoVector2 codecs = m_endpoint->codecEnum2();

        // 策略：先全部禁用，再只启用我们需要的编解码器
        // 目标 SDP 与标准 IP 电话机一致：G722, PCMU, PCMA, G729, telephone-event
        // 视频通话时额外启用 H264

        // 第一步：禁用所有编解码器
        for (const auto& codec : codecs) {
            m_endpoint->codecSetPriority(codec.codecId, 0);
        }

        // 第二步：只启用需要的音频编解码器（按优先级从高到低）
        // 排序策略：音质优先，逐级降级兼容
        //   Opus (48kHz, 自适应) > G.722 (16kHz 宽带) > G.729 (8kHz, 8kbps)
        //   > PCMU (8kHz G.711u) > PCMA (8kHz G.711a)
        for (const auto& codec : codecs) {
            std::string id = codec.codecId;
            int priority = 0;

            if (id.find("opus") != std::string::npos ||
               id.find("OPUS") != std::string::npos) {
                priority = 240;                      // 最高音质，现代标准
            } else if (id.find("G722") != std::string::npos) {
                priority = 220;                      // 宽带音频 16kHz
            } else if (id.find("G729") != std::string::npos) {
                priority = enableG729 ? 200 : 0;     // 低带宽 8kbps
            } else if (id.find("PCMU") != std::string::npos) {
                priority = 180;                      // G.711u 通用保底
            } else if (id.find("PCMA") != std::string::npos) {
                priority = 170;                      // G.711a 通用保底
            } else if (id.find("telephone-event") != std::string::npos ||
                       id.find("telephone_event") != std::string::npos) {
                priority = 250;                      // RFC2833 DTMF 必须启用
            }
            // Speex、iLBC、GSM 等保持 0（禁用）

            if (priority > 0) {
                m_endpoint->codecSetPriority(id, priority);
            }
        }

        // 第三步：视频编解码器（独立的视频 codec 列表，不能与音频 codecEnum2 混用）
        // 先全部禁用，开启视频通话时仅启用 H264（FFmpeg 提供）
        pjsua2::CodecInfoVector2 videoCodecs = m_endpoint->videoCodecEnum2();
        for (const auto& codec : videoCodecs) {
            m_endpoint->videoCodecSetPriority(codec.codecId, 0);
        }
        if (enableH264) {
            for (const auto& codec : videoCodecs) {
                std::string id = codec.codecId;
                std::string upper = id;
                for (char& ch : upper) {
                    ch = static_cast<char>(std::toupper(static_cast<unsigned char>(ch)));
                }
                if (upper.find("H264") != std::string::npos) {
                    m_endpoint->videoCodecSetPriority(id, 255);
                    LOG_INFO("Enabled video codec: " + QString::fromStdString(id));
                    applyVideoCodecQuality(id);
                }
            }
        }

        LOG_INFO(QString("Codecs configured - Opus: enabled, G.722: enabled, G.729: %1, PCMU/PCMA: enabled, H.264: %2")
                     .arg(enableG729 ? "enabled" : "disabled")
                     .arg(enableH264 ? "enabled" : "disabled"));

    } catch (const pjsua2::Error& err) {
        LOG_ERROR("Failed to configure codecs: " + QString::fromStdString(err.reason));
    }
}

void SipEndpoint::configureNat(const QString& stunServer)
{
    if (!m_initialized || stunServer.isEmpty()) {
        return;
    }

    // STUN 服务器需要在 Endpoint 初始化前通过 UaConfig.stunServer 配置，
    // 运行中调用仅记录日志
    LOG_INFO("STUN server configured: " + stunServer);
}

pj_bool_t SipEndpoint::handleRawRxRequest(pjsip_rx_data* rdata)
{
    if (!rdata || !rdata->msg_info.msg) {
        return PJ_FALSE;
    }

    pjsip_msg* msg = rdata->msg_info.msg;
    if (msg->type != PJSIP_REQUEST_MSG) {
        return PJ_FALSE;
    }

    // 打印收到的请求日志：INVITE 打印完整消息（含 SDP），其他方法打印摘要
    QString method = QString::fromUtf8(msg->line.req.method.name.ptr,
                                       msg->line.req.method.name.slen);
    if (method.compare("INVITE", Qt::CaseInsensitive) == 0) {
        LOG_INFO("Received INVITE:\n" + printPjsipMsg(msg));
    } else {
        QString callId = headerValueFromRxData(rdata, "Call-ID");
        QString log = "Received request: " + method;
        if (!callId.isEmpty()) {
            log += " call-id=" + callId;
        }
        LOG_INFO(log);
    }

    // NOTIFY 不在 pjsip_method_e 标准枚举中，解析为 OTHER + 方法名字符串
    if (msg->line.req.method.id != PJSIP_OTHER_METHOD ||
        pj_stricmp2(&msg->line.req.method.name, "NOTIFY") != 0) {
        return PJ_FALSE; // 非 NOTIFY 请求继续交给后续模块处理
    }

    // 解析 Event 头（非标准头，解析为 generic string hdr，如 Event: talk）
    QString event;
    static pj_str_t EVENT_NAME = pj_str(const_cast<char*>("Event"));
    pjsip_generic_string_hdr* evHdr = static_cast<pjsip_generic_string_hdr*>(
        pjsip_msg_find_hdr_by_name(msg, &EVENT_NAME, nullptr));
    if (evHdr) {
        event = QString::fromUtf8(evHdr->hvalue.ptr, evHdr->hvalue.slen);
    }

    // Event: refer 是 REFER 转接的进度通知，属于 evsub 已建立的订阅，
    // 必须放行给 dialog usage 层处理（否则收不到 202/200 受理状态，转接进度丢失）。
    // 本模块只拦截未被订阅的 NOTIFY（如 FreeSWITCH 的 Event: talk）
    if (event.startsWith("refer", Qt::CaseInsensitive)) {
        return PJ_FALSE;
    }

    // 回复 200 OK（拦截后若不应答，dialog usage 层会回 500）
    pjsip_endpoint* endpt = pjsua_get_pjsip_endpt();
    pjsip_tx_data* tdata = nullptr;
    if (pjsip_endpt_create_response(endpt, rdata, PJSIP_SC_OK, nullptr,
                                    &tdata) == PJ_SUCCESS && tdata) {
        pjsip_transaction* tsx = pjsip_rdata_get_tsx(rdata);
        if (tsx) {
            pjsip_tsx_send_msg(tsx, tdata);
        } else {
            pjsip_endpt_send_response2(endpt, rdata, tdata, nullptr, nullptr);
        }
    }

    LOG_INFO("Received NOTIFY (Event: " + (event.isEmpty() ? "-" : event)
             + "), responded 200 OK");
    emit notifyReceived(event);
    return PJ_TRUE; // 已处理，不再继续分发
}

QString SipEndpoint::headerValueFromRxData(const void* pjRxData, const char* hdrName)
{
    if (!pjRxData || !hdrName) {
        return QString();
    }
    const auto* rdata = static_cast<const pjsip_rx_data*>(pjRxData);
    if (!rdata || !rdata->msg_info.msg) {
        return QString();
    }

    // 非标准头会被解析为 generic string hdr（如 V9-CALL-ID: xxx）
    pj_str_t hname = pj_str(const_cast<char*>(hdrName));
    auto* hdr = static_cast<pjsip_generic_string_hdr*>(
        pjsip_msg_find_hdr_by_name(rdata->msg_info.msg, &hname, nullptr));
    if (!hdr) {
        return QString();
    }
    return QString::fromUtf8(hdr->hvalue.ptr, hdr->hvalue.slen).trimmed();
}
