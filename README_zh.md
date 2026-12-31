[English](README.md) | **简体中文**

# Voice9 Phone

基于 Qt 6 + PJSIP 的跨平台桌面 SIP 音视频电话客户端。

## 功能特性

### 基础呼叫

- SIP 注册/注销（支持 UDP / TCP 传输，账号绑定传输层，保证对话内请求与注册走同一条连接）
- NAT 处理交给服务端：Via/Contact 保持本地私网地址 + `;rport`，
  不做客户端自穿透（不改写公网地址、不带 `;ob` / `;alias`），
  由 Kamailio nathelper 通过 received/rport 检测处理，与硬件话机信令行为一致
- 本地 SIP 端口使用 1xxxx 五位数随机端口（10000~19999，避开 5060），
  绑定失败自动换新端口重试，UDP/TCP 各自独立随机
- 拨打/接听语音、视频通话
- 来电振铃（本地铃声播放）与来电视窗
- 向主叫回送 `180 Ringing`
- 通话计时（状态栏实时显示）
- 呼叫转接与忙转（通话中弹出目标号码对话框，两个动作分开）：
  - 转接（协商式）：保持原通话 → 先呼叫转接目标 → 对方接通后发 REFER + Replaces 桥接两端，
    桥接建立后本端自动挂断；目标未接/取消时自动恢复原通话
  - 忙转：发 REFER 后本端立即挂断
- 通话保持/恢复
- 音频/视频静音
- DTMF 信号发送（RFC 2833，通话内内联数字键盘，按键即发）

### 自动应答

- 定时自动应答（可配置延迟秒数）
- 支持 FreeSWITCH `NOTIFY Event: talk` 触发自动接听：
  通过自定义 pjsip 模块拦截未订阅的 NOTIFY（协议栈默认回 500），
  回 `200 OK` 并接听振铃中的来电

### 通话录音

- 通话建立后自动录音（PJSIP `AudioMediaRecorder`，录制双向混音）
- 录音按天分目录：`~/Documents/voice9-phone/record/YYYYMMDD/`
- 文件名格式：`2026-08-18_22-38-00_主叫_被叫_标识.wav`
  - 标识优先取 INVITE 携带的 `V9-CALL-ID` 头（Kamailio 透传），未携带时回退到毫秒时间戳
  - 来电：对方为主叫、本地账号为被叫；去电反之
- 录音默认保留最近 30 天，过期自动清理

### HTTP API（外部控制）

- 内置轻量 HTTP 服务（端口 **5070**，仅监听本机 localhost），供外部工具驱动注册与呼叫，支持多账号管理：

| 接口 | 方法 | 说明 |
|---|---|---|
| `/api/register` | POST | 注册/更新账号，body：`{"username", "display_name", "secret", "domain", "transport"}`（兼容 `protocol`/`protocal`）；`domain` 可带传输前缀（如 `tls:host:port`，不区分大小写），返回 `account_id`、`transport`、`reg_state` |
| `/api/register` | DELETE | 删除指定账号，query：`?account_id=username@server` |
| `/api/unregister` | POST | 注销指定账号的 REGISTER（保留账号配置），body：`{"account_id": "username@server"}` |
| `/api/invite` | POST | 发起外呼，body：`{"called": "号码", "account_id": "可选，不传走默认账号"}`，未注册时返回 409 |
| `/api/answer` | POST | 应答来电，body：`{"username": "可选，不传应答当前活跃通话"}`，无来电时返回 409 |
| `/api/hangup` | POST | 挂断当前通话，无活动通话时返回 409 |
| `/api/status` | GET | 查询所有账号注册状态列表（`accounts` 数组）、本地 UDP/TCP 端口，顶层保留 `registered`/`username`/`server` 等兼容字段 |

- 账号唯一标识为 `account_id`（格式 `username@server`），在 register 响应和 status 的 accounts 数组中返回
- 基于 QTcpServer 手写 HTTP/1.1 解析（Content-Length 定长），不引入额外依赖；
  统一返回 JSON（`success` + `message`）

