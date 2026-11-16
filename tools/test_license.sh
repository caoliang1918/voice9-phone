#!/bin/bash
# 这是一个示例脚本，展示如何使用 license_tool

# 假设机器码为 ABCD-1234-EFGH-5678
MACHINE_ID="ABCD-1234-EFGH-5678"

# 生成 365 天的 pro 授权
echo "生成 365 天的专业版授权..."
./license_tool --machine-id=$MACHINE_ID --days=365 --tier=pro

echo ""
echo "生成到 2027-12-31 的基础版授权..."
./license_tool --machine-id=$MACHINE_ID --expire=2027-12-31 --tier=basic
