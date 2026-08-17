# Voice9 Phone

基于 Qt 6 + PJSIP 的跨平台桌面 SIP 音视频电话客户端。

## 功能特性

- SIP 注册/注销
- 语音/视频通话
- 呼叫转接（盲转）
- 通话保持/恢复
- 音频/视频静音
- 自动应答
- 通话记录
- 联系人管理
- G.729 / G.711 音频编解码
- H.264 视频编解码
- DTMF 信号发送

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
│   ├── app/                # 应用初始化
│   ├── sip/                # SIP 协议层
│   ├── media/              # 音视频设备管理
│   ├── ui/                 # QML 界面
│   ├── config/             # 配置管理
│   └── utils/              # 工具类
├── resources/              # 资源文件
└── third_party/pjsip/      # PJSIP 编译脚本
```

## 许可证

本项目使用 MIT 许可证。
G.729 编解码器使用 bcg729 开源实现，请确认商用许可合规性。