### 通话统计

- 通话中点击柱状图按钮弹出统计层（暗色遮罩 + 居中面板，参考 Linphone），每秒刷新：
  - 编码解码器（如 opus / 48 kHz）、IP 系列、ICE 状态
  - 上/下行瞬时带宽（RTCP 字节增量换算，kbits/s）
  - 发送/接收丢包率（RTCP SR/RR 统计）
  - 抖动缓冲器（接收方向包间隔抖动均值，ms）

### 日志与存储

- 日志按天生成文件：`~/Documents/voice9-phone/logs/20260818.log`
- 日志默认保留最近 5 天，运行中每分钟检测日期切换并清理过期文件
- 收到的 SIP 请求打印日志：INVITE 打印完整消息（含 SDP），BYE/ACK/CANCEL 等打印请求摘要

### 数据与配置

- 通话记录（来电/去电/时长，持久化存储）
- 联系人管理
- SIP 账号、传输方式、编解码开关、音视频设备等设置持久化
### 音频与视频通话

- **音频通话**：默认模式，SDP 不包含视频编解码器（H.264/VP8），确保与纯音频终端兼容
- **视频通话**：可选启用，SDP 包含 H.264 视频编解码器
- **动态编解码器管理**：音频通话时临时禁用视频编解码器，通话发起后立即恢复原始优先级，不影响后续视频通话
- **音频编解码器优先级**（从高到低）：
  - Opus (48kHz, 自适应) — 最高音质，现代标准
  - G.722 (16kHz 宽带) — 宽带音频
  - G.729 (8kHz, 8kbps) — 低带宽场景
  - PCMU/PCMA (G.711u/a) — 通用保底
- **视频编解码器**：H.264（仅在视频通话时启用）
- **编解码器运行时注册**：
  - G.729 (bcg729)：需要运行时调用 `pjmedia_codec_bcg729_init()` 注册
  - Opus：需要运行时调用 `pjmedia_codec_opus_init()` 注册

### 界面

- QML 实现：拨号盘、通话界面（含状态栏、操作按钮、视频预览）、
  通话记录、联系人、设置五个视图
- 通话界面为 Linphone 风格深色设计：顶部计时徽标、中间头像/联系人信息、
  底部圆形操作按钮（静音/扬声器/视频/保持/挂断）、来电接听/拒绝
- 通话界面左上角辅助按钮：拨号盘（内联 DTMF 键盘，顶边对齐顶部栏下沿）→
  转接（转接/忙转对话框）→ 查看码率（统计弹层）
- 状态栏右上角显示当前注册账号（SIP URI）
- 注册/注销合并为单个切换按钮（按状态显示 Register / Registering... / Unregister / Re-register）

## 系统要求

- Qt 6.4+
- CMake 3.22+
- PJSIP 2.17
- FFmpeg 8.x（Windows）/ Homebrew 最新版（macOS）
- macOS 12+ / Windows 10+

## 快速启动

项目提供跨平台启动脚本，自动处理进程管理和构建流程。

### macOS

```bash
# 直接启动（停止旧实例并启动，不重新构建）
./run.sh

# 重新构建并启动
./run.sh build

# 重启应用（停止后重新启动）
./run.sh restart

# 清理构建目录
./run.sh clean

# 查看应用状态（显示 PID 和内存占用）
./run.sh status
```

### Windows

```bat
REM 直接启动
run.bat

REM 重新构建并启动
run.bat build

REM 重启
run.bat restart

REM 清理
run.bat clean

REM 查看状态
run.bat status
```

## 从零构建指南

### macOS 构建步骤

```bash
# 1. 安装依赖
brew install qt ffmpeg bcg729 speex speexdsp opus

# 2. 编译 PJSIP（含 G.729、Opus、H.264 支持）
cd third_party/pjsip
chmod +x build_pjsip_macos.sh
./build_pjsip_macos.sh

# 3. 编译项目
./run.sh build
```

