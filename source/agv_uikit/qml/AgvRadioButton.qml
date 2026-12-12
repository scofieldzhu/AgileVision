import QtQuick

// 共享单选框：16px 圆环 + 实心圆点，可加入 AgvButtonGroup 实现互斥。
Item {
    id: radio
    property bool checked: false
    property var group: null
    property string text: ""
    signal toggled(bool value)

    implicitWidth: dot.width + (text.length > 0 ? label.implicitWidth + 8 : 0)
    implicitHeight: 20

    Component.onCompleted: {
        if(group && group.register)
            group.register(this)
    }
    Component.onDestruction: {
        if(group && group.unregister)
            group.unregister(this)
    }
    onCheckedChanged: {
        if(checked && group && group.select)
            group.select(this)
    }

    Rectangle {
        id: dot
        width: 16
        height: 16
        anchors.verticalCenter: parent.verticalCenter
        radius: 8
        color: Theme.bgInput
        border.width: 2
        border.color: radio.checked ? Theme.brand : Theme.strokeBase
        Behavior on border.color { ColorAnimation { duration: Theme.tFast } }
        Rectangle {
            width: 8
            height: 8
            radius: 4
            anchors.centerIn: parent
            color: Theme.brand
            visible: radio.checked
        }
        MouseArea {
            anchors.fill: parent
            cursorShape: Qt.PointingHandCursor
            onClicked: {
                if(!radio.checked){
                    radio.checked = true
                    radio.toggled(true)
                }
            }
        }
    }
    Text {
        id: label
        anchors.left: dot.right
        anchors.leftMargin: 8
        anchors.verticalCenter: parent.verticalCenter
        visible: text.length > 0
        text: radio.text
        color: Theme.fgBase
        font.family: Theme.fontUi
        font.pixelSize: Theme.fsSm
    }
}
