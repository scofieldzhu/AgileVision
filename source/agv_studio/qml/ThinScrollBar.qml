import QtQuick
import QtQuick.Controls

// 细滚动条：只在内容溢出时出现，与深色仪器舱的描边风格一致。
ScrollBar {
    id: bar
    policy: ScrollBar.AsNeeded
    width: 6
    padding: 1

    contentItem: Rectangle {
        implicitWidth: 4
        radius: 2
        color: bar.pressed ? Theme.brand : Theme.strokeStrong
        opacity: bar.pressed ? 0.9 : 0.6
    }
    background: Item {}
}
