import QtQuick
import AgvUiKit 1.0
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
            FieldLabel { text: qsTr("Scheme Name") }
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
                FieldLabel { text: qsTr("Version") }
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
                FieldLabel { text: qsTr("Created Date") }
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
            FieldLabel { text: qsTr("Scheme Description") }
            StyledField {
                id: descField
                width: parent.width
                text: studio.scheme.desc
                onTextEdited: studio.setSchemeValue("desc", text)
            }
        }

        FieldLabel { text: qsTr("Modbus TCP Communication") }

        Row {
            width: parent.width
            spacing: 8
            Column {
                width: (parent.width - 8) / 2
                spacing: 4
                FieldLabel { text: qsTr("Local IP · Client") }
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
                FieldLabel { text: qsTr("PLC IP · Server") }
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
                FieldLabel { text: qsTr("Port") }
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
                FieldLabel { text: qsTr("Slave ID") }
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
            FieldLabel { text: qsTr("Target Cycle Time") }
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
                text: qsTr("Auto-save Run Results")
                color: Theme.fgBase
                font.family: Theme.fontUi
                font.pixelSize: Theme.fsSm
            }
        }

        Column {
            width: parent.width
            spacing: 4
            FieldLabel { text: qsTr("Scheme Statistics") }
            Row {
                width: parent.width
                spacing: 8
                StatChip {
                    width: (parent.width - 8) / 2
                    label: qsTr("Processes")
                    value: studio.scheme.flowCount
                }
                StatChip {
                    width: (parent.width - 8) / 2
                    label: qsTr("Total Tools")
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
                text: qsTr("Apply Scheme")
                variant: "primary"
                width: (parent.width - 8) / 2
                onClicked: studio.applyScheme()
            }
            AppButton {
                text: qsTr("Reset")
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
