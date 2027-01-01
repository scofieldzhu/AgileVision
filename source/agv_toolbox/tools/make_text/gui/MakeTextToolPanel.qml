pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import AgvUiKit 1.0

// MakeTextTool 的 QML 配置面板：格式文本 / 数据列表（添加、删除、上移、下移）/ 写日志 / 生成结果。
// 交互依据《CKVisionBuilder 软件使用手册》9.16 生成文本（P158），配色与控件全部来自 AgvUiKit。
//
// 开发者接入契约（toolController 为 QObject，属性与方法名如下）：
//   read/write property string formatText          // 固定文本 + %d / %f / %s 占位符
//   read/write property string toolName            // 工具实例名（UTF-8，可输入中文）
//   readonly  property var    dataBindings         // QStringList：每行订阅的 "工具名.引脚名"，空串表示未绑定
//   readonly  property var    dataFormats          // QStringList：每行的格式符（%d / %f / %.2f / %s）
//   readonly  property var    dataValues           // QVariantList：与 dataBindings 等长的当前值文本
//   readonly  property var    sourceTree           // QVariantList：AgvSourcePicker 树（流程 → 工具 → SourcePin）
//   readonly  property int    placeholderCount     // 格式文本中的占位符个数
//   read/write property bool  writeLog             // 是否将生成文本写入日志栏
//   readonly  property bool   hasRun
//   readonly  property bool   resultOk
//   readonly  property string resultText
//   Q_INVOKABLE void setFormatText(const QString& value);
//   Q_INVOKABLE void bindData(int index, const QString& key);
//   Q_INVOKABLE void refreshSourceTree();
//   Q_INVOKABLE void setDataFormat(int index, const QString& format);
//   Q_INVOKABLE void addData();
//   Q_INVOKABLE void removeData(int index);
//   Q_INVOKABLE void moveDataUp(int index);
//   Q_INVOKABLE void moveDataDown(int index);
//   Q_INVOKABLE void setWriteLog(bool value);
//   Q_INVOKABLE void runOnce();
//   Q_INVOKABLE void confirm();
//   Q_INVOKABLE void cancel();
//
// previewMode=true 且 toolController 为空时，面板使用内置示例数据展示样式，便于纯界面预览。

