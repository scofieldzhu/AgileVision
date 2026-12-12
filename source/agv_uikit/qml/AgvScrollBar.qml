import QtQuick
import QtQuick.Controls

// 共享细滚动条：内容溢出时出现，配色跟随主题。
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
