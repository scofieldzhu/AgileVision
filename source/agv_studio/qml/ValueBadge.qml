import QtQuick
import AgvUiKit 1.0

// 滑块右侧的数值框，与工具栏读数保持同一套等宽风格。
Rectangle {
    id: badge
    property string text: ""
    width: 64
    height: 32
    radius: Theme.rSm
    color: Theme.bgSubtle
    border.width: 2
    border.color: Theme.strokeBase

    Text {
        anchors.centerIn: parent
        text: badge.text
        color: Theme.brandInk
        font.family: Theme.fontMono
        font.pixelSize: Theme.fsSm
        font.weight: Font.Bold
    }
}
