pragma Singleton
import QtQuick

// AgvUiKit 共享视觉令牌 · Instrument UI v2
// AgvStudio 与所有 AgvToolbox 工具面板共用这一份事实源。
// 颜色令牌与 docs/design/agv-studio-impact.html 的 CSS 变量一一对应。
QtObject {
    id: theme

    property bool dark: true

    // ---------- 仪器舱底色 ----------
    readonly property color bgBody: dark ? "#060C11" : "#E6ECEF"
    readonly property color bgApp: dark ? "#0B141A" : "#F2F6F7"
    readonly property color bgPanel: dark ? "#101C24" : "#FFFFFF"
    readonly property color bgSubtle: dark ? "#15242E" : "#EEF4F4"
    readonly property color bgCanvas: dark ? "#081219" : "#F6FAFA"
    readonly property color bgInput: dark ? "#14232D" : "#FFFFFF"
    readonly property color bgHover: dark ? Qt.rgba(45 / 255, 226 / 255, 230 / 255, 0.08) : Qt.rgba(10 / 255, 120 / 255, 128 / 255, 0.07)
    readonly property color bgSelected: dark ? Qt.rgba(45 / 255, 226 / 255, 230 / 255, 0.14) : Qt.rgba(10 / 255, 120 / 255, 128 / 255, 0.12)

    // ---------- 文字 ----------
    readonly property color fgStrong: dark ? "#F2FBFC" : "#0A1E26"
    readonly property color fgBase: dark ? "#D5E7EB" : "#1D3943"
    readonly property color fgMuted: dark ? "#96B3BC" : "#56727C"
    readonly property color fgFaint: dark ? "#65828C" : "#8AA3AB"
    readonly property color fgOnPrimary: dark ? "#042024" : "#FFFFFF"
    readonly property color fgOnSignal: dark ? "#2A0C07" : "#FFFFFF"

    // ---------- 描边 ----------
    readonly property color strokeSubtle: dark ? "#1C2E38" : "#E2EAEB"
    readonly property color strokeBase: dark ? "#29424E" : "#CDDADC"
    readonly property color strokeStrong: dark ? "#3B5B68" : "#A9C0C5"
    readonly property color strokeFocus: dark ? "#2DE2E6" : "#0E7C86"

    // ---------- 三色信号系统 ----------
    readonly property color brand: dark ? "#2DE2E6" : "#0E7C86"
    readonly property color brandHover: dark ? "#63EDF0" : "#0A666F"
    readonly property color brandActive: dark ? "#9CF8F9" : "#08545C"
    readonly property color brandTint: dark ? Qt.rgba(45 / 255, 226 / 255, 230 / 255, 0.12) : "#E4F2F2"
    readonly property color brandInk: dark ? "#8DEFF1" : "#0A5D66"
    readonly property color accent: dark ? "#9B8CFF" : "#6554D9"
    readonly property color accentTint: dark ? Qt.rgba(155 / 255, 140 / 255, 255 / 255, 0.14) : "#EFEDFF"
    readonly property color success: dark ? "#3EE6A8" : "#127A54"
    readonly property color successTint: dark ? Qt.rgba(62 / 255, 230 / 255, 168 / 255, 0.13) : "#E6F4EE"
    readonly property color danger: dark ? "#FF5C47" : "#C9301E"
    readonly property color dangerTint: dark ? Qt.rgba(255 / 255, 92 / 255, 71 / 255, 0.14) : "#FCECE9"
    readonly property color warning: dark ? "#FFC25C" : "#B87618"
    readonly property color selection: dark ? "#FFC53D" : "#B87400"
    readonly property color selectionTint: dark ? Qt.rgba(255 / 255, 197 / 255, 61 / 255, 0.12) : Qt.rgba(184 / 255, 116 / 255, 0 / 255, 0.10)
    readonly property color warningTint: dark ? Qt.rgba(255 / 255, 194 / 255, 92 / 255, 0.13) : "#FDF3E3"

    // ---------- 取景器 ----------
    readonly property color viewport: dark ? "#040A0E" : "#0D171B"
    readonly property color viewportGrid: dark ? "#13252E" : "#1B2C33"
    readonly property color viewportFg: dark ? "#9FC0C6" : "#9CBFC3"
    readonly property color viewportAccent: dark ? "#2DE2E6" : "#3FC2C8"
    readonly property color viewportDanger: dark ? "#FF5C47" : "#FF6A52"

    // ---------- 工具类型编码 ----------
    readonly property color typeCapture: dark ? "#2DE2E6" : "#0E7C86"
    readonly property color typeLocate: dark ? "#9B8CFF" : "#6554D9"
    readonly property color typeMeasure: dark ? "#5AA9FF" : "#2D6FC4"
    readonly property color typeDefect: dark ? "#FF5C47" : "#C9301E"
    readonly property color typeOcr: dark ? "#3EE6A8" : "#127A54"
    readonly property color typeLogic: dark ? "#8FB0B4" : "#54707A"
    readonly property color typeOutput: dark ? "#FFC25C" : "#B87618"

    // ---------- 字体 ----------
    // 设计稿使用 IBM Plex 系列；本机未安装时按 CSS 回退栈落到系统字体。
    readonly property string fontUi: "Microsoft YaHei UI"
    readonly property string fontDisplay: "Arial"
    readonly property string fontMono: "Consolas"

    readonly property int fs2xs: 10
    readonly property int fsXs: 11
    readonly property int fsSm: 12
    readonly property int fsMd: 13
    readonly property int fsLg: 15
    readonly property int fsXl: 19
    readonly property int fs2xl: 30

    readonly property int sp1: 4
    readonly property int sp2: 8
    readonly property int sp3: 12
    readonly property int sp4: 16
    readonly property int sp5: 20
    readonly property int sp6: 24

    readonly property int rSm: 4
    readonly property int rMd: 6
    readonly property int rLg: 10
    readonly property int rPanel: 14
    readonly property int rPill: 999

    readonly property int tFast: 120
    readonly property int tBase: 220

    // 画布尺寸与节点尺寸：与设计稿保持同一坐标系，保证默认 6 节点布局一致。
    readonly property int canvasWidth: 760
    readonly property int canvasHeight: 340
    readonly property int nodeWidth: 132
    readonly property int nodeHeaderHeight: 36
    readonly property int nodePinPad: 4
    readonly property int nodePinRowHeight: 18
    readonly property int nodeHeight: 62

    function pinNodeHeight(rowCount) {
        return nodeHeaderHeight + nodePinPad * 2 + Math.max(1, rowCount) * nodePinRowHeight
    }

    function typeColor(type) {
        switch(type){
        case "capture": return typeCapture
        case "locate": return typeLocate
        case "measure": return typeMeasure
        case "defect": return typeDefect
        case "ocr": return typeOcr
        case "logic": return typeLogic
        case "output": return typeOutput
        }
        return brand
    }

    function alpha(c, a) {
        return Qt.rgba(c.r, c.g, c.b, a)
    }
}
