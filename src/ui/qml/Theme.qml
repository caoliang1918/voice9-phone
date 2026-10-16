pragma Singleton
import QtQuick

// 全局浅色主题单例：集中管理所有界面颜色。
// 界面文件通过 `import Voice9Phone` 引入后直接以 Theme.xxx 引用。
// 注意：属性名不能以 on + 大写字母开头（QML 会视为信号处理器）。
QtObject {
    // ── 品牌 / 强调 ──
    readonly property color accent: "#0D9488"          // 青绿主强调（选中/焦点/主按钮）
    readonly property color accentPressed: "#0F766E"   // 强调色按下态
    readonly property color accentSoft: "#CCFBF1"      // 强调色浅底（选中项、头像底）
    readonly property color accentText: "#FFFFFF"      // 强调色上的文字

    // ── 语义色 ──
    readonly property color success: "#16A34A"         // 接通 / 在线
    readonly property color successPressed: "#15803D"
    readonly property color successSoft: "#DCFCE7"
    readonly property color danger: "#DC2626"          // 挂断 / 错误
    readonly property color dangerPressed: "#B91C1C"
    readonly property color dangerSoft: "#FEE2E2"
    readonly property color warning: "#D97706"         // 警告

    // ── 侧边栏 ──
    readonly property color sidebar: "#FFFFFF"
    readonly property color sidebarHover: "#F1F5F9"
    readonly property color sidebarIconInactive: "#64748B"
    readonly property color sidebarIconActive: "#0D9488"

    // ── 表面 / 背景 ──
    readonly property color contentBg: "#F8FAFC"       // 内容区背景
    readonly property color card: "#FFFFFF"            // 卡片
    readonly property color cardHover: "#F1F5F9"       // 卡片悬停
    readonly property color inputBg: "#FFFFFF"         // 输入框底
    readonly property color divider: "#E2E8F0"         // 分割线 / 卡片描边
    readonly property color border: "#CBD5E1"          // 输入框边框

    // ── 文字 ──
    readonly property color textPrimary: "#0F172A"
    readonly property color textSecondary: "#64748B"
    readonly property color textMuted: "#94A3B8"

    // ── 通话界面（通话页保持深色，与来电/通话场景惯例一致）──
    readonly property color callGradientTop: "#1F2937"
    readonly property color callGradientMid: "#151E2E"
    readonly property color callGradientBottom: "#0B1220"
    readonly property color callPanelBg: "#F21E293B"   // 半透明面板底
    readonly property color callButtonBg: "#334155"    // 通话操作按钮底
    readonly property color overlayDim: "#99000000"    // 遮罩
}
