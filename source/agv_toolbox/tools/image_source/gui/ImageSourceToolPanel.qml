import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtQuick.Dialogs

// ImageSourceTool 的 QML 配置面板：选择图像文件夹与格式，经控制器读写工具属性。
Control {
    id: root
    required property var toolController

    palette.window: "#10161f"
    palette.windowText: "#d8e2f0"
    palette.base: "#0b1017"
    palette.text: "#d8e2f0"
    palette.button: "#1c2739"
    palette.buttonText: "#d8e2f0"
    palette.placeholderText: "#5f6c80"

    background: Rectangle { color: root.palette.window }

    Component.onCompleted: {
        if(root.toolController){
            folderField.text = root.toolController.folder
            formatField.text = root.toolController.format
        }
    }

    Connections {
        target: root.toolController
        function onFolderChanged(){ folderField.text = root.toolController.folder }
        function onFormatChanged(){ formatField.text = root.toolController.format }
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 14
        spacing: 12

        RowLayout {
            Layout.fillWidth: true
            spacing: 8
            Label { text: qsTr("Folder"); Layout.preferredWidth: 60 }
            TextField {
                id: folderField
                Layout.fillWidth: true
                placeholderText: qsTr("Select image folder")
                onEditingFinished: if(root.toolController) root.toolController.folder = text
            }
            Button {
                text: qsTr("Browse")
                onClicked: folderDialog.open()
            }
        }

        RowLayout {
            Layout.fillWidth: true
            spacing: 8
            Label { text: qsTr("Format"); Layout.preferredWidth: 60 }
            TextField {
                id: formatField
                Layout.fillWidth: true
                placeholderText: "*.png;*.jpg"
                onEditingFinished: if(root.toolController) root.toolController.format = text
            }
        }

        Item { Layout.fillHeight: true }
    }

    FolderDialog {
        id: folderDialog
        title: qsTr("Select image folder")
        onAccepted: {
            if(root.toolController){
                root.toolController.folder = selectedFolder.toString().replace("file:///", "")
            }
        }
    }
}
