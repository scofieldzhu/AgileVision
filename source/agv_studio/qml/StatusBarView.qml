import QtQuick
import AgvUiKit 1.0

// 底部状态条：运行态 / 帧率 / 计数 / PLC / 时钟。
Rectangle {
    id: bar
    height: 34
    color: Theme.bgPanel
    gradient: Gradient {
        GradientStop { position: 0; color: Theme.bgPanel }
        GradientStop { position: 1; color: Theme.bgSubtle }
    }

    property string clockText: ""

    Rectangle {
        anchors.top: parent.top
        width: parent.width
        height: 2
        color: Theme.strokeBase
    }

    Row {
        x: 16
        anchors.verticalCenter: parent.verticalCenter
        spacing: 14

        Row {
            spacing: 6
            anchors.verticalCenter: parent.verticalCenter
            Rectangle {
                width: 6
                height: 6
                radius: 3
                anchors.verticalCenter: parent.verticalCenter
                color: studio.runMode === "Looping" ? Theme.accent
                    : (studio.runMode === "Single" ? Theme.warning : Theme.success)
                Behavior on color { ColorAnimation { duration: Theme.tFast } }
            }
            Text {
                anchors.verticalCenter: parent.verticalCenter
                text: studio.runMode === "Looping" ? qsTr("Looping")
                    : (studio.runMode === "Single" ? qsTr("Single Run") : qsTr("Ready"))
                color: Theme.fgMuted
                font.family: Theme.fontMono
                font.pixelSize: Theme.fs2xs
            }
        }
        Rectangle { width: 2; height: 12; color: Theme.strokeBase; anchors.verticalCenter: parent.verticalCenter }
        Text {
            anchors.verticalCenter: parent.verticalCenter
            text: qsTr("Frame ") + studio.stats.frame
            color: Theme.fgMuted
            font.family: Theme.fontMono
            font.pixelSize: Theme.fs2xs
        }
        Text {
            anchors.verticalCenter: parent.verticalCenter
            text: studio.stats.fps + " fps"
            color: Theme.fgMuted
            font.family: Theme.fontMono
            font.pixelSize: Theme.fs2xs
        }
        Rectangle { width: 2; height: 12; color: Theme.strokeBase; anchors.verticalCenter: parent.verticalCenter }
        Text {
            anchors.verticalCenter: parent.verticalCenter
            text: qsTr("Count ") + studio.stats.total.toLocaleString(Qt.locale("en_US"), "f", 0)
            color: Theme.fgMuted
            font.family: Theme.fontMono
            font.pixelSize: Theme.fs2xs
        }
    }

    Row {
        anchors.right: parent.right
        anchors.rightMargin: 16
        anchors.verticalCenter: parent.verticalCenter
        spacing: 14

        Row {
            spacing: 6
            anchors.verticalCenter: parent.verticalCenter
            Rectangle { width: 6; height: 6; radius: 3; color: Theme.success; anchors.verticalCenter: parent.verticalCenter }
            Text {
                anchors.verticalCenter: parent.verticalCenter
                text: "OK " + studio.stats.ok.toLocaleString(Qt.locale("en_US"), "f", 0)
                color: Theme.fgMuted
                font.family: Theme.fontMono
                font.pixelSize: Theme.fs2xs
            }
        }
        Row {
            spacing: 6
            anchors.verticalCenter: parent.verticalCenter
            Rectangle { width: 6; height: 6; radius: 3; color: Theme.danger; anchors.verticalCenter: parent.verticalCenter }
            Text {
                anchors.verticalCenter: parent.verticalCenter
                text: "NG " + studio.stats.ng.toLocaleString(Qt.locale("en_US"), "f", 0)
                color: Theme.fgMuted
                font.family: Theme.fontMono
                font.pixelSize: Theme.fs2xs
            }
        }
        Rectangle { width: 2; height: 12; color: Theme.strokeBase; anchors.verticalCenter: parent.verticalCenter }
        Row {
            spacing: 6
            anchors.verticalCenter: parent.verticalCenter
            Rectangle { width: 6; height: 6; radius: 3; color: Theme.brand; anchors.verticalCenter: parent.verticalCenter }
            Text {
                anchors.verticalCenter: parent.verticalCenter
                text: qsTr("PLC Connected")
                color: Theme.fgMuted
                font.family: Theme.fontMono
                font.pixelSize: Theme.fs2xs
            }
        }
        Text {
            anchors.verticalCenter: parent.verticalCenter
            text: bar.clockText
            color: Theme.fgMuted
            font.family: Theme.fontMono
            font.pixelSize: Theme.fs2xs
        }
    }

    function updateClock() {
        var d = new Date()
        clockText = ("0" + d.getHours()).slice(-2) + ":" + ("0" + d.getMinutes()).slice(-2) + ":" + ("0" + d.getSeconds()).slice(-2)
    }
    Component.onCompleted: updateClock()
    Timer {
        interval: 1000
        running: true
        repeat: true
        onTriggered: bar.updateClock()
    }
}
