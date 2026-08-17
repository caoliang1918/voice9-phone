#pragma once

/**
 * @brief pjsua2 命名空间兼容头
 *
 * 从 PJSIP 2.14 开始，pjsua2 C++ API 已从独立的 pjsua2 命名空间
 * 合并进 pj 命名空间。此头文件提供命名空间别名，
 * 使项目代码可继续使用 pjsua2:: 前缀。
 */

#include <pjsua2.hpp>

namespace pjsua2 = pj;
