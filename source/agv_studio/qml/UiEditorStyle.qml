pragma Singleton
import QtQuick

// 用户界面编辑面板样式令牌 · Instrument UI v2 的界面编辑扩展。
// 颜色、字号、间距保持与 Theme.qml 同源；运行画面（被编辑的 HMI 画布）使用独立色板，
// 以便与外壳深浅主题解耦，忠实还原 CKVisionBuilder 2.4 的运行画面效果。
QtObject {
    id: style

    // ---------- 结构尺寸（对应原型效果图的精确测量） ----------
    readonly property int headHeight: 42
    readonly property int toolbarHeight: 50
    readonly property int canvasBarHeight: 34
    readonly property int canvasFootHeight: 30
    readonly property int inspectorWidth: 326
    readonly property int screenWidth: 900
    readonly property int screenHeight: 536
    readonly property int gridSize: 16
    readonly property int handleSize: 8
    readonly property int dialogWidth: 430
    readonly property int dialogHeadHeight: 44
    readonly property int dialogFootHeight: 54
    readonly property int fieldRowHeight: 34
    readonly property int labelWidth: 92

    // ---------- 运行画面色板（被编辑的 HMI 界面） ----------
    readonly property color screenLightBg: "#F3F5F6"
    readonly property color screenDarkBg: "#0B1820"
    readonly property color screenLightDot: Qt.rgba(80 / 255, 100 / 255, 110 / 255, 0.22)
    readonly property color screenDarkDot: Qt.rgba(150 / 255, 190 / 255, 200 / 255, 0.18)
    readonly property color hmiAccentBar: "#0D4C8B"
    readonly property color hmiBlue: "#0000FF"
    readonly property color hmiGreen: "#00E000"
    readonly property color hmiRed: "#FF2020"
    readonly property color hmiButtonBg: "#D9EFC0"
    readonly property color hmiButtonRun: "#F7D58B"
    readonly property color hmiGroupBg: "#D6E9F8"
    readonly property color hmiCaptionBlue: "#66B3FF"
    readonly property color hmiImageBg: "#182A36"
    readonly property color hmiGraphic: "#3EE6A8"

    // ---------- 字体族 ----------
    readonly property var fontNames: ["Microsoft YaHei UI", "黑体", "Arial", "Consolas"]
    readonly property var imageSources: [qsTr("Task1.Capture Image"), qsTr("Task2.Template Image"), qsTr("Task3.Locate Image")]
    readonly property var colorEncodings: [qsTr("Grayscale"), qsTr("Pseudo Color"), qsTr("Thermal")]
    readonly property var flowNames: ["Task1", "Task2", "Task3"]

    /// @brief 控件类型元数据：标题、短标、图标、手册节号。
    function controlMeta(type) {
        switch(type) {
        case "image": return { title: qsTr("Image Settings"), tag: "IMAGE", icon: "image", sec: "IMAGE · 2.4.1.1" }
        case "image3d": return { title: qsTr("3D Display Settings"), tag: "3D", icon: "layers", sec: "3D SURFACE · 2.4.1.7" }
        case "startButton": return { title: qsTr("Start Button Settings"), tag: "START", icon: "play", sec: "START · 2.4.1.8" }
        case "messageButton": return { title: qsTr("Message Button Settings"), tag: "MESSAGE", icon: "output", sec: "MESSAGE · 2.4.1.2" }
        case "toolButton": return { title: qsTr("Tool Button Settings"), tag: "TOOL BTN", icon: "locate", sec: "TOOL BTN · 2.4.1.3" }
        case "numberText": return { title: qsTr("Numeric Text Settings"), tag: "NUMBER", icon: "measure", sec: "NUMBER · 2.4.1.4" }
        case "statusText": return { title: qsTr("Status Text Settings"), tag: "STATUS", icon: "check", sec: "STATUS · 2.4.1.5" }
        case "group": return { title: qsTr("Group Settings"), tag: "GROUP", icon: "grid", sec: "GROUP · 2.4.1.6" }
        }
        return { title: qsTr("Control Settings"), tag: "CTRL", icon: "grid", sec: "CONTROL" }
    }

    /// @brief 工具栏按钮文案（英文源文 + qsTr）。
    function toolLabel(type) {
        switch(type) {
        case "image": return qsTr("Image")
        case "image3d": return qsTr("3D Image")
        case "startButton": return qsTr("Start Button")
        case "messageButton": return qsTr("Message Button")
        case "toolButton": return qsTr("Tool Button")
        case "numberText": return qsTr("Numeric Text")
        case "statusText": return qsTr("Status Text")
        case "group": return qsTr("Group")
        }
        return ""
    }

    /// @brief 新建控件的默认属性集。
    function defaultProps(type) {
        switch(type) {
        case "image": return { source: imageSources[0], encoding: colorEncodings[0], bg: hmiImageBg, graphic: hmiGraphic, hLine: true, vLine: true }
        case "image3d": return { surface: "<NULL>", rangeFrom: "0.000", rangeTo: "65535.000", axis: false }
        case "startButton": return { startText: qsTr("Run"), stopText: qsTr("Stop"), font: "Microsoft YaHei UI", size: 22, textColor: hmiRed, defaultColor: hmiButtonBg, runColor: hmiButtonRun, bevel: true }
        case "messageButton": return { text: qsTr("Trigger"), tip: "", flow: "Task1", msgIndex: 0, font: "黑体", size: 22, textColor: hmiBlue, defaultColor: "#E8D2B5", bevel: true, runtime: false, hideOperator: false }
        case "toolButton": return { text: qsTr("Parameters"), flow: "Task1", tool: "<NULL>", font: "黑体", size: 22, textColor: hmiBlue, defaultColor: "#B7CCE0", bevel: true, runtime: false, hideOperator: false }
        case "numberText": return { text: qsTr("Text"), format: "%f", link: "", hAlign: "left", vAlign: "center", font: "Microsoft YaHei UI", size: 20, color: hmiBlue, borderColor: "#2B6BC9", showBorder: false }
        case "statusText": return { okText: "OK", ngText: "NG", link: "", hAlign: "center", vAlign: "center", font: "Microsoft YaHei UI", size: 36, okColor: hmiGreen, ngColor: hmiRed }
        case "group": return { text: qsTr("Group"), font: "Microsoft YaHei UI", size: 20, color: hmiRed, bg: hmiAccentBar, fillBg: false }
        }
        return ({})
    }

    /// @brief 新建控件的默认尺寸。
    function defaultSize(type) {
        switch(type) {
        case "image": return Qt.size(240, 200)
        case "image3d": return Qt.size(220, 180)
        case "startButton": return Qt.size(160, 52)
        case "messageButton": return Qt.size(160, 52)
        case "toolButton": return Qt.size(160, 52)
        case "numberText": return Qt.size(240, 46)
        case "statusText": return Qt.size(140, 80)
        case "group": return Qt.size(220, 56)
        }
        return Qt.size(160, 48)
    }

    /// @brief 控件设置表单字段定义（对应手册 2.4.1.1–2.4.1.8）。
    function fieldRows(type) {
        switch(type) {
        case "image": return [
            { key: "source", label: qsTr("Display Image"), kind: "select", opts: imageSources, def: imageSources[0] },
            { key: "encoding", label: qsTr("Color Encoding"), kind: "select", opts: colorEncodings, def: colorEncodings[0], note: qsTr("8-bit images only") },
            { key: "bg", label: qsTr("Background Color"), kind: "color", def: hmiImageBg },
            { key: "graphic", label: qsTr("Graphic Color"), kind: "color", def: hmiGraphic },
            { kind: "checks", items: [
                { key: "hLine", label: qsTr("Show Horizontal Centerline"), def: true },
                { key: "vLine", label: qsTr("Show Vertical Centerline"), def: true }
            ]}
        ]
        case "image3d": return [
            { key: "surface", label: qsTr("Display Surface"), kind: "select", opts: ["<NULL>", "Surface_01", "Surface_02"], def: "<NULL>" },
            { key: "rangeFrom", label: qsTr("Height Range"), kind: "range", def: "0.000", defTo: "65535.000" },
            { kind: "checks", items: [{ key: "axis", label: qsTr("Show Axis"), def: false }] }
        ]
        case "startButton": return [
            { key: "startText", label: qsTr("Start Text"), kind: "text", def: qsTr("Run") },
            { key: "stopText", label: qsTr("Stop Text"), kind: "text", def: qsTr("Stop") },
            { key: "font", label: qsTr("Font Name"), kind: "select", opts: fontNames, def: "Microsoft YaHei UI" },
            { key: "size", label: qsTr("Font Size"), kind: "number", def: 120 },
            { key: "textColor", label: qsTr("Text Color"), kind: "color", def: hmiRed },
            { key: "defaultColor", label: qsTr("Default Color"), kind: "color", def: hmiButtonBg },
            { key: "runColor", label: qsTr("Running Color"), kind: "color", def: hmiButtonRun },
            { kind: "checks", items: [{ key: "bevel", label: qsTr("3D Border"), def: true }] }
        ]
        case "messageButton": return [
            { key: "text", label: qsTr("Display Text"), kind: "text", def: qsTr("Trigger") },
            { key: "tip", label: qsTr("Tip Text"), kind: "text", def: "" },
            { key: "flow", label: qsTr("Process"), kind: "select", opts: flowNames, def: "Task1" },
            { key: "msgIndex", label: qsTr("Message Index"), kind: "number", def: 0 },
            { key: "font", label: qsTr("Font Name"), kind: "select", opts: fontNames, def: "黑体" },
            { key: "size", label: qsTr("Font Size"), kind: "number", def: 120 },
            { key: "textColor", label: qsTr("Text Color"), kind: "color", def: hmiBlue },
            { key: "defaultColor", label: qsTr("Button Color"), kind: "color", def: "#E8D2B5" },
            { kind: "checks", items: [
                { key: "bevel", label: qsTr("3D Border"), def: true },
                { key: "runtime", label: qsTr("Enabled at Runtime"), def: false },
                { key: "hideOperator", label: qsTr("Hide from Operator"), def: false }
            ]}
        ]
        case "toolButton": return [
            { key: "text", label: qsTr("Display Text"), kind: "text", def: qsTr("Tool Button") },
            { key: "flow", label: qsTr("Process"), kind: "select", opts: flowNames, def: "Task1" },
            { key: "tool", label: qsTr("Tool Selection"), kind: "select", opts: ["<NULL>", "LOCATE_01", "MEASURE_03", "LOGIC_01"], def: "<NULL>" },
            { key: "font", label: qsTr("Font Name"), kind: "select", opts: fontNames, def: "黑体" },
            { key: "size", label: qsTr("Font Size"), kind: "number", def: 120 },
            { key: "textColor", label: qsTr("Text Color"), kind: "color", def: hmiBlue },
            { key: "defaultColor", label: qsTr("Button Color"), kind: "color", def: "#B7CCE0" },
            { kind: "checks", items: [
                { key: "bevel", label: qsTr("3D Border"), def: true },
                { key: "runtime", label: qsTr("Enabled at Runtime"), def: false },
                { key: "hideOperator", label: qsTr("Hide from Operator"), def: false }
            ]}
        ]
        case "numberText": return [
            { key: "text", label: qsTr("Display Text"), kind: "text", def: qsTr("Text") },
            { key: "format", label: qsTr("Format Text"), kind: "text", def: "%f", note: "%d / %f / %s", preview: "numberTextFormat" },
            { key: "link", label: qsTr("Data Link"), kind: "link", def: "" },
            { key: "hAlign", label: qsTr("Horizontal / Vertical"), kind: "align", def: "left", defTo: "center" },
            { key: "font", label: qsTr("Font Name"), kind: "select", opts: fontNames, def: "黑体" },
            { key: "size", label: qsTr("Font Size"), kind: "number", def: 120 },
            { key: "color", label: qsTr("Text Color"), kind: "color", def: hmiBlue },
            { key: "borderColor", label: qsTr("Border Color"), kind: "color", def: "#000000" },
            { kind: "checks", items: [{ key: "showBorder", label: qsTr("Show Border"), def: true }] }
        ]
        case "statusText": return [
            { key: "okText", label: qsTr("OK Text"), kind: "text", def: "OK" },
            { key: "ngText", label: qsTr("NG Text"), kind: "text", def: "NG" },
            { key: "link", label: qsTr("Status Link"), kind: "link", def: "" },
            { key: "hAlign", label: qsTr("Horizontal / Vertical"), kind: "align", def: "center", defTo: "center" },
            { key: "font", label: qsTr("Font Name"), kind: "select", opts: fontNames, def: "黑体" },
            { key: "size", label: qsTr("Font Size"), kind: "number", def: 300 },
            { key: "okColor", label: qsTr("OK Color"), kind: "color", def: hmiGreen },
            { key: "ngColor", label: qsTr("NG Color"), kind: "color", def: hmiRed }
        ]
        case "group": return [
            { key: "text", label: qsTr("Display Text"), kind: "text", def: qsTr("Group") },
            { key: "position", label: qsTr("Display Position"), kind: "fixed", def: qsTr("Top-Left (Fixed)") },
            { key: "font", label: qsTr("Font Name"), kind: "select", opts: fontNames, def: "黑体" },
            { key: "size", label: qsTr("Font Size"), kind: "number", def: 120 },
            { key: "color", label: qsTr("Text Color"), kind: "color", def: hmiBlue },
            { key: "bg", label: qsTr("Background Color"), kind: "color", def: hmiAccentBar },
            { kind: "checks", items: [{ key: "fillBg", label: qsTr("Fill Background"), def: false }] }
        ]
        }
        return []
    }

    /// @brief 对齐字符串映射到 Qt 对齐标志。
    function alignFlag(value, vertical) {
        if(vertical) {
            if(value === "top") return Qt.AlignTop
            if(value === "bottom") return Qt.AlignBottom
            return Qt.AlignVCenter
        }
        if(value === "left") return Qt.AlignLeft
        if(value === "right") return Qt.AlignRight
        return Qt.AlignHCenter
    }

    /// @brief 将 #RRGGBB 字符串解析为 color，非法值回退到品牌色。
    function parseColor(text, fallback) {
        if(typeof text === "string" && /^#([0-9a-fA-F]{6}|[0-9a-fA-F]{8})$/.test(text))
            return text
        return fallback
    }
}
