import QtQuick
import AgvUiKit 1.0

// 用户界面编辑通用表单行：检查器与控件设置对话框共用同一套字段渲染。
// row.kind: text / number / select / color / link / align / checks / range / fixed。
Item {
    id: root
    property var row: ({})
    property var values: ({})
    property bool showLabel: true
    signal valueChanged(string key, var value)
    signal browseRequested(string key)

    readonly property int labelW: showLabel ? UiEditorStyle.labelWidth : 0
    readonly property int gap: showLabel ? 10 : 0
    readonly property var currentValue: values[row.key] !== undefined ? values[row.key] : row.def
    height: {
        if(row.kind === "checks")
            return (row.items ? row.items.length : 0) * 24 + 12
        let h = UiEditorStyle.fieldRowHeight + 11
        if(row.note !== undefined)
            h += 7
        if(row.preview !== undefined)
            h += 15
        return h
    }

    // 字段预览：如数值文本的「格式文本」即时展示格式化后的示例/当前值结果。
    readonly property string previewFormatted: {
        if(root.row.preview !== "numberTextFormat")
            return ""
        const format = root.currentValue !== undefined ? String(root.currentValue) : ""
        const link = root.values["link"] !== undefined ? String(root.values["link"]) : ""
        if(format.length === 0 || typeof studio === "undefined")
            return ""
        return String(studio.previewUiNumberTextFormat(format, link))
    }
    readonly property string previewText: {
        if(root.row.preview === undefined)
            return ""
        if(root.previewFormatted.length === 0)
            return qsTr("No valid placeholder → raw value")
        return qsTr("Preview: %1").arg(root.previewFormatted)
    }

    Text {
        id: labelText
        x: 0
        width: root.labelW
        anchors.verticalCenter: root.kind === "checks" ? undefined : parent.verticalCenter
        y: root.kind === "checks" ? 6 : (parent.height - 11) / 2
        visible: root.showLabel && row.label !== undefined && row.kind !== "checks"
        text: row.label !== undefined ? qsTr(row.label) : ""
        color: Theme.fgMuted
        font.family: Theme.fontUi
        font.pixelSize: Theme.fsXs
        elide: Text.ElideRight
    }

    // 普通文本 / 数字 / 固定值 / 颜色文本 / 数据链接
    StyledField {
        id: textField
        x: root.labelW + root.gap + (root.row.kind === "color" ? 39 : 0)
        y: 0
        width: parent.width - root.labelW - root.gap - (root.row.kind === "color" ? 39 : 0) - (root.row.kind === "link" ? 66 : 0)
        height: UiEditorStyle.fieldRowHeight
        visible: ["text", "number", "fixed", "color", "link"].indexOf(root.row.kind) >= 0
        mono: root.row.kind !== "text"
        readOnly: root.row.kind === "fixed"
        text: root.row.kind === "color"
            ? String(root.currentValue !== undefined ? root.currentValue : "")
            : (root.currentValue !== undefined ? String(root.currentValue) : "")
        onTextEdited: {
            if(root.row.kind === "link")
                return
            if(root.row.kind === "number")
                root.valueChanged(root.row.key, Number(value))
            else
                root.valueChanged(root.row.key, value)
        }
        onEditingFinished: {
            if(root.row.kind === "link")
                root.valueChanged(root.row.key, textField.text)
        }
    }

    // 颜色选择色块
    Rectangle {
        id: colorSwatch
        x: root.labelW + root.gap
        y: 0
        width: 34
        height: UiEditorStyle.fieldRowHeight
        visible: root.row.kind === "color"
        radius: Theme.rMd
        color: Theme.bgInput
        border.width: 2
        border.color: Theme.strokeBase
        Rectangle {
            anchors.fill: parent
            anchors.margins: 4
            radius: 2
            color: UiEditorStyle.parseColor(String(root.currentValue !== undefined ? root.currentValue : "#000000"), Theme.brand)
        }
        MouseArea {
            anchors.fill: parent
            cursorShape: Qt.PointingHandCursor
            onClicked: root.browseRequested(root.row.key)
        }
    }

    // 下拉选择
    StyledCombo {
        id: comboField
        x: root.labelW + root.gap
        y: 0
        width: parent.width - root.labelW - root.gap
        height: UiEditorStyle.fieldRowHeight
        visible: root.row.kind === "select"
        options: root.row.opts !== undefined ? root.row.opts : []
        value: root.currentValue !== undefined ? String(root.currentValue) : ""
        onSelected: function(value) { root.valueChanged(root.row.key, value) }
    }

    // 数据链接浏览 / 删除按钮
    Row {
        id: linkButtons
        x: parent.width - 62
        y: 0
        visible: root.row.kind === "link"
        spacing: 4
        Rectangle {
            width: 28
            height: UiEditorStyle.fieldRowHeight
            radius: Theme.rMd
            color: Theme.bgSubtle
            border.width: 2
            border.color: Theme.strokeBase
            Text {
                anchors.centerIn: parent
                text: "···"
                color: Theme.fgMuted
                font.pixelSize: Theme.fsSm
            }
            MouseArea {
                anchors.fill: parent
                cursorShape: Qt.PointingHandCursor
                onClicked: root.browseRequested(root.row.key)
            }
        }
        Rectangle {
            width: 30
            height: UiEditorStyle.fieldRowHeight
            radius: Theme.rMd
            color: Theme.bgSubtle
            border.width: 2
            border.color: Theme.strokeBase
            Text {
                anchors.centerIn: parent
                text: qsTr("del")
                color: Theme.fgMuted
                font.family: Theme.fontMono
                font.pixelSize: Theme.fs2xs
            }
            MouseArea {
                anchors.fill: parent
                cursorShape: Qt.PointingHandCursor
                onClicked: root.valueChanged(root.row.key, "")
            }
        }
    }

    // 水平 / 垂直对齐分段控件
    Row {
        id: alignRow
        x: root.labelW + root.gap
        y: 0
        width: parent.width - root.labelW - root.gap
        spacing: 6
        visible: root.row.kind === "align"
        Item {
            width: (parent.width - 6) / 2
            height: UiEditorStyle.fieldRowHeight
            Row {
                anchors.fill: parent
                Repeater {
                    model: [
                        { key: "left", text: qsTr("Left") },
                        { key: "center", text: qsTr("Center") },
                        { key: "right", text: qsTr("Right") }
                    ]
                    Rectangle {
                        width: parent.width / 3
                        height: parent.height
                        color: (root.values["hAlign"] !== undefined ? root.values["hAlign"] : root.row.def) === modelData.key ? Theme.brandTint : Theme.bgInput
                        border.width: 1
                        border.color: Theme.strokeBase
                        Text {
                            anchors.centerIn: parent
                            text: modelData.text
                            color: (root.values["hAlign"] !== undefined ? root.values["hAlign"] : root.row.def) === modelData.key ? Theme.brandInk : Theme.fgMuted
                            font.family: Theme.fontUi
                            font.pixelSize: Theme.fsXs
                        }
                        MouseArea {
                            anchors.fill: parent
                            cursorShape: Qt.PointingHandCursor
                            onClicked: root.valueChanged("hAlign", modelData.key)
                        }
                    }
                }
            }
        }
        Item {
            width: (parent.width - 6) / 2
            height: UiEditorStyle.fieldRowHeight
            Row {
                anchors.fill: parent
                Repeater {
                    model: [
                        { key: "top", text: qsTr("Top") },
                        { key: "center", text: qsTr("Center") },
                        { key: "bottom", text: qsTr("Bottom") }
                    ]
                    Rectangle {
                        width: parent.width / 3
                        height: parent.height
                        color: (root.values["vAlign"] !== undefined ? root.values["vAlign"] : root.row.defTo) === modelData.key ? Theme.brandTint : Theme.bgInput
                        border.width: 1
                        border.color: Theme.strokeBase
                        Text {
                            anchors.centerIn: parent
                            text: modelData.text
                            color: (root.values["vAlign"] !== undefined ? root.values["vAlign"] : root.row.defTo) === modelData.key ? Theme.brandInk : Theme.fgMuted
                            font.family: Theme.fontUi
                            font.pixelSize: Theme.fsXs
                        }
                        MouseArea {
                            anchors.fill: parent
                            cursorShape: Qt.PointingHandCursor
                            onClicked: root.valueChanged("vAlign", modelData.key)
                        }
                    }
                }
            }
        }
    }

    // 高度范围（3D 显示设置）
    Row {
        id: rangeRow
        x: root.labelW + root.gap
        y: 0
        width: parent.width - root.labelW - root.gap
        spacing: 5
        visible: root.row.kind === "range"
        StyledField {
            width: (parent.width - 62) / 2 - 9
            height: UiEditorStyle.fieldRowHeight
            text: root.values[root.row.key] !== undefined ? String(root.values[root.row.key])
                : (root.row.def !== undefined ? root.row.def : "")
            onTextEdited: root.valueChanged(root.row.key, value)
        }
        Text {
            anchors.verticalCenter: parent.verticalCenter
            text: qsTr("to")
            color: Theme.fgFaint
            font.pixelSize: Theme.fsXs
        }
        StyledField {
            width: (parent.width - 62) / 2 - 9
            height: UiEditorStyle.fieldRowHeight
            text: root.values["rangeTo"] !== undefined ? String(root.values["rangeTo"])
                : (root.row.defTo !== undefined ? root.row.defTo : "")
            onTextEdited: root.valueChanged("rangeTo", value)
        }
        Rectangle {
            width: 52
            height: UiEditorStyle.fieldRowHeight
            radius: Theme.rMd
            color: Theme.bgSubtle
            border.width: 2
            border.color: Theme.strokeBase
            Text {
                anchors.centerIn: parent
                text: qsTr("Default")
                color: Theme.fgMuted
                font.pixelSize: Theme.fsXs
            }
            MouseArea {
                anchors.fill: parent
                cursorShape: Qt.PointingHandCursor
                onClicked: {
                    root.valueChanged(root.row.key, root.row.def)
                    root.valueChanged("rangeTo", root.row.defTo)
                }
            }
        }
    }

    // 复选框列表
    Column {
        id: checkColumn
        x: root.labelW + root.gap
        y: 4
        width: parent.width - root.labelW - root.gap
        spacing: 9
        visible: root.row.kind === "checks"
        Repeater {
            model: root.row.items !== undefined ? root.row.items : []
            Row {
                spacing: 8
                height: 20
                Rectangle {
                    width: 15
                    height: 15
                    anchors.verticalCenter: parent.verticalCenter
                    radius: 3
                    color: (root.values[modelData.key] !== undefined ? root.values[modelData.key] : modelData.def) ? Theme.brand : Theme.bgInput
                    border.width: 2
                    border.color: (root.values[modelData.key] !== undefined ? root.values[modelData.key] : modelData.def) ? Theme.brand : Theme.strokeStrong
                    Text {
                        anchors.centerIn: parent
                        visible: root.values[modelData.key] !== undefined ? root.values[modelData.key] : modelData.def
                        text: "✓"
                        color: Theme.fgOnPrimary
                        font.pixelSize: 10
                        font.weight: Font.Bold
                    }
                    MouseArea {
                        anchors.fill: parent
                        cursorShape: Qt.PointingHandCursor
                        onClicked: root.valueChanged(modelData.key, !(root.values[modelData.key] !== undefined ? root.values[modelData.key] : modelData.def))
                    }
                }
                Text {
                    anchors.verticalCenter: parent.verticalCenter
                    text: qsTr(modelData.label)
                    color: Theme.fgBase
                    font.family: Theme.fontUi
                    font.pixelSize: Theme.fsXs
                }
            }
        }
    }

    // 辅助说明（如「仅对 8 位图像有效」）
    Text {
        id: noteText
        x: root.labelW + root.gap
        anchors.top: textField.bottom
        anchors.topMargin: 3
        visible: root.row.note !== undefined && root.row.kind !== "checks"
        text: qsTr(root.row.note !== undefined ? root.row.note : "")
        color: Theme.fgFaint
        font.family: Theme.fontMono
        font.pixelSize: 9
    }

    // 字段预览行：格式文本等字段的即时效果预览
    Text {
        id: previewLine
        x: root.labelW + root.gap
        anchors.top: noteText.visible ? noteText.bottom : textField.bottom
        anchors.topMargin: 2
        width: parent.width - root.labelW - root.gap
        visible: root.row.preview !== undefined
        text: root.previewText
        color: root.previewFormatted.length > 0 ? Theme.brandInk : Theme.fgFaint
        font.family: Theme.fontUi
        font.pixelSize: 9
        elide: Text.ElideRight
    }
}