AgvPanel {
    id: root
    required property var toolController
    property bool previewMode: false

    title: qsTr("MakeText")
    sideText: qsTr("FORMAT")

    property int selectedRow: 0
    readonly property var formatOptions: ["%d", "%f", "%.2f", "%s"]
    readonly property int minDataCount: 1
    readonly property int maxDataCount: 8

    // previewMode 下的示例数据，与手册示例「位置X=%d, 位置Y=%d, 角度=%.2f」对齐。
    property string previewFormatText: "X=%d, Y=%d, Angle=%.2f"
    property var previewBindings: [
        qsTr("Position Result 1.X"),
        qsTr("Position Result 1.Y"),
        qsTr("Position Result 1.Angle")
    ]
    property var previewFormats: ["%d", "%d", "%.2f"]
    property var previewValues: ["128", "96", "12.50"]
    property bool previewWriteLog: false
    property bool previewHasRun: false
    property string previewResultText: ""

    readonly property string formatText: toolController ? toolController.formatText : (previewMode ? previewFormatText : "")
    readonly property var dataBindings: toolController ? toolController.dataBindings : (previewMode ? previewBindings : [])
    readonly property var dataFormats: toolController ? toolController.dataFormats : (previewMode ? previewFormats : [])
    readonly property var dataValues: toolController ? toolController.dataValues : (previewMode ? previewValues : [])
    readonly property var sourceTree: toolController ? toolController.sourceTree : (previewMode ? demoTree : [])
    readonly property int placeholderCount: toolController ? toolController.placeholderCount : (previewMode ? root.countPlaceholders(previewFormatText) : 0)
    readonly property bool formatMatched: root.placeholderCount === root.dataBindings.length
    readonly property bool writeLog: toolController ? toolController.writeLog : (previewMode ? previewWriteLog : false)
    readonly property bool hasRun: toolController ? toolController.hasRun : (previewMode ? previewHasRun : false)
    readonly property bool resultOk: toolController ? toolController.resultOk : (previewMode ? previewHasRun : false)
    readonly property string resultText: toolController ? toolController.resultText : (previewMode ? previewResultText : "")

    readonly property var demoCandidates: [
        { key: qsTr("Position Result 1.X"), type: "INT", value: "128" },
        { key: qsTr("Position Result 1.Y"), type: "INT", value: "96" },
        { key: qsTr("Position Result 1.Angle"), type: "FLOAT", value: "12.50" },
        { key: qsTr("Size Check 1.Pass"), type: "BOOL", value: "1" },
        { key: qsTr("String Operator 1.Result"), type: "STRING", value: "OK" }
    ]

    // previewMode 下的数据源树示例（与控制器 sourceTree 同构）。
    readonly property var demoTree: [
        {
            id: "process", label: qsTr("Current Process"), kind: "process", children: [
                {
                    id: "tool:Position Result 1", label: qsTr("Position Result 1"), kind: "tool", children: [
                        {
                            id: "pin:Position Result 1.X", label: "X", kind: "pin", key: qsTr("Position Result 1.X"),
                            type: "INT", value: "128", children: []
                        },
                        {
                            id: "pin:Position Result 1.Y", label: "Y", kind: "pin", key: qsTr("Position Result 1.Y"),
                            type: "INT", value: "96", children: []
                        },
                        {
                            id: "pin:Position Result 1.Angle", label: "Angle", kind: "pin", key: qsTr("Position Result 1.Angle"),
                            type: "FLOAT", value: "12.50", children: []
                        }
                    ]
                },
                {
                    id: "tool:Size Check 1", label: qsTr("Size Check 1"), kind: "tool", children: [
                        {
                            id: "pin:Size Check 1.Pass", label: "Pass", kind: "pin", key: qsTr("Size Check 1.Pass"),
                            type: "BOOL", value: "1", children: []
                        }
                    ]
                },
                {
                    id: "tool:String Operator 1", label: qsTr("String Operator 1"), kind: "tool", children: [
                        {
                            id: "pin:String Operator 1.Result", label: "Result", kind: "pin", key: qsTr("String Operator 1.Result"),
                            type: "STRING", value: "OK", children: []
                        }
                    ]
                }
            ]
        }
    ]

    function countPlaceholders(text) {
        var count = 0
        for(var i = 0; i < text.length; ++i){
            if(text.charAt(i) !== "%"){
                continue
            }
            if(i + 1 >= text.length){
                break
            }
            if(text.charAt(i + 1) === "%"){
                ++i
                continue
            }
            var pos = i + 1
            if(text.charAt(pos) === "."){
                ++pos
                while(pos < text.length && text.charAt(pos) >= "0" && text.charAt(pos) <= "9"){
                    ++pos
                }
            }
            var ch = pos < text.length ? text.charAt(pos) : ""
            if(ch === "d" || ch === "f" || ch === "s"){
                ++count
                i = pos
            }
        }
        return count
    }

    // ---- 面板交互出口：有控制器时写控制器，否则在 previewMode 下只更新本地预览态 ----
    function setFormatText(value) {
        if(toolController){
            toolController.formatText = value
        }else if(previewMode){
            previewFormatText = value
        }
    }

    function bindData(index, key) {
        if(toolController){
            toolController.bindData(index, key)
        }else if(previewMode){
            var next = previewBindings.slice()
            next[index] = key
            previewBindings = next
            for(var i = 0; i < demoCandidates.length; ++i){
                if(demoCandidates[i].key === key){
                    var formats = previewFormats.slice()
                    formats[index] = demoCandidates[i].type === "STRING" ? "%s"
                        : (demoCandidates[i].type === "FLOAT" ? "%.2f" : "%d")
                    previewFormats = formats
                    break
                }
            }
        }
        sourcePicker.close()
    }

    function setDataFormat(index, format) {
        if(toolController){
            toolController.setDataFormat(index, format)
        }else if(previewMode){
            var next = previewFormats.slice()
            next[index] = format
            previewFormats = next
        }
    }

    function addData() {
        if(root.dataBindings.length >= root.maxDataCount){
            return
        }
        if(toolController){
            toolController.addData()
        }else if(previewMode){
            previewBindings = previewBindings.concat([""])
            previewFormats = previewFormats.concat(["%s"])
            previewValues = previewValues.concat(["--"])
        }
    }

    function removeData(index) {
        if(root.dataBindings.length <= root.minDataCount || index < 0 || index >= root.dataBindings.length){
            return
        }
        if(toolController){
            toolController.removeData(index)
        }else if(previewMode){
            previewBindings = previewBindings.filter(function(v, i){ return i !== index })
            previewFormats = previewFormats.filter(function(v, i){ return i !== index })
            previewValues = previewValues.filter(function(v, i){ return i !== index })
        }
        sourcePicker.close()
    }

    function moveDataUp(index) {
        if(index <= 0 || index >= root.dataBindings.length){
            return
        }
        if(toolController){
            toolController.moveDataUp(index)
        }else if(previewMode){
            previewBindings = root.swapItems(previewBindings, index, index - 1)
            previewFormats = root.swapItems(previewFormats, index, index - 1)
            previewValues = root.swapItems(previewValues, index, index - 1)
        }
    }

    function moveDataDown(index) {
        if(index < 0 || index + 1 >= root.dataBindings.length){
            return
        }
        if(toolController){
            toolController.moveDataDown(index)
        }else if(previewMode){
            previewBindings = root.swapItems(previewBindings, index, index + 1)
            previewFormats = root.swapItems(previewFormats, index, index + 1)
            previewValues = root.swapItems(previewValues, index, index + 1)
        }
    }

    function swapItems(list, a, b) {
        var next = list.slice()
        var tmp = next[a]
        next[a] = next[b]
        next[b] = tmp
        return next
    }

    function setWriteLog(value) {
        if(toolController){
            toolController.setWriteLog(value)
        }else if(previewMode){
            previewWriteLog = value
        }
    }

    function runOnce() {
        if(toolController){
            toolController.runOnce()
        }else if(previewMode){
            var text = previewFormatText
            var cursor = 0
            var output = ""
            for(var i = 0; i < previewValues.length; ++i){
                var start = root.findPlaceholder(text, cursor)
                if(start < 0){
                    break
                }
                var len = root.placeholderLength(text, start)
                output += text.substring(cursor, start) + previewValues[i]
                cursor = start + len
            }
            output += text.substring(cursor)
            previewResultText = output
            previewHasRun = true
        }
    }

    function findPlaceholder(text, from) {
        for(var i = from; i < text.length; ++i){
            if(text.charAt(i) !== "%"){
                continue
            }
            if(i + 1 >= text.length){
                return -1
            }
            if(text.charAt(i + 1) === "%"){
                ++i
                continue
            }
            return i
        }
        return -1
    }

    function placeholderLength(text, start) {
        var pos = start + 1
        if(text.charAt(pos) === "."){
            ++pos
            while(pos < text.length && text.charAt(pos) >= "0" && text.charAt(pos) <= "9"){
                ++pos
            }
        }
        return pos < text.length ? pos + 1 - start : 1
    }

    function confirm() {
        if(toolController && toolController.confirm){
            toolController.confirm()
        }else{
            root.runOnce()
        }
    }

    function cancel() {
        if(toolController && toolController.cancel){
            toolController.cancel()
        }else if(previewMode){
            previewHasRun = false
            previewResultText = ""
        }
    }

    // ---------- 主体滚动区 ----------
    Flickable {
        id: scroll
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.top: parent.top
        anchors.bottom: footer.top
        anchors.bottomMargin: Theme.sp2
        contentWidth: width
        contentHeight: contentColumn.implicitHeight + Theme.sp2
        clip: true
        boundsBehavior: Flickable.StopAtBounds

        Column {
            id: contentColumn
            anchors.left: parent.left
            anchors.right: parent.right
            spacing: Theme.sp3

            // ---- 00 工具名称 ----
            AgvToolNameRow {
                width: parent.width
                toolController: root.toolController
                previewName: qsTr("MakeText")
            }

            // ---- 01 格式文本 ----
            AgvLabel {
                text: qsTr("FORMAT TEXT")
                variant: "section"
            }

            Column {
                anchors.left: parent.left
                anchors.right: parent.right
                spacing: Theme.sp2

                AgvTextField {
                    id: formatField
                    width: parent.width
                    mono: true
                    placeholder: qsTr("Fixed text with %d / %f / %s placeholders")
                    text: root.formatText
                    onTextEdited: root.setFormatText(text)
                }

                Rectangle {
                    anchors.left: parent.left
                    anchors.right: parent.right
                    height: 28
                    radius: Theme.rSm
                    color: root.formatMatched ? Theme.bgSubtle : Theme.warningTint
                    border.width: 1
                    border.color: root.formatMatched ? Theme.strokeSubtle : Theme.warning

                    RowLayout {
                        anchors.fill: parent
                        anchors.leftMargin: 9
                        anchors.rightMargin: 9
                        Text {
                            Layout.fillWidth: true
                            text: qsTr("Placeholders: %d (status / int)   %f (float, e.g. %.2f)   %s (string)   %% (literal %)")
                            color: Theme.fgMuted
                            font.family: Theme.fontUi
                            font.pixelSize: Theme.fs2xs
                            elide: Text.ElideRight
                        }
                        Text {
                            text: root.placeholderCount + " / " + root.dataBindings.length
                            color: root.formatMatched ? Theme.success : Theme.warning
                            font.family: Theme.fontMono
                            font.pixelSize: Theme.fs2xs
                            font.weight: Font.Bold
                        }
                    }
                }
            }

            // ---- 02 数据列表：左侧竖排操作按钮 + 右侧表格 ----
            AgvLabel {
                text: qsTr("DATA LIST")
                variant: "section"
            }

            Row {
                anchors.left: parent.left
                anchors.right: parent.right
                spacing: Theme.sp2

                // 左侧按钮列：对应手册「添加 / 删除 / 上移 / 下移」。
                Column {
                    width: 68
                    spacing: Theme.sp2

                    AgvButton {
                        width: parent.width
                        text: qsTr("Add")
                        enabled: root.dataBindings.length < root.maxDataCount
                        onClicked: root.addData()
                    }
                    AgvButton {
                        width: parent.width
                        text: qsTr("Delete")
                        enabled: root.dataBindings.length > root.minDataCount
                        onClicked: {
                            if(root.selectedRow >= 0 && root.selectedRow < root.dataBindings.length){
                                root.removeData(root.selectedRow)
                            }else{
                                root.removeData(root.dataBindings.length - 1)
                            }
                        }
                    }
                    AgvButton {
                        width: parent.width
                        text: qsTr("Move Up")
                        enabled: root.selectedRow > 0
                        onClicked: root.moveDataUp(root.selectedRow)
                    }
                    AgvButton {
                        width: parent.width
                        text: qsTr("Move Down")
                        enabled: root.selectedRow >= 0 && root.selectedRow + 1 < root.dataBindings.length
                        onClicked: root.moveDataDown(root.selectedRow)
                    }
                }

                // 数据表格：编号 | 数据（双击更改数据链接）| 格式 | 当前值
                Rectangle {
                    id: dataTable
                    width: parent.width - 68 - Theme.sp2
                    height: 26 + Math.max(1, root.dataBindings.length) * 34 + 28 + 2
                    radius: Theme.rSm
                    color: Theme.bgCanvas
                    border.width: 1
                    border.color: Theme.strokeBase
                    clip: true

                    Column {
                        anchors.fill: parent

                        Rectangle {
                            anchors.left: parent.left
                            anchors.right: parent.right
                            height: 26
                            color: Theme.bgSubtle
                            border.width: 1
                            border.color: Theme.strokeSubtle

                            RowLayout {
                                anchors.fill: parent
                                anchors.leftMargin: 8
                                anchors.rightMargin: 8
                                spacing: 6
                                Text {
                                    Layout.preferredWidth: 18
                                    text: qsTr("#")
                                    color: Theme.fgMuted
                                    font.family: Theme.fontUi
                                    font.pixelSize: Theme.fs2xs
                                    font.weight: Font.DemiBold
                                }
                                Text {
                                    Layout.fillWidth: true
                                    text: qsTr("Data (double-click to change link)")
                                    color: Theme.fgMuted
                                    font.family: Theme.fontUi
                                    font.pixelSize: Theme.fs2xs
                                    font.weight: Font.DemiBold
                                    elide: Text.ElideRight
                                }
                                Text {
                                    Layout.preferredWidth: 64
                                    horizontalAlignment: Text.AlignHCenter
                                    text: qsTr("Format")
                                    color: Theme.fgMuted
                                    font.family: Theme.fontUi
                                    font.pixelSize: Theme.fs2xs
                                    font.weight: Font.DemiBold
                                }
                                Text {
                                    Layout.preferredWidth: 44
                                    horizontalAlignment: Text.AlignRight
                                    text: qsTr("Value")
                                    color: Theme.fgMuted
                                    font.family: Theme.fontUi
                                    font.pixelSize: Theme.fs2xs
                                    font.weight: Font.DemiBold
                                }
                            }
                        }

                        Repeater {
                            model: root.dataBindings

                            Rectangle {
                                id: dataRow
                                required property int index
                                required property string modelData
                                anchors.left: parent.left
                                anchors.right: parent.right
                                height: 34
                                readonly property bool isSelected: root.selectedRow === dataRow.index
                                readonly property string rowFormat: dataRow.index < root.dataFormats.length
                                    ? String(root.dataFormats[dataRow.index]) : "%d"
                                readonly property string rowValue: dataRow.index < root.dataValues.length
                                    ? String(root.dataValues[dataRow.index]) : "--"
                                color: dataRow.isSelected ? Theme.bgSelected : "transparent"
                                border.width: 1
                                border.color: Theme.strokeSubtle

                                RowLayout {
                                    anchors.fill: parent
                                    anchors.leftMargin: 8
                                    anchors.rightMargin: 8
                                    spacing: 6

                                    Text {
                                        Layout.preferredWidth: 18
                                        text: String(dataRow.index + 1)
                                        color: dataRow.isSelected ? Theme.brandInk : Theme.fgMuted
                                        font.family: Theme.fontMono
                                        font.pixelSize: Theme.fs2xs
                                        font.weight: Font.DemiBold
                                    }

                                    // 数据链接单元格：点击或双击弹出前序模块输出选择器。
                                    Rectangle {
                                        id: bindField
                                        Layout.fillWidth: true
                                        Layout.preferredHeight: 26
                                        radius: Theme.rSm
                                        color: Theme.bgInput
                                        border.width: 1
                                        border.color: bindMouse.containsMouse ? Theme.brand : Theme.strokeBase

                                        Text {
                                            anchors.left: parent.left
                                            anchors.leftMargin: 7
                                            anchors.right: chevron.left
                                            anchors.rightMargin: 5
                                            anchors.verticalCenter: parent.verticalCenter
                                            text: dataRow.modelData.length > 0 ? dataRow.modelData : qsTr("Double-click to link")
                                            color: dataRow.modelData.length > 0 ? Theme.fgStrong : Theme.fgFaint
                                            font.family: Theme.fontUi
                                            font.pixelSize: Theme.fs2xs
                                            elide: Text.ElideRight
                                        }
                                        AgvIcon {
                                            id: chevron
                                            anchors.right: parent.right
                                            anchors.rightMargin: 6
                                            anchors.verticalCenter: parent.verticalCenter
                                            width: 9
                                            height: 9
                                            name: "chevron-right"
                                            rotation: 90
                                            color: Theme.fgMuted
                                        }
                                        MouseArea {
                                            id: bindMouse
                                            anchors.fill: parent
                                            hoverEnabled: true
                                            cursorShape: Qt.PointingHandCursor
                                            onClicked: {
                                                root.selectedRow = dataRow.index
                                                var pos = root.mapFromItem(bindField, 0, bindField.height + 4)
                                                sourcePicker.openForRow(dataRow.index, pos.x, pos.y)
                                            }
                                        }
                                    }

                                    AgvComboBox {
                                        Layout.preferredWidth: 64
                                        Layout.preferredHeight: 26
                                        options: root.formatOptions
                                        value: dataRow.rowFormat
                                        onSelected: function(chosen) {
                                            root.selectedRow = dataRow.index
                                            root.setDataFormat(dataRow.index, chosen)
                                        }
                                    }

                                    Text {
                                        Layout.preferredWidth: 44
                                        horizontalAlignment: Text.AlignRight
                                        text: dataRow.rowValue
                                        color: Theme.fgMuted
                                        font.family: Theme.fontMono
                                        font.pixelSize: Theme.fs2xs
                                        elide: Text.ElideRight
                                    }
                                }
                            }
                        }

                        Rectangle {
                            anchors.left: parent.left
                            anchors.right: parent.right
                            height: 28
                            color: Theme.bgSubtle
                            border.width: 1
                            border.color: Theme.strokeSubtle
                            RowLayout {
                                anchors.fill: parent
                                anchors.leftMargin: 8
                                anchors.rightMargin: 8
                                Text {
                                    Layout.fillWidth: true
                                    text: qsTr("Double-click a data cell to change its upstream link")
                                    color: Theme.fgFaint
                                    font.family: Theme.fontUi
                                    font.pixelSize: Theme.fs2xs
                                }
                                Text {
                                    text: root.dataBindings.length + " / " + root.maxDataCount
                                    color: Theme.fgMuted
                                    font.family: Theme.fontMono
                                    font.pixelSize: Theme.fs2xs
                                }
                            }
                        }
                    }
                }
            }

            // ---- 03 生成文本与写日志 ----
            AgvLabel {
                text: qsTr("GENERATED TEXT")
                variant: "section"
            }

            Rectangle {
                anchors.left: parent.left
                anchors.right: parent.right
                height: 76
                radius: Theme.rMd
                color: Theme.bgSubtle
                border.width: 1
                border.color: Theme.strokeBase

                Column {
                    anchors.left: parent.left
                    anchors.right: parent.right
                    anchors.verticalCenter: parent.verticalCenter
                    anchors.leftMargin: 10
                    anchors.rightMargin: 10
                    spacing: 4

                    Text {
                        text: root.hasRun ? root.resultText : qsTr("Not run")
                        color: root.hasRun ? Theme.fgStrong : Theme.fgFaint
                        font.family: Theme.fontMono
                        font.pixelSize: Theme.fsSm
                        font.weight: Font.DemiBold
                        wrapMode: Text.WrapAnywhere
                        maximumLineCount: 2
                        elide: Text.ElideRight
                    }
                    RowLayout {
                        width: parent.width
                        AgvCheckBox {
                            text: qsTr("Write log")
                            checked: root.writeLog
                            onToggled: (value) => root.setWriteLog(value)
                        }
                        Item { Layout.fillWidth: true }
                        Text {
                            text: root.formatMatched ? qsTr("Ready to generate") : qsTr("Placeholder count differs from data rows")
                            color: root.formatMatched ? Theme.success : Theme.warning
                            font.family: Theme.fontUi
                            font.pixelSize: Theme.fs2xs
                        }
                    }
                }
            }
        }
    }

    // ---------- 底部 VM 风格执行栏 ----------
    RowLayout {
        id: footer
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        height: 40
        anchors.leftMargin: 12
        anchors.rightMargin: 12
        spacing: Theme.sp2

        AgvButton {
            text: qsTr("Reset")
            onClicked: {
                if(root.toolController && root.toolController.reset){
                    toolController.reset()
                }else if(previewMode){
                    previewFormatText = "X=%d, Y=%d, Angle=%.2f"
                    previewBindings = [demoCandidates[0].key, demoCandidates[1].key, demoCandidates[2].key]
                    previewFormats = ["%d", "%d", "%.2f"]
                    previewValues = ["128", "96", "12.50"]
                    previewWriteLog = false
                    previewHasRun = false
                    previewResultText = ""
                }
            }
        }
        Item { Layout.fillWidth: true }
        AgvButton {
            text: qsTr("Execute")
            iconName: "play"
            variant: "primary"
            onClicked: root.runOnce()
        }
        AgvButton {
            text: qsTr("Confirm")
            iconName: "check"
            onClicked: root.confirm()
        }
        AgvButton {
            text: qsTr("Cancel")
            variant: "ghost"
            onClicked: root.cancel()
        }
    }

    // ---------- 通用数据源选择器（AgvUiKit::AgvSourcePicker） ----------
    AgvSourcePicker {
        id: sourcePicker
        parent: root
        tree: root.sourceTree
        allowClear: true
        onPicked: function(key) {
            root.bindData(sourcePicker.rowIndex, key)
        }
        onCleared: function() {
            root.bindData(sourcePicker.rowIndex, "")
        }

        property int rowIndex: 0

        function openForRow(index, x, y) {
            rowIndex = index
            if(toolController){
                toolController.refreshSourceTree()
            }
            pickerTitle = qsTr("Link upstream output") + " · " + qsTr("Data") + " " + (index + 1)
            openFor(x, y, root.dataBindings[index] || "")
        }
    }
}
