import QtQuick

// 2D / 3D 视图切换：外框 + 内部分段，选中段填青色。
Rectangle {
    id: segment
    property var options: []
    property int currentIndex: 0
    signal activated(int index)

    implicitWidth: options.length * 40 + 4
    implicitHeight: 30
    radius: Theme.rMd
    color: Theme.bgSubtle
    border.width: 2
    border.color: Theme.strokeBase
    clip: true

    Row {
        anchors.centerIn: parent
        Repeater {
            model: segment.options
            Item {
                width: 40
                height: 26
                Rectangle {
                    anchors.fill: parent
                    color: index === segment.currentIndex ? Theme.brand : (segMouse.containsMouse ? Theme.bgHover : "transparent")
                    Text {
                        anchors.centerIn: parent
                        text: modelData
                        color: index === segment.currentIndex ? Theme.fgOnPrimary : Theme.fgMuted
                        font.family: Theme.fontMono
                        font.pixelSize: Theme.fs2xs
                        font.weight: Font.Bold
                        font.letterSpacing: 0.6
                    }
                    Behavior on color { ColorAnimation { duration: Theme.tFast } }
                }
                Rectangle {
                    visible: index > 0
                    width: 2
                    height: parent.height
                    color: Theme.strokeBase
                }
                MouseArea {
                    id: segMouse
                    anchors.fill: parent
                    hoverEnabled: true
                    cursorShape: Qt.PointingHandCursor
                    onClicked: segment.activated(index)
                }
            }
        }
    }
}
