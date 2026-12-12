import QtQuick

// 共享复选框：18px 方框，选中填品牌色并显示对勾。
Item {
    id: check
    property bool checked: false
    property string text: ""
    signal toggled(bool value)

    implicitHeight: 20
    implicitWidth: box.width + (text.length > 0 ? textItem.implicitWidth + 8 : 0)

    Rectangle {
        id: box
        width: 16
        height: 16
        anchors.verticalCenter: parent.verticalCenter
        radius: Theme.rSm
        color: check.checked ? Theme.brand : Theme.bgInput
        border.width: 2
        border.color: check.checked ? Theme.brand : Theme.strokeBase
        Behavior on color { ColorAnimation { duration: Theme.tFast } }
        AgvIcon {
            anchors.centerIn: parent
            width: 12
            height: 12
            name: "check"
            visible: check.checked
            color: Theme.fgOnPrimary
        }
        MouseArea {
            anchors.fill: parent
            cursorShape: Qt.PointingHandCursor
            onClicked: check.toggled(!check.checked)
        }
    }
    Text {
        id: textItem
        anchors.left: box.right
        anchors.leftMargin: 8
        anchors.verticalCenter: parent.verticalCenter
        visible: text.length > 0
        text: check.text
        color: Theme.fgBase
        font.family: Theme.fontUi
        font.pixelSize: Theme.fsSm
    }
}