### Windows 构建步骤

#### 第一步：安装必要工具

| 组件 | 要求 | 安装路径 |
|------|------|----------|
| Visual Studio | 2022，勾选「使用 C++ 的桌面开发」工作负载 | 默认 |
| Qt 6 | 6.4+，MSVC 2022 64-bit 套件 | `C:\Qt\6.8.3\msvc2022_64` |
| CMake | 3.22+ | Qt 安装器自带 |

> **可选**：OpenSSL x64（启用 SIP over TLS），从 https://slproweb.com/products/Win32OpenSSL.html 下载安装到默认路径 `C:\Program Files\OpenSSL-Win64`

#### 第二步：编译 PJSIP 及其依赖

在 **CMD**（非 PowerShell）中执行：

```bat
cd third_party\pjsip
build_pjsip_windows.bat
```

脚本会自动完成以下工作（无需手动下载）：

| 组件 | 版本 | 产物路径 |
|------|------|----------|
| PJSIP | 2.17 | `C:\pjsip\include`、`C:\pjsip\lib` |
| FFmpeg | 8.1 shared | `C:\ffmpeg`（含 .lib 和 .dll） |
| bcg729 | 1.1.1 | `C:\pjsip\lib\bcg729.lib` |
| Opus | 1.4 | `C:\pjsip\lib\opus.lib` |

编译产物布局：

```
C:\pjsip
├── include\    PJSIP + bcg729 头文件
├── lib\        静态库（pjsua2.lib、bcg729.lib、opus.lib 等）
└── dll\        运行时 DLL（FFmpeg），部署时复制到 exe 同目录
```

#### 第三步：构建并运行应用

```bat
set QTDIR=C:\Qt\6.8.3\msvc2022_64
run.bat build
```

`run.bat build` 会：
1. 停止正在运行的实例
2. CMake 配置（`-DPJSIP_ROOT=C:\pjsip` + Qt 前缀）
3. MSBuild 增量编译 Release x64
4. `windeployqt6` 部署 Qt 运行时 DLL
5. 复制 FFmpeg DLL 到 exe 同目录
6. 启动应用

#### 产物部署

`build\Release\Voice9Phone.exe` 及其同目录 DLL 即为可分发产物，
整个 `build\Release` 文件夹复制到目标机器即可运行（无需安装任何运行时）。

#### 构建安装包（可选）

与 macOS 的 `package_macos.sh` 对应，Windows 使用 `package_windows.bat`：

