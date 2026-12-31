import QtQuick
import QtQuick.Controls
import AgvUiKit 1.0

// 控件设置模态对话框：双击画板控件或点击工具栏「设置」打开。
// 字段由 UiEditorStyle.fieldRows(type) 统一定义，与右侧检查器共享同一套表单组件。
Item {
    id: dialog
    property bool open: false
    property string controlType: ""
    property string controlId: ""
    property var values: ({})
    property var liveValues: ({})
    signal accepted(string id, var values)
    signal rejected()

    readonly property var meta: UiEditorStyle.controlMeta(controlType)
    readonly property var fieldRows: UiEditorStyle.fieldRows(controlType)
    readonly property int contentHeight: {
        let h = 0
        for(let i = 0; i < fieldRows.length; ++i){
            const row = fieldRows[i]
            if(row.kind === "checks")
                h += (row.items ? row.items.length : 0) * 24 + 16
            else
                h += UiEditorStyle.fieldRowHeight + 11 + (row.note !== undefined ? 18 : 0)
        }
        return h + 22
    }
    readonly property int dialogHeight: Math.min(parent ? parent.height - 60 : 560, 47 + Math.max(160, contentHeight) + 54)

    visible: open
    anchors.fill: parent
    z: 200

    function copyValues() {
        const copy = {}
        for(const key in values)
            copy[key] = values[key]
        liveValues = copy
    }
    function setField(key, value) {
        const copy = {}
        for(const k in liveValues)
            copy[k] = liveValues[k]
        copy[key] = value
        liveValues = copy
    }

    onOpenChanged: if(open) copyValues()

    // 遮罩
    Rectangle {
        anchors.fill: parent
        color: Theme.dark ? Qt.rgba(4 / 255, 10 / 255, 14 / 255, 0.72) : Qt.rgba(14 / 255, 32 / 255, 40 / 255, 0.36)
        MouseArea {
            anchors.fill: parent
            onClicked: dialog.rejected()
        }
    }

    // 对话框主体
    Rectangle {
        anchors.centerIn: parent
        width: UiEditorStyle.dialogWidth
        height: dialog.dialogHeight
        radius: Theme.rLg
        color: Theme.bgPanel
        border.width: 2
        border.color: Theme.strokeStrong
        clip: true

        // 顶部信号渐变条
        Rectangle {
            anchors.top: parent.top
            width: parent.width
            height: 3
            gradient: Gradient {
                orientation: Gradient.Horizontal
                GradientStop { position: 0; color: Theme.brand }
                GradientStop { position: 0.48; color: Theme.accent }
                GradientStop { position: 0.88; color: "transparent" }
            }
        }

        // 标题栏
        Rectangle {
            anchors.top: parent.top
            anchors.topMargin: 3
            width: parent.width
            height: UiEditorStyle.dialogHeadHeight
            color: Theme.bgSubtle
            Rectangle {
                anchors.bottom: parent.bottom
                width: parent.width
                height: 2
                color: Theme.strokeBase
            }
            Row {
                x: 14
                anchors.verticalCenter: parent.verticalCenter
                spacing: 8
                Rectangle {
                    width: 22
                    height: 22
                    radius: Theme.rSm
                    color: Theme.brandTint
                    border.width: 1
                    border.color: Theme.brand
                    AgvIcon {
                        anchors.centerIn: parent
                        width: 13
                        height: 13
                        name: dialog.meta.icon
                        color: Theme.brandInk
                    }
                }
                Text {
                    anchors.verticalCenter: parent.verticalCenter
                    text: dialog.meta.title
                    color: Theme.fgStrong
                    font.family: Theme.fontUi
                    font.pixelSize: Theme.fsMd
                    font.weight: Font.DemiBold
                }
            }
            Text {
                anchors.right: closeButton.left
                anchors.rightMargin: 9
                anchors.verticalCenter: parent.verticalCenter
                text: dialog.meta.sec
                color: Theme.fgFaint
                font.family: Theme.fontMono
                font.pixelSize: 9
                font.letterSpacing: 0.4
            }
            Rectangle {
                id: closeButton
                width: 24
                height: 24
                anchors.right: parent.right
                anchors.rightMargin: 12
                anchors.verticalCenter: parent.verticalCenter
                radius: Theme.rSm
                color: closeMouse.containsMouse ? Theme.dangerTint : "transparent"
                Text {
                    anchors.centerIn: parent
                    text: "×"
                    color: closeMouse.containsMouse ? Theme.danger : Theme.fgMuted
                    font.pixelSize: 16
                }
                MouseArea {
                    id: closeMouse
                    anchors.fill: parent
                    hoverEnabled: true
                    cursorShape: Qt.PointingHandCursor
                    onClicked: dialog.rejected()
                }
            }
        }

        // 表单区
        Flickable {
            id: formArea
            anchors.top: parent.top
            anchors.topMargin: 3 + UiEditorStyle.dialogHeadHeight + 2
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.bottom: parent.bottom
            anchors.bottomMargin: UiEditorStyle.dialogFootHeight
            contentWidth: width
            contentHeight: formColumn.height + 24
            clip: true
            boundsBehavior: Flickable.StopAtBounds
            ScrollBar.vertical: ThinScrollBar {}

            Column {
                id: formColumn
                x: 16
                y: 14
                width: formArea.width - 32
                spacing: 0
                Repeater {
                    model: dialog.fieldRows
                    delegate: UiFieldRow {
                        width: formColumn.width
                        row: modelData
                        values: dialog.liveValues
                        onValueChanged: function(key, value) { dialog.setField(key, value) }
                        onBrowseRequested: {
                            dialog.setField(key, dialog.liveValues[key] !== undefined ? dialog.liveValues[key] : "")
                            studio.notify(qsTr("Data link picker is not wired yet"))
                        }
                    }
                }
            }
        }

        // 底部操作栏
        Rectangle {
            anchors.bottom: parent.bottom
            width: parent.width
            height: UiEditorStyle.dialogFootHeight
            color: Theme.bgSubtle
            Rectangle {
                anchors.top: parent.top
                width: parent.width
                height: 2
                color: Theme.strokeBase
            }
            Text {
                x: 16
                anchors.verticalCenter: parent.verticalCenter
                text: qsTr("Double-click a control to open its settings")
                color: Theme.fgFaint
                font.family: Theme.fontMono
                font.pixelSize: 9
            }
            Row {
                anchors.right: parent.right
                anchors.rightMargin: 16
                anchors.verticalCenter: parent.verticalCenter
                spacing: 8
                AppButton {
                    width: 84
                    text: qsTr("Cancel")
                    onClicked: dialog.rejected()
                }
                AppButton {
                    width: 84
                    text: qsTr("OK")
                    variant: "primary"
                    onClicked: dialog.accepted(dialog.controlId, dialog.liveValues)
                }
            }
        }
    }
}
