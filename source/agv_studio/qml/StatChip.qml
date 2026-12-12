import QtQuick
import AgvUiKit 1.0

// 流程/方案属性里的统计卡片：标签 + 等宽数值。
Rectangle {
    id: chip
    property string label: ""
    property string value: "0"
    implicitHeight: 44
    radius: Theme.rSm
    color: Theme.bgSubtle
    border.width: 2
    border.color: Theme.strokeSubtle

    Column {
        x: 8
        anchors.verticalCenter: parent.verticalCenter
        spacing: 2
        Text {
            text: chip.label
            color: Theme.fgMuted
            font.family: Theme.fontUi
            font.pixelSize: Theme.fs2xs
        }
        Text {
            text: chip.value
            color: Theme.brandInk
            font.family: Theme.fontMono
            font.pixelSize: Theme.fsSm
            font.weight: Font.Bold
        }
    }
}
