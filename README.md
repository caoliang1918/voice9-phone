# Voice9 Phone

基于 Qt 6 + PJSIP 的跨平台桌面 SIP 音视频电话客户端。

## 功能特性

### 基础呼叫

- SIP 注册/注销（支持 UDP / TCP 传输，账号绑定传输层，保证对话内请求与注册走同一条连接）
- 拨打/接听语音、视频通话
- 来电振铃（本地铃声播放）与来电视窗
- 向主叫回送 `180 Ringing`
- 通话计时（状态栏实时显示）
- 呼叫转接（盲转）、通话保持/恢复
- 音频/视频静音
- DTMF 信号发送（RFC 2833）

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

### 日志与存储

- 日志按天生成文件：`~/Documents/voice9-phone/logs/20260818.log`
- 日志默认保留最近 5 天，运行中每分钟检测日期切换并清理过期文件
- 收到的 SIP 请求打印日志：INVITE 打印完整消息（含 SDP），BYE/ACK/CANCEL 等打印请求摘要

### 数据与配置

- 通话记录（来电/去电/时长，持久化存储）
- 联系人管理
- SIP 账号、传输方式、编解码开关、音视频设备等设置持久化
- 音频编解码：G.711（PCMA/PCMU）/ G.729（bcg729）
- 视频编解码：H.264

### 界面

- QML 实现：拨号盘、通话界面（含状态栏、操作按钮、视频预览）、
  通话记录、联系人、设置五个视图
- 通话界面为 Linphone 风格深色设计：顶部计时徽标、中间头像/联系人信息、
  底部圆形操作按钮（静音/扬声器/视频/保持/挂断）、来电接听/拒绝、
  更多菜单（转接、DTMF）
- 状态栏右上角显示当前注册账号（SIP URI）
- 注册/注销合并为单个切换按钮（按状态显示 Register / Registering... / Unregister / Re-register）

## 系统要求

- Qt 6.4+
- CMake 3.22+
- PJSIP 2.14+
- FFmpeg 5.0+
- macOS 12+ / Windows 10+

## 编译步骤

### macOS

```bash
# 1. 安装依赖
brew install qt@6 ffmpeg bcg729

# 2. 编译 PJSIP
cd third_party/pjsip
chmod +x build_pjsip_macos.sh
./build_pjsip_macos.sh

# 3. 编译项目
mkdir build && cd build
cmake .. -DCMAKE_PREFIX_PATH=$(brew --prefix qt@6)
make -j$(sysctl -n hw.ncpu)

# 4. 运行
open Voice9Phone.app
```

### Windows

```powershell
# 1. 安装依赖 (使用 vcpkg)
vcpkg install qt6-base qt6-declarative qt6-multimedia ffmpeg

# 2. 编译 PJSIP (使用 MSVC)
# 参考 PJSIP 官方文档

# 3. 编译项目
mkdir build && cd build
cmake .. -DCMAKE_TOOLCHAIN_FILE=[vcpkg-root]/scripts/buildsystems/vcpkg.cmake
cmake --build . --config Release

# 4. 运行
Release\Voice9Phone.exe
```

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
│   │   ├── SipCall         # 单路呼叫：状态、计时、媒体、转接
│   │   └── CallManager     # 呼叫管理：呼入呼出、自动应答、历史记录
│   ├── media/              # 音视频设备管理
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
- **自定义头解析**：来电时从 INVITE 原始消息提取 `V9-CALL-ID` 头
  （`SipEndpoint::headerValueFromRxData`），用于录音文件命名
- **存储管理**：`StorageManager` 统一管理日志/录音目录与按保留天数清理，
  日志 `~/Documents/voice9-phone/logs/`，录音 `~/Documents/voice9-phone/record/`
