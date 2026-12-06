import QtQuick
import QtQuick.Controls

// 流程属性：名称/版本/运行模式/描述 + 重试与超时 + 统计（设计稿 .flow-props）。
Flickable {
    id: root
    clip: true
    contentWidth: width
    contentHeight: form.height + 24
    boundsBehavior: Flickable.StopAtBounds
    ScrollBar.vertical: ThinScrollBar {}

    Column {
        id: form
        x: 14
        y: 12
        width: root.width - 28
        spacing: 9

        Column {
            width: parent.width
            spacing: 4
            FieldLabel { text: "流程名称" }
            StyledField {
                id: nameField
                width: parent.width
                text: studio.flowMeta.name
                onTextEdited: studio.setFlowMetaValue("name", text)
            }
        }

        Row {
            width: parent.width
            spacing: 8
            Column {
                width: (parent.width - 8) / 2
                spacing: 4
                FieldLabel { text: "版本号" }
                StyledField {
                    id: versionField
                    width: parent.width
                    text: studio.flowMeta.version
                    onTextEdited: studio.setFlowMetaValue("version", text)
                }
            }
            Column {
                width: (parent.width - 8) / 2
                spacing: 4
                FieldLabel { text: "运行模式" }
                StyledCombo {
                    id: modeCombo
                    width: parent.width
                    options: ["连续运行", "触发运行", "单次运行"]
                    value: studio.flowMeta.mode
                    onSelected: function(v) { studio.setFlowMetaValue("mode", v) }
                }
            }
        }

        Column {
            width: parent.width
            spacing: 4
            FieldLabel { text: "流程描述" }
            StyledField {
                id: descField
                width: parent.width
                text: studio.flowMeta.desc
                onTextEdited: studio.setFlowMetaValue("desc", text)
            }
        }

        Column {
            width: parent.width
            spacing: 4
            FieldLabel { text: "失败重试" }
            Row {
                width: parent.width
                spacing: 10
                StyledSlider {
                    id: retrySlider
                    width: parent.width - 74
                    height: 32
                    minimum: 0
                    maximum: 5
                    step: 1
                    decimals: 0
                    value: studio.flowMeta.retry
                    onValueEdited: studio.setFlowMetaValue("retry", v)
                }
                ValueBadge {
                    text: Number(retrySlider.value).toFixed(0) + " 次"
                }
            }
        }

        Row {
            width: parent.width
            spacing: 8
            Column {
                width: (parent.width - 8) / 2
                Item {
                    width: parent.width
                    height: 28
                    StyledSwitch {
                        id: timeoutSwitch
                        anchors.verticalCenter: parent.verticalCenter
                        checked: studio.flowMeta.timeout
                        onToggled: studio.setFlowMetaValue("timeout", v)
                    }
                    Text {
                        anchors.left: timeoutSwitch.right
                        anchors.leftMargin: 8
                        anchors.verticalCenter: parent.verticalCenter
                        text: "超时保护"
                        color: Theme.fgBase
                        font.family: Theme.fontUi
                        font.pixelSize: Theme.fsSm
                    }
                }
            }
            Column {
                width: (parent.width - 8) / 2
                spacing: 4
                FieldLabel { text: "流程统计" }
                Row {
                    width: parent.width
                    spacing: 6
                    StatChip {
                        width: (parent.width - 6) / 2
                        label: "工具"
                        value: studio.flowMeta.toolCount
                    }
                    StatChip {
                        width: (parent.width - 6) / 2
                        label: "连线"
                        value: studio.flowMeta.edgeCount
                    }
                }
            }
        }

        Rectangle {
            width: parent.width
            height: 2
            y: 2
            color: Theme.strokeBase
        }

        Row {
            width: parent.width
            spacing: 8
            AppButton {
                text: "应用到流程"
                variant: "primary"
                width: (parent.width - 8) / 2
                onClicked: studio.applyFlowMeta()
            }
            AppButton {
                text: "重置"
                width: (parent.width - 8) / 2
                onClicked: studio.resetFlowMeta()
            }
        }
    }

    Connections {
        target: studio
        function onFlowMetaChanged() {
            if(!nameField.inputItem.activeFocus)
                nameField.text = studio.flowMeta.name
            if(!versionField.inputItem.activeFocus)
                versionField.text = studio.flowMeta.version
            if(!descField.inputItem.activeFocus)
                descField.text = studio.flowMeta.desc
            modeCombo.value = studio.flowMeta.mode
            retrySlider.value = studio.flowMeta.retry
            timeoutSwitch.checked = studio.flowMeta.timeout
        }
    }
}