1. 下载安装 [Inno Setup 6](https://jrsoftware.org/isdl.php)
2. 运行：

```bat
package_windows.bat [版本号]
```

流程与 macOS 一致：Release 构建 → 部署 Qt/FFmpeg 运行时 → 生成安装包。

产物位于 `dist\Voice9Phone-<版本>-x64.exe`（与 macOS DMG 输出目录一致）。

#### 常见问题

| 问题 | 解决方案 |
|------|----------|
| `PJSIP root` 找不到头文件 | 确认 `C:\pjsip\include\pjsua2.hpp` 存在，先完成第二步 |
| `LNK1104 无法打开文件 ws2_32.lib` | Visual Studio 未安装「使用 C++ 的桌面开发」工作负载 |
| 运行时提示缺少 DLL | 确认 `windeployqt6` 执行成功，FFmpeg DLL 已复制 |
| 音频/视频设备为空 | Windows 设置 → 隐私 → 麦克风/相机，允许桌面应用访问 |

## 项目结构

```
voice9-phone/
├── CMakeLists.txt          # 构建配置
├── src/
│   ├── main.cpp            # 应用入口
│   ├── app/                # 应用初始化（PJSIP mainThreadOnly + 事件轮询）
│   ├── sip/                # SIP 协议层
│   │   ├── SipEndpoint     # PJSIP 端点：传输层、NOTIFY 拦截模块
│   │   ├── SipAccount      # 账号注册（绑定 UDP/TCP 传输层）
│   │   ├── SipCall         # 单路呼叫：状态、计时、媒体、转接/忙转、音频统计
│   │   └── CallManager     # 呼叫管理：呼入呼出、自动应答、历史记录
│   ├── media/              # 音视频设备管理
│   ├── net/                # 本地 HTTP API 服务（ApiServer，5070 端口）
│   ├── ui/                 # QML 界面与数据模型
│   ├── config/             # 配置管理（QSettings 持久化）
│   └── utils/              # 工具类（日志、存储目录管理等）
├── resources/              # 资源文件（铃声、图标、翻译）
└── third_party/pjsip/      # PJSIP 编译脚本与安装目录
```

## 技术要点

- **PJSIP 与 Qt 事件循环集成**：启用 `mainThreadOnly`，用轮询驱动
  `libHandleEvents` 与通话计时，避免跨线程回调崩溃和计时器失效
- **NOTIFY 拦截**：注册自定义 `pjsip_module`（优先级
  `PJSIP_MOD_PRIORITY_TSX_LAYER + 1`），拦截 dialog 内无订阅的 NOTIFY
  并回 200 OK，避免协议栈默认回 500
- **传输层绑定**：TCP 注册时通过 `AccountConfig.sipConfig.transportId`
  绑定 TCP 传输，确保 BYE 等对话内请求从原对话连接发出，
  兼容按 RFC 5626 outbound flow 校验的 SBC
- **NAT 穿透策略（关闭客户端自穿透）**：PJSIP 默认会从注册响应学到公网映射后
  自行把 Via/Contact 改写为公网地址，并附加 `;ob`（RFC 5626 outbound）与空值 `;alias`，
  这会使服务端（Kamailio）的 NAT 检测全部失效、信令转发路径异常。
  本项目显式关闭 `natConfig.contactRewriteUse` / `viaRewriteUse` / `sipOutboundUse`
  及 `pjsip_cfg()->endpt.req_has_via_alias`，Via/Contact 保持私网地址，
  NAT 处理统一交给服务端
- **认证凭据预发**：重编 PJSIP 时启用 `PJSIP_AUTH_HEADER_CACHING` /
  `PJSIP_AUTH_AUTO_SEND_NEXT`（应用侧 CMake 同步定义，避免条件编译导致的
  结构体 ABI 不一致），同一认证会话内后续请求主动携带 Authorization，
  减少通话中的多余 401 挑战交互
- **自定义头解析**：来电时从 INVITE 原始消息提取 `V9-CALL-ID` 头
  （`SipEndpoint::headerValueFromRxData`），用于录音文件命名
- **存储管理**：`StorageManager` 统一管理日志/录音目录与按保留天数清理，
  日志 `~/Documents/voice9-phone/logs/`，录音 `~/Documents/voice9-phone/record/`
- **随机本地端口**：SIP 传输层不使用固定 5060，每次启动在 10000~19999 随机选端口，
  `transportCreate` 失败时换新端口重试，实际绑定端口可通过 `/api/status` 查询
- **内置 HTTP API**：`ApiServer`（QTcpServer）提供 register/unregister/invite/answer/hangup/status 六个 JSON 接口，
  支持多账号管理（通过 `account_id` 区分），复用 `AccountManager` / `CallManager` 既有链路，不另起线程
- **动态编解码器管理**：`SipCall` 类提供 `saveVideoCodecPriorities()` / `disableVideoCodecs()` /
  `restoreVideoCodecPriorities()` 三个方法，音频通话时临时禁用视频编解码器（H.264/VP8/VP9），
  确保 SDP 不包含视频 codec，与纯音频终端兼容；通话发起后立即恢复原始优先级，不影响后续视频通话
- **跨平台启动脚本**：`run.sh`（macOS/Linux）和 `run.bat`（Windows）提供统一的启动、构建、重启、清理、状态查询功能，
  自动处理进程管理和增量构建，避免手动操作 CMake
