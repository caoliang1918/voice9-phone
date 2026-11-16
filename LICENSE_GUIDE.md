# Voice9 Phone 授权系统使用指南

## 概述

Voice9 Phone 采用基于硬件指纹的单机离线授权系统，支持通过激活码方式进行授权，适用于纯内网环境。

## 授权等级

### 基础版 (Basic)
- 基本拨打/接听 SIP 通话
- 1 个 SIP 账号
- 基本 DTMF 功能
- **不支持**：通话录音、视频通话、多账号、G729/H264 编解码器

### 专业版 (Pro)
- 包含基础版全部功能
- 多 SIP 账号（最多 32 个）
- 通话录音（单声道/立体声）
- 视频通话
- G729 音频编解码器
- H264 视频编解码器
- 全部高级功能

## 使用流程

### 1. 获取机器码

在用户的电脑上运行 Voice9 Phone，进入 **设置 → License** 分区，可以看到本机的机器码（格式：`XXXX-XXXX-XXXX-XXXX`）。

点击"复制"按钮将机器码复制下来，通过电话、微信或邮件告知管理员。

### 2. 生成激活码（管理员操作）

管理员使用 `license_tool` 命令行工具生成激活码：

```bash
# 生成 365 天的专业版授权
./license_tool --machine-id=ABCD-1234-EFGH-5678 --days=365 --tier=pro

# 或指定到期日期
./license_tool --machine-id=ABCD-1234-EFGH-5678 --expire=2027-12-31 --tier=pro

# 生成基础版授权
./license_tool --machine-id=ABCD-1234-EFGH-5678 --days=365 --tier=basic
```

工具会输出格式化的激活码，类似：
```
V9AA-AAAA-BBBB-CCCC-DDDD
EEEE-FFFF-GGGG-HHHH-IIII
JJJJ-KKKK
```

将激活码复制给用户。

### 3. 激活软件（用户操作）

用户在 Voice9 Phone 中：
1. 进入 **设置 → License** 分区
2. 点击"Activate"或"Update License"按钮
3. 在弹出的对话框中粘贴激活码（支持多行格式，会自动去除空格和连字符）
4. 点击"确定"完成激活

激活成功后，软件会立即解锁对应等级的功能。

### 4. 查看授权状态

在 **设置 → License** 分区可以看到：
- 当前授权状态（未授权/已授权/已过期）
- 授权等级（Basic/Pro）
- 到期日期
- 本机机器码

### 5. 反激活

如需更换机器或重新授权，可以点击"Deactivate"按钮清除当前授权。

## 授权到期处理

### 到期前
软件会在状态栏显示橙色警告条："License expired — some features are limited"

### 到期后
- 软件进入**降级模式**
- 保留基本通话功能（拨打/接听）
- 高级功能被禁用（录音、视频、多账号等）
- 设置页显示红色过期提示

### 续期
用户联系管理员获取新的激活码，按上述步骤重新激活即可。

## 技术细节

### 机器码生成
机器码基于以下硬件信息生成（SHA-256 哈希）：
- MAC 地址
- 主机名
- 磁盘序列号（macOS: IOPlatformSerialNumber, Windows: Volume Serial）

同一台机器每次生成的机器码一致，不同机器几乎不可能相同。

### 激活码格式
激活码是 Base64 编码的 JSON 数据，包含：
- machineId: 目标机器码
- issueDate: 签发日期
- expireDate: 到期日期
- tier: 授权等级
- signature: HMAC-SHA256 签名

### 安全性
- 激活码包含数字签名，防止篡改
- 绑定机器码，防止跨机器使用
- 签名密钥硬编码在源码中（闭源商业软件可接受）

## 编译授权工具

```bash
cd tools
mkdir build && cd build
cmake ..
make
```

生成的 `license_tool` 可执行文件可分发给管理员使用。

## 文件位置

- 授权信息存储：`~/Documents/voice9-phone/license/license.json`
- 日志文件：`~/Documents/voice9-phone/logs/`

## 常见问题

### Q: 更换电脑后授权还能用吗？
A: 不能。授权绑定到特定机器的硬件指纹，更换电脑需要重新获取激活码。

### Q: 可以修改系统时间来延长授权吗？
A: 授权到期时间由激活码签名保护，修改系统时间可能导致验证失败。

### Q: 授权过期后还能打电话吗？
A: 可以。过期后进入降级模式，保留基本通话功能，但高级功能（录音、视频等）被禁用。

### Q: 如何查看当前授权状态？
A: 设置 → License 分区会显示详细的授权信息和状态。

## 联系支持

如有授权相关问题，请联系软件供应商或系统管理员。
