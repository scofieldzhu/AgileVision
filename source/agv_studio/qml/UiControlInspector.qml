import QtQuick
import QtQuick.Controls
import AgvUiKit 1.0

// 右侧属性检查器：按选中控件类型显示手册 2.4.1.1–2.4.1.8 参数，
// 并附带位置尺寸与控件层级列表，编辑即时回写画板。
Item {
    id: inspector
    width: UiEditorStyle.inspectorWidth
    height: parent.height

    property var control: ({})
    property var controls: []
    property color screenColor: UiEditorStyle.screenLightBg
    readonly property bool hasControl: control.id !== undefined && control.id !== ""
    readonly property var meta: UiEditorStyle.controlMeta(control.type !== undefined ? control.type : "")
    readonly property var props: control.prop !== undefined ? control.prop : ({})
    readonly property var sortedControls: {
        const arr = controls.slice()
        arr.sort((a, b) => (b.z !== undefined ? b.z : 2) - (a.z !== undefined ? a.z : 2))
        return arr
    }

    signal valueChanged(string id, string key, var value)
    signal geometryChanged(string id, string key, int value)
    signal selectRequested(string id)
    signal backgroundClicked()
    signal applyClicked()
    signal resetClicked()
    signal browseRequested(string key)

    Rectangle {
        anchors.fill: parent
        color: Theme.bgPanel
        border.width: 0
    }

    Rectangle {
        anchors.top: parent.top
        width: parent.width
        height: UiEditorStyle.headHeight
        color: Theme.bgSubtle
        Rectangle {
            anchors.bottom: parent.bottom
            width: parent.width
            height: 2
            color: Theme.strokeBase
        }
        Row {
            x: 12
            anchors.verticalCenter: parent.verticalCenter
            spacing: 8
            Rectangle {
                width: 22
                height: 22
                radius: Theme.rSm
                color: Theme.brandTint
                border.width: 1
                border.color: Theme.brand
                Text {
                    anchors.centerIn: parent
                    text: inspector.hasControl ? inspector.meta.tag.slice(0, 2) : "UI"
                    color: Theme.brandInk
                    font.family: Theme.fontMono
                    font.pixelSize: 9
                    font.weight: Font.DemiBold
                }
            }
            Text {
                anchors.verticalCenter: parent.verticalCenter
                text: inspector.hasControl ? inspector.meta.title : qsTr("Screen Properties")
                color: Theme.fgStrong
                font.family: Theme.fontUi
                font.pixelSize: Theme.fsSm
                font.weight: Font.DemiBold
            }
        }
        Text {
            anchors.right: parent.right
            anchors.rightMargin: 12
            anchors.verticalCenter: parent.verticalCenter
            text: inspector.hasControl ? inspector.meta.tag : "CANVAS"
            color: Theme.fgFaint
            font.family: Theme.fontMono
            font.pixelSize: Theme.fs2xs
            font.letterSpacing: 0.5
        }
    }

    Flickable {
        id: formFlick
        anchors.top: parent.top
        anchors.topMargin: UiEditorStyle.headHeight + 2
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: foot.top
        contentWidth: width
        contentHeight: formColumn.height + 24
        clip: true
        boundsBehavior: Flickable.StopAtBounds
        ScrollBar.vertical: ThinScrollBar {}

        Column {
            id: formColumn
            x: 14
            y: 14
            width: formFlick.width - 28
            spacing: 0

            // 选中控件时：显示对应控件设置字段
            Repeater {
                model: inspector.hasControl ? UiEditorStyle.fieldRows(control.type) : []
                delegate: UiFieldRow {
                    width: formColumn.width
                    row: modelData
                    values: inspector.props
                    onValueChanged: function(key, value) { inspector.valueChanged(inspector.control.id, key, value) }
                    onBrowseRequested: function(key) { inspector.browseRequested(key) }
                }
            }

            // 未选中控件时：画布属性
            Item {
                visible: !inspector.hasControl
                width: formColumn.width
                height: 70
                Text {
                    anchors.centerIn: parent
                    width: parent.width
                    horizontalAlignment: Text.AlignHCenter
                    text: qsTr("No control selected")
                    color: Theme.fgMuted
                    font.family: Theme.fontUi
                    font.pixelSize: Theme.fsSm
                    lineHeight: 1.6
                }
            }
            UiFieldRow {
                visible: !inspector.hasControl
                width: formColumn.width
                row: ({ key: "canvasBg", label: qsTr("Screen Background"), kind: "color", def: UiEditorStyle.screenLightBg })
                values: ({ canvasBg: inspector.screenColor })
                onValueChanged: inspector.backgroundClicked()
                onBrowseRequested: inspector.backgroundClicked()
            }
            Item {
                visible: !inspector.hasControl
                width: formColumn.width
                height: 54
                Rectangle {
                    anchors.fill: parent
                    anchors.margins: 2
                    radius: Theme.rMd
                    color: Theme.bgSubtle
                    border.width: 1
                    border.color: Theme.strokeSubtle
                }
                Grid {
                    anchors.fill: parent
                    anchors.margins: 10
                    columns: 2
                    rowSpacing: 4
                    columnSpacing: 8
                    Text {
                        text: qsTr("Screen") + "  " + UiEditorStyle.screenWidth + " × " + UiEditorStyle.screenHeight
                        color: Theme.fgFaint
                        font.family: Theme.fontMono
                        font.pixelSize: 9
                    }
                    Text {
                        text: qsTr("Grid") + "  " + UiEditorStyle.gridSize + " px"
                        color: Theme.fgFaint
                        font.family: Theme.fontMono
                        font.pixelSize: 9
                    }
                    Text {
                        text: qsTr("Controls") + "  " + inspector.controls.length
                        color: Theme.fgFaint
                        font.family: Theme.fontMono
                        font.pixelSize: 9
                    }
                    Text {
                        text: qsTr("Mode") + "  " + qsTr("Edit")
                        color: Theme.fgFaint
                        font.family: Theme.fontMono
                        font.pixelSize: 9
                    }
                }
            }

            // 分隔线
            Rectangle {
                visible: inspector.hasControl
                width: formColumn.width
                height: 2
                color: Theme.strokeBase
                anchors.margins: 10
            }

            // 位置与尺寸
            Text {
                visible: inspector.hasControl
                text: qsTr("Position & Size") + " (px)"
                color: Theme.fgMuted
                font.family: Theme.fontUi
                font.pixelSize: Theme.fsXs
            }
            Grid {
                visible: inspector.hasControl
                width: formColumn.width
                columns: 2
                rowSpacing: 7
                columnSpacing: 7
                anchors.topMargin: 6
                Repeater {
                    model: ["x", "y", "w", "h"]
                    Rectangle {
                        width: (formColumn.width - 7) / 2
                        height: UiEditorStyle.fieldRowHeight - 4
                        radius: Theme.rMd
                        color: Theme.bgInput
                        border.width: 2
                        border.color: Theme.strokeBase
                        Text {
                            x: 7
                            anchors.verticalCenter: parent.verticalCenter
                            text: modelData.toUpperCase()
                            color: Theme.fgFaint
                            font.family: Theme.fontMono
                            font.pixelSize: 10
                        }
                        TextInput {
                            anchors.left: parent.left
                            anchors.leftMargin: 22
                            anchors.right: parent.right
                            anchors.rightMargin: 6
                            anchors.verticalCenter: parent.verticalCenter
                            text: String(control[modelData] !== undefined ? control[modelData] : 0)
                            color: Theme.fgStrong
                            font.family: Theme.fontMono
                            font.pixelSize: Theme.fsXs
                            validator: IntValidator { bottom: 0; top: 4096 }
                            onEditingFinished: inspector.geometryChanged(inspector.control.id, modelData, Number(text) || 0)
                        }
                    }
                }
            }

            Rectangle {
                visible: inspector.hasControl
                width: formColumn.width
                height: 2
                color: Theme.strokeBase
                anchors.margins: 10
            }

            // 控件层级列表（顶层在前）
            Text {
                visible: inspector.hasControl
                text: qsTr("Control Layers") + " (" + inspector.controls.length + ")"
                color: Theme.fgMuted
                font.family: Theme.fontUi
                font.pixelSize: Theme.fsXs
            }
            Column {
                visible: inspector.hasControl
                width: formColumn.width
                spacing: 3
                anchors.topMargin: 6
                Repeater {
                    model: inspector.sortedControls
                    delegate: Rectangle {
                        property bool active: inspector.control.id === modelData.id
                        width: formColumn.width
                        height: 26
                        radius: Theme.rSm
                        color: active ? Theme.brandTint : "transparent"
                        border.width: active ? 1 : 0
                        border.color: Theme.brand
                        Row {
                            x: 8
                            anchors.verticalCenter: parent.verticalCenter
                            spacing: 7
                            Rectangle {
                                width: 6
                                height: 6
                                radius: 2
                                anchors.verticalCenter: parent.verticalCenter
                                color: Theme.brand
                            }
                            Text {
                                text: modelData.id + " · " + UiEditorStyle.controlMeta(modelData.type).tag
                                color: active ? Theme.brandInk : Theme.fgMuted
                                font.family: Theme.fontMono
                                font.pixelSize: 10
                            }
                        }
                        Text {
                            anchors.right: parent.right
                            anchors.rightMargin: 8
                            anchors.verticalCenter: parent.verticalCenter
                            text: "z" + (modelData.z !== undefined ? modelData.z : 2)
                            color: Theme.fgFaint
                            font.family: Theme.fontMono
                            font.pixelSize: 9
                        }
                        MouseArea {
                            anchors.fill: parent
                            cursorShape: Qt.PointingHandCursor
                            onClicked: inspector.selectRequested(modelData.id)
                        }
                    }
                }
            }
        }
    }

    Rectangle {
        id: foot
        anchors.bottom: parent.bottom
        width: parent.width
        height: 54
        color: Theme.bgSubtle
        border.width: 0
        Rectangle {
            anchors.top: parent.top
            width: parent.width
            height: 2
            color: Theme.strokeBase
        }
        Row {
            anchors.centerIn: parent
            spacing: 8
            AppButton {
                width: (inspector.width - 36) / 2
                text: qsTr("Apply")
                variant: "primary"
                onClicked: inspector.applyClicked()
            }
            AppButton {
                width: (inspector.width - 36) / 2
                text: qsTr("Reset")
                onClicked: inspector.resetClicked()
            }
        }
    }
}
