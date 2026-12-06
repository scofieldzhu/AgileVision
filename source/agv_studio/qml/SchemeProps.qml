import QtQuick
import QtQuick.Controls

// 方案属性：名称/版本/描述 + Modbus TCP + 节拍 + 统计（设计稿 .flow-props）。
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
            FieldLabel { text: "方案名称" }
            StyledField {
                id: nameField
                width: parent.width
                text: studio.scheme.name
                onTextEdited: studio.setSchemeValue("name", text)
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
                    text: studio.scheme.version
                    onTextEdited: studio.setSchemeValue("version", text)
                }
            }
            Column {
                width: (parent.width - 8) / 2
                spacing: 4
                FieldLabel { text: "创建日期" }
                StyledField {
                    id: createdField
                    width: parent.width
                    readOnly: true
                    text: studio.scheme.created
                }
            }
        }

        Column {
            width: parent.width
            spacing: 4
            FieldLabel { text: "方案描述" }
            StyledField {
                id: descField
                width: parent.width
                text: studio.scheme.desc
                onTextEdited: studio.setSchemeValue("desc", text)
            }
        }

        FieldLabel { text: "Modbus TCP 通信" }

        Row {
            width: parent.width
            spacing: 8
            Column {
                width: (parent.width - 8) / 2
                spacing: 4
                FieldLabel { text: "本机 IP · Client" }
                StyledField {
                    id: pcIpField
                    width: parent.width
                    text: studio.scheme.pcIp
                    onTextEdited: studio.setSchemeValue("pcIp", text)
                }
            }
            Column {
                width: (parent.width - 8) / 2
                spacing: 4
                FieldLabel { text: "PLC IP · Server" }
                StyledField {
                    id: plcIpField
                    width: parent.width
                    text: studio.scheme.plcIp
                    onTextEdited: studio.setSchemeValue("plcIp", text)
                }
            }
        }

        Row {
            width: parent.width
            spacing: 8
            Column {
                width: (parent.width - 8) / 2
                spacing: 4
                FieldLabel { text: "端口" }
                StyledField {
                    id: portField
                    width: parent.width
                    text: studio.scheme.port
                    horizontalAlignment: TextInput.AlignLeft
                    onTextEdited: studio.setSchemeValue("port", parseInt(text, 10) || 0)
                }
            }
            Column {
                width: (parent.width - 8) / 2
                spacing: 4
                FieldLabel { text: "从站地址" }
                StyledField {
                    id: slaveField
                    width: parent.width
                    text: studio.scheme.slaveId
                    onTextEdited: studio.setSchemeValue("slaveId", parseInt(text, 10) || 0)
                }
            }
        }

        Column {
            width: parent.width
            spacing: 4
            FieldLabel { text: "目标节拍" }
            Row {
                width: parent.width
                spacing: 10
                StyledSlider {
                    id: cycleSlider
                    width: parent.width - 74
                    height: 32
                    minimum: 40
                    maximum: 500
                    step: 10
                    decimals: 0
                    value: studio.scheme.cycle
                    onValueEdited: studio.setSchemeValue("cycle", v)
                }
                ValueBadge {
                    text: Number(cycleSlider.value).toFixed(0) + " ms"
                }
            }
        }

        Item {
            width: parent.width
            height: 28
            StyledSwitch {
                id: autoSaveSwitch
                anchors.verticalCenter: parent.verticalCenter
                checked: studio.scheme.autoSave
                onToggled: studio.setSchemeValue("autoSave", v)
            }
            Text {
                anchors.left: autoSaveSwitch.right
                anchors.leftMargin: 10
                anchors.verticalCenter: parent.verticalCenter
                text: "自动保存运行结果"
                color: Theme.fgBase
                font.family: Theme.fontUi
                font.pixelSize: Theme.fsSm
            }
        }

        Column {
            width: parent.width
            spacing: 4
            FieldLabel { text: "方案统计" }
            Row {
                width: parent.width
                spacing: 8
                StatChip {
                    width: (parent.width - 8) / 2
                    label: "流程"
                    value: studio.scheme.flowCount
                }
                StatChip {
                    width: (parent.width - 8) / 2
                    label: "工具总数"
                    value: studio.scheme.toolCount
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
                text: "应用方案"
                variant: "primary"
                width: (parent.width - 8) / 2
                onClicked: studio.applyScheme()
            }
            AppButton {
                text: "重置"
                width: (parent.width - 8) / 2
                onClicked: studio.resetScheme()
            }
        }
    }

    Connections {
        target: studio
        function onSchemeChanged() {
            if(!nameField.inputItem.activeFocus)
                nameField.text = studio.scheme.name
            if(!versionField.inputItem.activeFocus)
                versionField.text = studio.scheme.version
            if(!createdField.inputItem.activeFocus)
                createdField.text = studio.scheme.created
            if(!descField.inputItem.activeFocus)
                descField.text = studio.scheme.desc
            if(!pcIpField.inputItem.activeFocus)
                pcIpField.text = studio.scheme.pcIp
            if(!plcIpField.inputItem.activeFocus)
                plcIpField.text = studio.scheme.plcIp
            if(!portField.inputItem.activeFocus)
                portField.text = studio.scheme.port
            if(!slaveField.inputItem.activeFocus)
                slaveField.text = studio.scheme.slaveId
            cycleSlider.value = studio.scheme.cycle
            autoSaveSwitch.checked = studio.scheme.autoSave
        }
    }
}
