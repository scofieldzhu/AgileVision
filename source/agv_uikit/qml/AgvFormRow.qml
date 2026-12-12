import QtQuick

// 共享表单行：左侧固定宽度标签 + 右侧控件槽，行高与输入控件一致。
Item {
    id: row
    property string label: ""
    property int labelWidth: 68
    property int spacing: Theme.sp2
    default property alias field: fieldSlot.data

    implicitHeight: 34

    AgvLabel {
        id: labelItem
        anchors.left: parent.left
        anchors.verticalCenter: parent.verticalCenter
        width: row.labelWidth
        text: row.label
    }
    Item {
        id: fieldSlot
        anchors.left: labelItem.right
        anchors.leftMargin: row.spacing
        anchors.right: parent.right
        anchors.verticalCenter: parent.verticalCenter
        height: parent.height
    }
}
