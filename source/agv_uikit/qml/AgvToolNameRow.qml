import QtQuick

// 共享工具名称编辑行：属性面板顶部修改 Tool 实例名（UTF-8，可输入中文）。
// toolController 需暴露 read/write property string toolName（NOTIFY toolNameChanged）；
// 未注入控制器（纯预览）时只读展示 previewName。
Item {
    id: root
    property var toolController: null
    property string previewName: ""
    property string label: qsTr("Tool name")
    readonly property string currentName: root.toolController ? root.toolController.toolName : root.previewName
    implicitHeight: row.implicitHeight
    width: parent ? parent.width : 0

    onCurrentNameChanged: nameField.text = root.currentName
    Component.onCompleted: nameField.text = root.currentName

    Connections {
        target: root.toolController
        function onToolNameChanged(){
            nameField.text = root.toolController ? root.toolController.toolName : root.previewName
        }
    }

    AgvFormRow {
        id: row
        anchors.left: parent.left
        anchors.right: parent.right
        label: root.label
        labelWidth: 68
        AgvTextField {
            id: nameField
            anchors.fill: parent
            mono: false
            readOnly: root.toolController === null
            placeholder: qsTr("Enter tool name")
            onEditingFinished: {
                if(root.toolController){
                    var next = text.trim()
                    if(next.length > 0){
                        root.toolController.toolName = next
                    }
                    nameField.text = root.toolController.toolName
                }
            }
        }
    }
}
