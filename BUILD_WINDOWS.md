# Voice9 Phone — Windows 构建指南

本文档说明如何在 Windows 10/11 上从源码构建 Voice9 Phone(x64)。
macOS 构建请参考项目根目录的 `README.md` 与 `run.sh`。

## 1. 环境要求

| 组件 | 要求 | 说明 |
|------|------|------|
| Windows | 10/11 x64 | 自带 `curl.exe` / `tar.exe` |
| Visual Studio | 2022(含"使用 C++ 的桌面开发"工作负载) | 提供 MSVC 工具链与 MSBuild |
| Qt | 6.4+(MSVC 2022 64-bit 套件) | 例如 `C:\Qt\6.8.3\msvc2022_64` |
| CMake | 3.22+ | Qt 安装包自带,或单独安装 |
| OpenSSL(可选) | Win64 OpenSSL v3 | 启用 TLS 传输时必需,见下文 |
| Git(可选) | 任意版本 | 仅拉取源码用,也可直接复制仓库 |

## 2. 编译 PJSIP

PJSIP 需要在 Windows 上重新编译(与 macOS 版相同的 2.14.1 源码、
相同的 `config_site.h` 配置:视频 + FFmpeg H.264 + ICE/TURN + 认证预发)。

在 **CMD** 中执行:

```bat
cd third_party\pjsip
build_pjsip_windows.bat
```

脚本会自动完成:

1. 定位 MSBuild(通过 vswhere)
2. 下载 PJSIP 2.14.1 源码到 `C:\pjproject-2.14.1`
3. 下载 FFmpeg 5.1(LTS)shared 开发包到 `C:\ffmpeg`
   (PJSIP 2.14.1 调用 `avcodec_close`,必须使用 5.x,不能用 6+)
4. 探测 OpenSSL(默认查找 `C:\Program Files\OpenSSL-Win64` 等路径;
   未找到则跳过 TLS 支持,或手动设置环境变量 `OPENSSL_DIR`)
5. 生成 `config_site.h` 与 `Directory.Build.props`(注入 FFmpeg/OpenSSL 路径)
6. MSBuild 编译 `pjproject-vs14.sln`(Release x64)
7. 收集产物到 `C:\pjsip`:

```
C:\pjsip
├── include\    PJSIP 头文件
├── lib\        静态库(pjsua2.lib、pjsip.lib、...、ssl.lib、crypto.lib)
└── dll\        运行时 DLL(ffmpeg、openssl),部署时复制到 exe 同目录
```

### OpenSSL(可选但建议)

TLS 注册(SIP over TLS)需要 OpenSSL。下载 Win64 OpenSSL v3 安装包:

- https://slproweb.com/products/Win32OpenSSL.html

安装到默认路径(`C:\Program Files\OpenSSL-Win64`)后重新运行编译脚本即可。

### 编解码器说明(与 macOS 版的差异)

| 编解码器 | macOS 版 | Windows 版(默认) |
|----------|----------|------------------|
| G.711 / G.722 / iLBC / GSM / 内置 Speex | ✅ | ✅ |
| H.264(FFmpeg) | ✅ | ✅ |
| G.729(bcg729) | ✅ | ❌(需外部库) |
| Opus | ✅ | ❌(需外部库) |

如需在 Windows 上启用 G.729 / Opus:
通过 vcpkg 安装 `bcg729`、`opus` 后将 `.lib` 复制到 `C:\pjsip\lib`,
并在脚本第 5 步生成的 `config_site.h` 中取消对应注释后重新编译
(编辑 `C:\pjproject-2.14.1\pjlib\include\pj\config_site.h`)。

## 3. 构建应用

```bat
REM 设置 Qt 路径(或让脚本从 PATH 中自动探测 windeployqt)
set QTDIR=C:\Qt\6.8.3\msvc2022_64

run.bat build
```

`run.bat build` 会:

1. 停止正在运行的实例
2. CMake 配置(自动带上 `-DPJSIP_ROOT=C:\pjsip` 与 Qt 前缀)
3. MSBuild 编译 Release x64(日志写入 `build\build.log`,失败时显示末尾 30 行)
4. `windeployqt` 部署 Qt 运行时 DLL
5. 复制 `C:\pjsip\dll\*.dll`(FFmpeg/OpenSSL)到 exe 同目录
6. 启动应用

其他命令: `run.bat restart`(重启)、`run.bat clean`(清理)、`run.bat status`(状态)。

## 4. 产物部署

`build\Release\Voice9Phone.exe` 及其同目录 DLL 即为可分发产物,
整个 `build\Release` 文件夹复制到目标机器即可运行。

数据存储位置(与 macOS 版一致,路径在用户目录下):

- 日志:`%USERPROFILE%\Documents\voice9-phone\logs\`
- 录音:`%USERPROFILE%\Documents\voice9-phone\record\`

## 5. 常见问题

### 构建失败:`PJSIP root` 找不到头文件
确认 `C:\pjsip\include\pjsua2.hpp` 存在。若 PJSIP 编译脚本未执行或失败,
先完成第 2 步。

### 链接错误:`LNK1104 无法打开文件 ws2_32.lib`
MSVC 的 Windows SDK 库未找到,确认 Visual Studio 安装了
"使用 C++ 的桌面开发"工作负载,并在 Developer 环境或已配置的 CMD 中执行。

### 运行时提示缺少 DLL
- Qt DLL:确认 `windeployqt` 执行成功(`build\build.log` 末尾无报错)
- FFmpeg/OpenSSL DLL:确认 `C:\pjsip\dll\*.dll` 已复制到 exe 目录

### 音频/视频设备枚举为空
Windows 摄像头/麦克风权限:设置 → 隐私 → 麦克风/相机,允许桌面应用访问。

### 想调试构建错误
直接打开 `build` 目录用 Visual Studio 构建,或用
`cmake --build build --config Debug` 构建 Debug 版本。
