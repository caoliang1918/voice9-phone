#pragma once

#include <QString>
#include <QStringList>

/**
 * @brief 极简二维码（QR Code）编码器
 *
 * 仅实现本项目所需的子集：
 * - 字节模式（Byte mode，可编码任意 ASCII/UTF-8 文本）
 * - 纠错等级 M（Medium）
 * - 自动版本选择（Version 1..10，足以容纳机器码等短文本）
 * - 8 种掩码中按惩罚分自动挑选最优掩码
 *
 * 不依赖任何第三方库，算法遵循 ISO/IEC 18004。
 */
namespace QrCode {

/**
 * @brief 将文本编码为二维码点阵
 *
 * @param text 待编码文本（如机器码 "4CB2-F5D6-E8FF-EE20"）
 * @return 每行一个字符串，字符 '1' 表示深色模块、'0' 表示浅色模块；
 *         列表长度即点阵边长。文本过长或编码失败时返回空列表。
 */
QStringList encode(const QString& text);

} // namespace QrCode
