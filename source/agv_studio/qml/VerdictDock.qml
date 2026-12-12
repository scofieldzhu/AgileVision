import QtQuick
import AgvUiKit 1.0

// 02 · 本帧判定：OK / NG 大信号 + 四项读数。
DockFrame {
    id: dock
    index: "02"
    title: qsTr("Frame Verdict")
    sideText: qsTr("Live")
    collapsible: true
    collapsedTitle: qsTr("Frame Verdict")
    readonly property bool ok: studio.frame.ok

    Column {
        x: 14
        y: 14
        width: parent.width - 28
        spacing: 0

        Rectangle {
            width: parent.width
            height: 86
            radius: Theme.rLg
            border.width: 2
            border.color: dock.ok ? Theme.alpha(Theme.success, 0.42) : Theme.alpha(Theme.danger, 0.5)
            gradient: Gradient {
                GradientStop { position: 0; color: dock.ok ? Theme.successTint : Theme.dangerTint }
                GradientStop { position: 1; color: "transparent" }
            }

            Row {
                x: 12
                anchors.verticalCenter: parent.verticalCenter
                spacing: 12
                Rectangle {
                    width: 48
                    height: 48
                    radius: 6
                    color: dock.ok ? Theme.success : Theme.danger
                    border.width: 2
                    border.color: Theme.alpha(Theme.fgStrong, 0.25)
                    AgvIcon {
                        anchors.centerIn: parent
                        width: 25
                        height: 25
                        name: dock.ok ? "check" : "cross"
                        color: dock.ok ? "#06251A" : Theme.fgOnSignal
                    }
                }
                Column {
                    anchors.verticalCenter: parent.verticalCenter
                    spacing: 4
                    Text {
                        text: dock.ok ? "OK" : "NG"
                        color: dock.ok ? Theme.success : Theme.danger
                        font.family: Theme.fontDisplay
                        font.pixelSize: Theme.fs2xl
                        font.weight: Font.Bold
                        font.letterSpacing: 0.5
                    }
                    Text {
                        width: parent.width
                        text: studio.frame.subtitle
                        color: Theme.fgMuted
                        font.family: Theme.fontUi
                        font.pixelSize: Theme.fs2xs
                    }
                }
            }
        }

        Item { width: 1; height: 8 }

        Repeater {
            model: [
                { label: qsTr("Match Score"), value: studio.frame.score },
                { label: qsTr("Position"), value: studio.frame.pos },
                { label: qsTr("Defect Count"), value: studio.frame.defects },
                { label: qsTr("Detection Time"), value: studio.frame.time }
            ]
            Item {
                width: parent.width
                height: 34
                Text {
                    anchors.left: parent.left
                    anchors.verticalCenter: parent.verticalCenter
                    text: modelData.label
                    color: Theme.fgMuted
                    font.family: Theme.fontUi
                    font.pixelSize: Theme.fsXs
                }
                Text {
                    anchors.right: parent.right
                    anchors.verticalCenter: parent.verticalCenter
                    text: modelData.value
                    color: Theme.fgStrong
                    font.family: Theme.fontMono
                    font.pixelSize: Theme.fsSm
                    font.weight: Font.Bold
                }
                Rectangle {
                    anchors.bottom: parent.bottom
                    width: parent.width
                    height: 2
                    color: Theme.strokeSubtle
                }
            }
        }
    }
}
