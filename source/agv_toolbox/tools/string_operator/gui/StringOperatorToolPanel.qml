import QtQuick
import QtQuick.Layouts
import AgvUiKit 1.0

// StringOperatorTool 的 QML 配置面板：输入来源 / 处理规则 / 试运行 / 输出字段四个分区。
// 所有配置都双向绑定控制器（真实工具属性），试运行结果来自逻辑插件的输出引脚。
AgvPanel {
    id: root
    required property var toolController

    title: qsTr("String Operator")
    sideText: root.operationId.toUpperCase()

    // 处理规则 ID 与显示名一一对应：ID 写回工具属性，显示名只用于界面。
    readonly property var operationIds: ["trim", "substring", "split_pick", "replace", "concat", "case_convert"]
    readonly property var operationLabels: [
        qsTr("Trim"),
        qsTr("Substring"),
        qsTr("Split & pick"),
        qsTr("Find & replace"),
        qsTr("Concat"),
        qsTr("Case convert")
    ]
    readonly property string operationId: toolController ? toolController.operation : "trim"
    readonly property int operationIndex: Math.max(0, root.operationIds.indexOf(root.operationId))
    readonly property bool manualMode: toolController ? !toolController.useUpstream : true
    readonly property int sourceIndex: root.manualMode ? 0 : 1
    readonly property bool hasRun: toolController ? toolController.hasRun : false
    readonly property bool runSucceeded: root.hasRun && toolController && toolController.success
    readonly property bool runFailed: root.hasRun && !root.runSucceeded
    readonly property var sourceTree: toolController ? toolController.sourceTree : []
    readonly property bool hasUpstreamSource: root.treeHasPins(root.sourceTree)

    // 数据源树中是否存在可选的 SourcePin 叶子。
    function treeHasPins(nodes) {
        if(!nodes){
            return false
        }
        for(var i = 0; i < nodes.length; ++i){
            var node = nodes[i]
            if(node.kind === "pin"){
                return true
            }
            if(node.children && root.treeHasPins(node.children)){
                return true
            }
        }
        return false
    }
    readonly property string boundSource: toolController ? toolController.upstreamSource : ""
    readonly property string inputText: toolController ? toolController.inputText : ""
    readonly property string resultText: toolController ? toolController.result : ""
    readonly property string errorText: toolController ? toolController.errorMessage : ""

    // 下拉选中后把显示名映射回规则 ID。
    function applyOperationLabel(label) {
        var index = root.operationLabels.indexOf(label)
        if(index >= 0 && root.toolController){
            root.toolController.operation = root.operationIds[index]
        }
    }

    Flickable {
        anchors.fill: parent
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
                previewName: qsTr("String Operator")
            }

            // ---- 01 输入来源 ----
            AgvLabel {
                text: qsTr("INPUT SOURCE")
                variant: "section"
            }

            // 输入来源分段：带图标，选中段填品牌色，两段均分宽度。
            Rectangle {
                id: sourceSegment
                width: parent.width
                height: 32
                radius: Theme.rMd
                color: Theme.bgSubtle
                border.width: 2
                border.color: Theme.strokeBase
                clip: true

                Row {
                    anchors.fill: parent
                    Repeater {
                        model: [
                            { icon: "ocr", label: qsTr("Manual Input") },
                            { icon: "logic", label: qsTr("Bind Upstream") }
                        ]
                        Rectangle {
                            id: sourceCell
                            readonly property bool selected: index === root.sourceIndex
                            width: sourceSegment.width / 2
                            height: parent.height
                            color: selected ? Theme.brand : (srcMouse.containsMouse ? Theme.bgHover : "transparent")

                            Row {
                                anchors.centerIn: parent
                                spacing: 6
                                AgvIcon {
                                    anchors.verticalCenter: parent.verticalCenter
                                    width: 12
                                    height: 12
                                    name: modelData.icon
                                    color: sourceCell.selected ? Theme.fgOnPrimary : Theme.fgMuted
                                }
                                Text {
                                    anchors.verticalCenter: parent.verticalCenter
                                    text: modelData.label
                                    color: sourceCell.selected ? Theme.fgOnPrimary : Theme.fgMuted
                                    font.family: Theme.fontUi
                                    font.pixelSize: Theme.fsXs
                                    font.weight: Font.DemiBold
                                }
                            }
                            MouseArea {
                                id: srcMouse
                                anchors.fill: parent
                                hoverEnabled: true
                                cursorShape: Qt.PointingHandCursor
                                onClicked: {
                                    if(root.toolController){
                                        root.toolController.useUpstream = (index === 1)
                                    }
                                }
                            }
                        }
                    }
                }
            }

            // 手动输入：文本来自 ManualInput 属性。
            AgvFormRow {
                width: parent.width
                visible: root.manualMode
                label: qsTr("Text")
                labelWidth: 74
                AgvTextField {
                    anchors.fill: parent
                    mono: true
                    placeholder: qsTr("Text to process")
                    text: root.toolController ? root.toolController.manualInput : ""
                    onTextEdited: {
                        if(root.toolController){
                            root.toolController.manualInput = text
                        }
                    }
                }
            }

            // 绑定上游：从同一流程其他工具的字符串输出里选择来源。
            Column {
                width: parent.width
                spacing: Theme.sp2
                visible: !root.manualMode

                AgvLabel {
                    visible: !root.hasUpstreamSource
                    text: qsTr("No upstream string output found in this process")
                    variant: "hint"
                    wrapMode: Text.WordWrap
                    elide: Text.ElideNone
                }

                AgvFormRow {
                    width: parent.width
                    visible: root.hasUpstreamSource
                    label: qsTr("Source")
                    labelWidth: 74
                    Rectangle {
                        id: sourceField
                        anchors.fill: parent
                        radius: Theme.rMd
                        color: Theme.bgInput
                        border.width: 2
                        border.color: sourceMouse.containsMouse ? Theme.brand : Theme.strokeBase
                        Behavior on border.color { ColorAnimation { duration: Theme.tFast } }
                        Text {
                            anchors.left: parent.left
                            anchors.leftMargin: 10
                            anchors.right: sourceChevron.left
                            anchors.rightMargin: 6
                            anchors.verticalCenter: parent.verticalCenter
                            text: root.boundSource.length > 0 ? root.boundSource : qsTr("Select upstream string output")
                            color: root.boundSource.length > 0 ? Theme.fgStrong : Theme.fgFaint
                            font.family: Theme.fontMono
                            font.pixelSize: Theme.fsSm
                            elide: Text.ElideRight
                        }
                        AgvIcon {
                            id: sourceChevron
                            anchors.right: parent.right
                            anchors.rightMargin: 10
                            anchors.verticalCenter: parent.verticalCenter
                            width: 9
                            height: 9
                            name: "chevron-right"
                            rotation: 90
                            color: Theme.fgMuted
                        }
                        MouseArea {
                            id: sourceMouse
                            anchors.fill: parent
                            hoverEnabled: true
                            cursorShape: Qt.PointingHandCursor
                            onClicked: {
                                if(root.toolController){
                                    root.toolController.refreshSourceTree()
                                }
                                var pos = root.mapFromItem(sourceField, 0, sourceField.height + 4)
                                sourcePicker.openFor(pos.x, pos.y, root.boundSource)
                            }
                        }
                    }
                }

                RowLayout {
                    width: parent.width
                    spacing: Theme.sp2
                    AgvLabel {
                        Layout.fillWidth: true
                        text: root.boundSource.length > 0
                              ? qsTr("Bound to") + ": " + root.boundSource
                              : qsTr("Not connected")
                        variant: root.boundSource.length > 0 ? "field" : "hint"
                        elide: Text.ElideRight
                    }
                    AgvButton {
                        text: qsTr("Unbind")
                        iconName: "cross"
                        enabled: root.boundSource.length > 0
                        onClicked: {
                            if(root.toolController){
                                root.toolController.unbindUpstream()
                            }
                        }
                    }
                }
            }

            // ---- 02 处理规则 ----
            AgvLabel {
                text: qsTr("PROCESS RULE")
                variant: "section"
            }

            AgvFormRow {
                width: parent.width
                label: qsTr("Operation")
                labelWidth: 74
                AgvComboBox {
                    id: operationCombo
                    anchors.fill: parent
                    options: root.operationLabels
                    value: root.operationLabels[root.operationIndex]
                    onSelected: root.applyOperationLabel(value)
                }
            }

            // 参数区随规则动态切换，只显示当前规则需要的项。
            RowLayout {
                width: parent.width
                spacing: Theme.sp2
                visible: root.operationId === "substring"

                Column {
                    Layout.fillWidth: true
                    spacing: Theme.sp1
                    AgvLabel { text: qsTr("Start index"); variant: "field" }
                    AgvSpinBox {
                        width: parent.width
                        minimum: 0
                        maximum: 9999
                        step: 1
                        value: root.toolController ? root.toolController.startIndex : 0
                        onValueEdited: {
                            if(root.toolController){
                                root.toolController.startIndex = newValue
                            }
                        }
                    }
                }
                Column {
                    Layout.fillWidth: true
                    spacing: Theme.sp1
                    AgvLabel { text: qsTr("Length"); variant: "field" }
                    AgvSpinBox {
                        width: parent.width
                        minimum: 0
                        maximum: 9999
                        step: 1
                        value: root.toolController ? root.toolController.length : 0
                        onValueEdited: {
                            if(root.toolController){
                                root.toolController.length = newValue
                            }
                        }
                    }
                }
            }

            RowLayout {
                width: parent.width
                spacing: Theme.sp2
                visible: root.operationId === "split_pick"

                Column {
                    Layout.fillWidth: true
                    spacing: Theme.sp1
                    AgvLabel { text: qsTr("Delimiter"); variant: "field" }
                    AgvTextField {
                        width: parent.width
                        placeholder: qsTr("Separator")
                        text: root.toolController ? root.toolController.delimiter : ""
                        onTextEdited: {
                            if(root.toolController){
                                root.toolController.delimiter = text
                            }
                        }
                    }
                }
                Column {
                    Layout.fillWidth: true
                    spacing: Theme.sp1
                    AgvLabel { text: qsTr("Segment No."); variant: "field" }
                    AgvSpinBox {
                        width: parent.width
                        minimum: 1
                        maximum: 9999
                        step: 1
                        value: root.toolController ? root.toolController.segmentIndex : 1
                        onValueEdited: {
                            if(root.toolController){
                                root.toolController.segmentIndex = newValue
                            }
                        }
                    }
                }
            }

            RowLayout {
                width: parent.width
                spacing: Theme.sp2
                visible: root.operationId === "replace"

                Column {
                    Layout.fillWidth: true
                    spacing: Theme.sp1
                    AgvLabel { text: qsTr("Find"); variant: "field" }
                    AgvTextField {
                        width: parent.width
                        placeholder: qsTr("Text to find")
                        text: root.toolController ? root.toolController.findText : ""
                        onTextEdited: {
                            if(root.toolController){
                                root.toolController.findText = text
                            }
                        }
                    }
                }
                Column {
                    Layout.fillWidth: true
                    spacing: Theme.sp1
                    AgvLabel { text: qsTr("Replace"); variant: "field" }
                    AgvTextField {
                        width: parent.width
                        placeholder: qsTr("Replacement text")
                        text: root.toolController ? root.toolController.replaceText : ""
                        onTextEdited: {
                            if(root.toolController){
                                root.toolController.replaceText = text
                            }
                        }
                    }
                }
            }

            Column {
                width: parent.width
                spacing: Theme.sp1
                visible: root.operationId === "concat"
                AgvLabel { text: qsTr("Append"); variant: "field" }
                AgvTextField {
                    width: parent.width
                    placeholder: qsTr("Text to append")
                    text: root.toolController ? root.toolController.appendText : ""
                    onTextEdited: {
                        if(root.toolController){
                            root.toolController.appendText = text
                        }
                    }
                }
            }

            Column {
                width: parent.width
                spacing: Theme.sp1
                visible: root.operationId === "case_convert"
                AgvLabel { text: qsTr("Target case"); variant: "field" }
                AgvSegmented {
                    width: parent.width
                    options: [qsTr("lower"), qsTr("upper")]
                    currentIndex: root.toolController ? root.toolController.caseTarget : 1
                    onActivated: {
                        if(root.toolController){
                            root.toolController.caseTarget = index
                        }
                    }
                }
            }

            AgvLabel {
                width: parent.width
                visible: root.operationId === "trim"
                text: qsTr("No parameters required for Trim")
                variant: "hint"
                wrapMode: Text.WordWrap
                elide: Text.ElideNone
            }

            // ---- 03 试运行 ----
            AgvLabel {
                text: qsTr("DRY RUN")
                variant: "section"
            }

            // 原始输入行。
            Rectangle {
                width: parent.width
                height: 30
                radius: Theme.rSm
                color: Theme.bgSubtle
                border.width: 1
                border.color: Theme.strokeSubtle
                RowLayout {
                    anchors.fill: parent
                    anchors.leftMargin: 10
                    anchors.rightMargin: 10
                    spacing: 9
                    Text {
                        text: qsTr("ORIGINAL")
                        color: Theme.fgFaint
                        font.family: Theme.fontMono
                        font.pixelSize: Theme.fs2xs
                        font.letterSpacing: 0.5
                    }
                    Text {
                        Layout.fillWidth: true
                        text: root.inputText.length > 0 ? root.inputText : qsTr("(empty)")
                        color: root.inputText.length > 0 ? Theme.fgBase : Theme.fgFaint
                        font.family: Theme.fontMono
                        font.pixelSize: Theme.fs2xs
                        elide: Text.ElideRight
                    }
                }
            }

            // 结果框：成功青绿、失败红，未运行时中性底色。
            Rectangle {
                width: parent.width
                height: 54
                radius: Theme.rMd
                color: !root.hasRun ? Theme.bgSubtle
                      : (root.runSucceeded ? Theme.successTint : Theme.dangerTint)
                border.width: 1
                border.color: !root.hasRun ? Theme.strokeBase
                              : (root.runSucceeded ? Theme.success : Theme.danger)
                RowLayout {
                    anchors.fill: parent
                    anchors.leftMargin: 12
                    anchors.rightMargin: 12
                    spacing: 12
                    Text {
                        text: qsTr("RESULT")
                        color: Theme.fgFaint
                        font.family: Theme.fontMono
                        font.pixelSize: Theme.fs2xs
                        font.letterSpacing: 0.6
                    }
                    Text {
                        Layout.fillWidth: true
                        text: !root.hasRun ? qsTr("Run to preview")
                              : (root.resultText.length > 0 ? root.resultText : qsTr("(empty)"))
                        color: root.runSucceeded ? Theme.success
                              : (root.runFailed ? Theme.danger : Theme.fgFaint)
                        font.family: Theme.fontMono
                        font.pixelSize: Theme.fsXl
                        font.weight: Font.Bold
                        elide: Text.ElideRight
                    }
                    Row {
                        spacing: 5
                        visible: root.hasRun
                        AgvIcon {
                            anchors.verticalCenter: parent.verticalCenter
                            width: 12
                            height: 12
                            name: root.runSucceeded ? "check" : "cross"
                            color: root.runSucceeded ? Theme.success : Theme.danger
                        }
                        Text {
                            anchors.verticalCenter: parent.verticalCenter
                            text: root.runSucceeded ? qsTr("SUCCESS") : qsTr("FAILED")
                            color: root.runSucceeded ? Theme.success : Theme.danger
                            font.family: Theme.fontMono
                            font.pixelSize: Theme.fs2xs
                            font.weight: Font.Bold
                            font.letterSpacing: 0.6
                        }
                    }
                }
            }

            // 失败原因：来自工具的 ErrorMessage 输出引脚。
            Rectangle {
                width: parent.width
                height: 38
                visible: root.runFailed
                radius: Theme.rSm
                color: Theme.dangerTint
                border.width: 1
                border.color: Theme.danger
                Text {
                    anchors.fill: parent
                    anchors.margins: 8
                    text: root.errorText
                    color: Theme.danger
                    font.family: Theme.fontMono
                    font.pixelSize: Theme.fs2xs
                    wrapMode: Text.WordWrap
                    verticalAlignment: Text.AlignVCenter
                }
            }

            RowLayout {
                width: parent.width
                spacing: Theme.sp2
                AgvButton {
                    text: qsTr("Dry Run")
                    iconName: "play"
                    variant: "primary"
                    onClicked: {
                        if(root.toolController){
                            root.toolController.dryRun()
                        }
                    }
                }
                AgvLabel {
                    Layout.fillWidth: true
                    text: qsTr("Runs once with current input & rule")
                    variant: "hint"
                    wrapMode: Text.WordWrap
                    elide: Text.ElideNone
                }
            }

            // ---- 04 输出字段 ----
            AgvLabel {
                text: qsTr("OUTPUT FIELDS")
                variant: "section"
            }

            Rectangle {
                width: parent.width
                height: 96
                radius: Theme.rMd
                color: Theme.bgCanvas
                border.width: 1
                border.color: Theme.strokeBase
                Column {
                    anchors.fill: parent
                    anchors.margins: 3
                    Repeater {
                        model: [
                            { name: "result", type: "string" },
                            { name: "success", type: "bool" },
                            { name: "errorMessage", type: "string" }
                        ]
                        Rectangle {
                            width: parent.width
                            height: 30
                            color: "transparent"
                            RowLayout {
                                anchors.fill: parent
                                anchors.leftMargin: 9
                                anchors.rightMargin: 9
                                spacing: 9
                                Text {
                                    Layout.preferredWidth: 104
                                    text: modelData.name
                                    color: Theme.fgStrong
                                    font.family: Theme.fontMono
                                    font.pixelSize: Theme.fs2xs
                                }
                                Text {
                                    Layout.preferredWidth: 52
                                    text: modelData.type
                                    color: Theme.fgFaint
                                    font.family: Theme.fontMono
                                    font.pixelSize: Theme.fs2xs
                                }
                                Row {
                                    Layout.fillWidth: true
                                    Layout.alignment: Qt.AlignRight
                                    spacing: 4
                                    AgvIcon {
                                        anchors.verticalCenter: parent.verticalCenter
                                        width: 11
                                        height: 11
                                        name: "output"
                                        color: Theme.brandInk
                                    }
                                    Text {
                                        anchors.verticalCenter: parent.verticalCenter
                                        text: qsTr("output")
                                        color: Theme.brandInk
                                        font.family: Theme.fontMono
                                        font.pixelSize: Theme.fs2xs
                                    }
                                }
                            }
                        }
                    }
                }
            }

            AgvLabel {
                width: parent.width
                text: qsTr("Empty string is a valid result; failures carry Success=false and ErrorMessage.")
                variant: "hint"
                wrapMode: Text.WordWrap
                elide: Text.ElideNone
            }
        }
    }
    // ---------- 通用数据源选择器（AgvUiKit::AgvSourcePicker） ----------
    AgvSourcePicker {
        id: sourcePicker
        parent: root
        tree: root.sourceTree
        pickerTitle: qsTr("Bind upstream output")
        allowClear: true
        onPicked: function(key) {
            if(root.toolController){
                root.toolController.bindUpstream(key)
            }
        }
        onCleared: function() {
            if(root.toolController){
                root.toolController.unbindUpstream()
            }
        }
    }

}
