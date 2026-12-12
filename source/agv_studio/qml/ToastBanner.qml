import QtQuick
import AgvUiKit 1.0

// 右下角轻提示：设计稿的 toast，2s 后自动收起。
Item {
    id: toast
    property string text: ""
    property bool shown: false
    implicitWidth: content.implicitWidth + 32
    implicitHeight: 40
    opacity: shown ? 1 : 0
    visible: opacity > 0.01
    Behavior on opacity { NumberAnimation { duration: Theme.tBase } }

    function show(message) {
        text = message
        shown = true
        hideTimer.restart()
    }

    Timer {
        id: hideTimer
        interval: 1800
        onTriggered: toast.shown = false
    }

    Rectangle {
        id: surface
        anchors.fill: parent
        radius: Theme.rMd
        color: Theme.fgStrong
        Row {
            id: content
            anchors.centerIn: parent
            spacing: 9
            Rectangle {
                width: 6
                height: 6
                radius: 3
                y: (content.height - height) / 2
                color: Theme.brand
            }
            Text {
                text: toast.text
                color: Theme.bgPanel
                font.family: Theme.fontUi
                font.pixelSize: Theme.fsSm
                font.weight: Font.DemiBold
            }
        }
    }
}
