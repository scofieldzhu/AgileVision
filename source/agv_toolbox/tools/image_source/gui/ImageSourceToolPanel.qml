import QtQuick
import QtQuick.Layouts
import QtQuick.Dialogs
import AgvUiKit 1.0

// ImageSourceTool 的 QML 配置面板：使用 AgvUiKit 共享控件，经控制器读写工具属性。
AgvPanel {
    id: root
    required property var toolController

    title: qsTr("Image Source")
    sideText: "TOOL PANEL"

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
        spacing: Theme.sp3

        AgvLabel {
            text: "IMAGE SOURCE"
            variant: "section"
        }

        AgvFormRow {
            Layout.fillWidth: true
            label: qsTr("Folder")
            RowLayout {
                anchors.fill: parent
                spacing: Theme.sp2
                AgvTextField {
                    id: folderField
                    Layout.fillWidth: true
                    mono: false
                    placeholder: qsTr("Select image folder")
                    onEditingFinished: if(root.toolController) root.toolController.folder = text
                }
                AgvButton {
                    text: qsTr("Browse")
                    iconName: "folder"
                    onClicked: folderDialog.open()
                }
            }
        }

        AgvFormRow {
            Layout.fillWidth: true
            label: qsTr("Format")
            AgvTextField {
                id: formatField
                anchors.fill: parent
                mono: true
                placeholder: "*.png;*.jpg"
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
