import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtQuick.Dialogs
import Qt.labs.folderlistmodel 2.4
import AgvUiKit 1.0

// ImageSourceTool 的 QML 配置面板：目录 / 格式 / 扫描预览 / 帧浏览。
// folder 与 format 双向绑定控制器（真实属性）；帧浏览为运行时预览，不写回工具。
AgvPanel {
    id: root
    required property var toolController

    title: qsTr("Image Source")

    // 预览态：帧游标与循环开关，仅供面板预览，不影响引擎运行时的游标推进。
    property int previewIndex: 0
    property bool previewLoop: true
    property string folderUrl: folderModel.folder
    property string previewName: qsTr("No frame")
    property string previewPath: ""
    // 格式字符串是 chip 选择与扫描过滤器的单一事实源，直接同步控制器。
    property string formatString: ""
    readonly property int scanCount: folderModel.count

    // 格式 chip 定义：value 与 format 字符串中的片段一一对应。
    readonly property var formatChips: [
        { label: "PNG", value: "*.png" },
        { label: "JPG", value: "*.jpg" },
        { label: "JPEG", value: "*.jpeg" },
        { label: "BMP", value: "*.bmp" },
        { label: "TIF", value: "*.tif" }
    ]

    function toFolderUrl(path) {
        var trimmed = path.trim();
        if(trimmed.length === 0){
            return "";
        }
        if(trimmed.indexOf("file:") === 0){
            return trimmed;
        }
        return "file:///" + trimmed.replace(/\\/g, "/");
    }

    function formatActive(value) {
        return root.formatString.toLowerCase().indexOf(value) >= 0;
    }

    // 切换格式 chip：把选中项拼成分号分隔字符串，写回控制器与输入框。
    function toggleFormat(value) {
        var parts = [];
        for(var i = 0; i < root.formatChips.length; ++i){
            var chip = root.formatChips[i];
            var on = chip.value === value ? !formatActive(chip.value) : formatActive(chip.value);
            if(on){
                parts.push(chip.value);
            }
        }
        var next = parts.join(";");
        root.formatString = next;
        if(root.toolController){
            root.toolController.format = next;
        }
    }

    // 扫描目录：重置预览游标，文件夹模型通过 nameFilters 过滤。
    function refreshScan() {
        previewIndex = 0;
        previewName = qsTr("No frame");
        previewPath = "";
        folderModel.folder = "";
        folderModel.folder = toFolderUrl(folderField.text);
    }

    Component.onCompleted: {
        if(root.toolController){
            folderField.text = root.toolController.folder
            root.formatString = root.toolController.format
        }
        folderModel.folder = toFolderUrl(folderField.text)
    }

    Connections {
        target: root.toolController
        function onFolderChanged(){
            folderField.text = root.toolController.folder
            folderModel.folder = toFolderUrl(folderField.text)
            previewIndex = 0
        }
        function onFormatChanged(){
            root.formatString = root.toolController.format
        }
    }

    FolderListModel {
        id: folderModel
        showDirs: false
        showDotAndDotDot: false
        nameFilters: root.formatString.length > 0 ? root.formatString.split(";") : ["*"]
        sortField: FolderListModel.Name
    }

    Flickable {
        anchors.fill: parent
        contentWidth: width
        contentHeight: contentColumn.implicitHeight + 8
        clip: true
        boundsBehavior: Flickable.StopAtBounds

        Column {
            id: contentColumn
            anchors.left: parent.left
            anchors.right: parent.right
            spacing: Theme.sp3

            // ---- 00 工具名称 ----
            AgvToolNameRow {
                width: parent.width
                toolController: root.toolController
                previewName: qsTr("Image Source")
            }

            // ---- 01 目录与浏览 ----
            AgvLabel { text: qsTr("SOURCE FOLDER"); variant: "section" }

            AgvFormRow {
                width: parent.width
                label: qsTr("Path")
                labelWidth: 52
                RowLayout {
                    anchors.fill: parent
                    spacing: Theme.sp2
                    AgvTextField {
                        id: folderField
                        Layout.fillWidth: true
                        mono: false
                        placeholder: qsTr("Select image folder")
                        onEditingFinished: {
                            if(root.toolController){
                                root.toolController.folder = text
                            }
                            root.refreshScan()
                        }
                    }
                    AgvButton {
                        text: qsTr("Browse")
                        iconName: "folder"
                        onClicked: folderDialog.open()
                    }
                }
            }

            // ---- 02 格式筛选 ----
            AgvLabel { text: qsTr("FILE FORMAT"); variant: "section" }

            RowLayout {
                anchors.left: parent.left
                anchors.right: parent.right
                spacing: 5
                Repeater {
                    model: root.formatChips
                    Rectangle {
                        id: chip
                        Layout.fillWidth: true
                        height: 26
                        radius: Theme.rSm
                        color: root.formatActive(modelData.value) ? Theme.brandTint : Theme.bgSubtle
                        border.width: 1
                        border.color: root.formatActive(modelData.value) ? Theme.brand : Theme.strokeBase
                        Text {
                            anchors.centerIn: parent
                            text: modelData.label
                            color: root.formatActive(modelData.value) ? Theme.brandInk : Theme.fgMuted
                            font.family: Theme.fontMono
                            font.pixelSize: Theme.fs2xs
                            font.weight: root.formatActive(modelData.value) ? Font.Bold : Font.Normal
                        }
                        MouseArea {
                            anchors.fill: parent
                            cursorShape: Qt.PointingHandCursor
                            onClicked: root.toggleFormat(modelData.value)
                        }
                    }
                }
            }

            // ---- 03 扫描统计 ----
            AgvLabel { text: qsTr("SCAN RESULT"); variant: "section" }

            Rectangle {
                anchors.left: parent.left
                anchors.right: parent.right
                height: 54
                radius: Theme.rMd
                color: Theme.bgSubtle
                border.width: 1
                border.color: Theme.strokeBase

                RowLayout {
                    anchors.fill: parent
                    anchors.margins: 8
                    spacing: 4
                    Column {
                        Layout.preferredWidth: 62
                        Layout.alignment: Qt.AlignVCenter
                        Text {
                            text: String(root.scanCount)
                            color: Theme.brandInk
                            font.family: Theme.fontMono
                            font.pixelSize: Theme.fsLg
                            font.weight: Font.Bold
                        }
                        Text {
                            text: qsTr("FRAMES")
                            color: Theme.fgFaint
                            font.family: Theme.fontMono
                            font.pixelSize: 9
                            font.letterSpacing: 0.6
                        }
                    }
                    Rectangle { Layout.preferredWidth: 1; Layout.fillHeight: true; color: Theme.strokeBase }
                    Column {
                        Layout.fillWidth: true
                        Layout.alignment: Qt.AlignVCenter
                        Text {
                            text: root.scanCount > 0 ? (root.previewIndex + 1) + " / " + root.scanCount : "— / —"
                            color: Theme.fgStrong
                            font.family: Theme.fontMono
                            font.pixelSize: Theme.fsSm
                        }
                        Text {
                            text: qsTr("CURSOR")
                            color: Theme.fgFaint
                            font.family: Theme.fontMono
                            font.pixelSize: 9
                            font.letterSpacing: 0.6
                        }
                    }
                    AgvButton {
                        iconName: "refresh"
                        iconOnly: true
                        onClicked: root.refreshScan()
                    }
                }
            }

            // ---- 04 循环预览（位于帧列表上方）----
            RowLayout {
                anchors.left: parent.left
                anchors.right: parent.right
                spacing: Theme.sp2
                Text {
                    text: qsTr("Loop preview")
                    color: Theme.fgMuted
                    font.family: Theme.fontUi
                    font.pixelSize: Theme.fsXs
                    Layout.fillWidth: true
                }
                AgvSwitch {
                    checked: root.previewLoop
                    onToggled: root.previewLoop = value
                }
            }

            // ---- 05 帧列表 + 图像预览（左右并列）----
            RowLayout {
                anchors.left: parent.left
                anchors.right: parent.right
                AgvLabel { text: qsTr("FRAME LIST · PREVIEW"); variant: "section"; Layout.fillWidth: true }
            }

            RowLayout {
                anchors.left: parent.left
                anchors.right: parent.right
                spacing: Theme.sp2

                Rectangle {
                    Layout.fillWidth: true
                    Layout.preferredWidth: 1
                    Layout.minimumWidth: 0
                    Layout.fillHeight: true
                    height: 150
                    radius: Theme.rMd
                    color: Theme.bgCanvas
                    border.width: 1
                    border.color: Theme.strokeBase
                    clip: true

                    ListView {
                        id: frameList
                        anchors.fill: parent
                        anchors.margins: 3
                        anchors.rightMargin: 9
                        model: folderModel
                        clip: true
                        boundsBehavior: Flickable.StopAtBounds
                        currentIndex: root.previewIndex
                        onCurrentIndexChanged: root.previewIndex = currentIndex
                        ScrollBar.vertical: AgvScrollBar { }

                        delegate: Item {
                            width: frameList.width
                            height: 30
                            property bool isCurrent: index === root.previewIndex
                            onIsCurrentChanged: {
                                if(isCurrent){
                                    root.previewName = model.fileName
                                    root.previewPath = model.fileURL
                                }
                            }
                            Component.onCompleted: {
                                if(isCurrent){
                                    root.previewName = model.fileName
                                    root.previewPath = model.fileURL
                                }
                            }

                            Rectangle {
                                anchors.fill: parent
                                radius: 3
                                color: index === root.previewIndex ? Theme.selectionTint : "transparent"
                                border.width: index === root.previewIndex ? 1 : 0
                                border.color: Theme.selection
                            }
                            Rectangle {
                                x: 6
                                width: 2
                                height: parent.height - 6
                                anchors.verticalCenter: parent.verticalCenter
                                color: index === root.previewIndex ? Theme.selection : "transparent"
                            }
                            Text {
                                x: 12
                                anchors.verticalCenter: parent.verticalCenter
                                text: String(index + 1).padStart(2, "0")
                                color: index === root.previewIndex ? Theme.selection : Theme.fgFaint
                                font.family: Theme.fontMono
                                font.pixelSize: Theme.fs2xs
                            }
                            AgvIcon {
                                x: 38
                                width: 12
                                height: 12
                                anchors.verticalCenter: parent.verticalCenter
                                name: "image"
                                color: index === root.previewIndex ? Theme.brandInk : Theme.fgFaint
                            }
                            Text {
                                anchors.left: parent.left
                                anchors.leftMargin: 56
                                anchors.right: parent.right
                                anchors.rightMargin: 8
                                anchors.verticalCenter: parent.verticalCenter
                                text: model.fileName
                                color: index === root.previewIndex ? Theme.fgStrong : Theme.fgBase
                                font.family: Theme.fontMono
                                font.pixelSize: Theme.fs2xs
                                elide: Text.ElideMiddle
                            }
                            MouseArea {
                                anchors.fill: parent
                                cursorShape: Qt.PointingHandCursor
                                onClicked: {
                                    root.previewIndex = index
                                    frameList.currentIndex = index
                                }
                            }
                        }

                        Text {
                            anchors.centerIn: parent
                            visible: root.scanCount === 0
                            text: qsTr("No images to preview")
                            color: Theme.fgFaint
                            font.family: Theme.fontUi
                            font.pixelSize: Theme.fsXs
                        }
                    }
                }

                // 图像预览视窗：与列表并列，绑定当前选中帧文件。
                Rectangle {
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    Layout.preferredWidth: 1
                    Layout.minimumWidth: 0
                    height: 150
                    radius: Theme.rMd
                    color: Theme.bgCanvas
                    border.width: 1
                    border.color: Theme.strokeBase
                    clip: true

                    Image {
                        id: previewImage
                        anchors.fill: parent
                        anchors.bottomMargin: 24
                        source: root.previewPath
                        fillMode: Image.PreserveAspectFit
                        asynchronous: true
                        cache: false
                    }

                    Text {
                        anchors.centerIn: parent
                        anchors.verticalCenterOffset: -12
                        visible: root.previewPath.length === 0 || previewImage.status !== Image.Ready
                        text: qsTr("No image")
                        color: Theme.fgFaint
                        font.family: Theme.fontUi
                        font.pixelSize: Theme.fsXs
                    }

                    Rectangle {
                        anchors.left: parent.left
                        anchors.right: parent.right
                        anchors.bottom: parent.bottom
                        height: 24
                        color: Theme.bgSubtle
                        border.width: 1
                        border.color: Theme.strokeBase

                        Text {
                            anchors.left: parent.left
                            anchors.leftMargin: 9
                            anchors.verticalCenter: parent.verticalCenter
                            text: root.scanCount > 0 ? root.previewName : qsTr("—")
                            color: Theme.fgBase
                            font.family: Theme.fontMono
                            font.pixelSize: 9
                            elide: Text.ElideMiddle
                            width: Math.min(parent.width * 0.6, 180)
                        }
                        Text {
                            anchors.right: parent.right
                            anchors.rightMargin: 9
                            anchors.verticalCenter: parent.verticalCenter
                            text: previewImage.status === Image.Ready
                                  ? (previewImage.sourceSize.width + " × " + previewImage.sourceSize.height)
                                  : "—"
                            color: Theme.fgFaint
                            font.family: Theme.fontMono
                            font.pixelSize: 9
                        }
                    }
                }
            }

            // ---- 06 当前帧信息 ----
            AgvLabel { text: qsTr("CURRENT FRAME"); variant: "section" }

            Rectangle {
                anchors.left: parent.left
                anchors.right: parent.right
                height: 68
                radius: Theme.rMd
                color: Theme.bgSubtle
                border.width: 1
                border.color: Theme.strokeBase

                Column {
                    anchors.left: parent.left
                    anchors.leftMargin: 10
                    anchors.verticalCenter: parent.verticalCenter
                    spacing: 4
                    Text {
                        text: root.scanCount > 0 ? root.previewName : qsTr("No frame")
                        color: Theme.fgStrong
                        font.family: Theme.fontMono
                        font.pixelSize: Theme.fsSm
                        font.weight: Font.Bold
                        elide: Text.ElideMiddle
                        width: 220
                    }
                    Row {
                        spacing: 10
                        Text {
                            text: root.scanCount > 0 ? ((root.previewIndex + 1) + " / " + root.scanCount) : "—"
                            color: Theme.brandInk
                            font.family: Theme.fontMono
                            font.pixelSize: Theme.fs2xs
                        }
                        Text {
                            text: qsTr("READY TO OUTPUT")
                            color: Theme.success
                            font.family: Theme.fontMono
                            font.pixelSize: 9
                            font.letterSpacing: 0.6
                        }
                    }
                }
            }
        }
    }

    FolderDialog {
        id: folderDialog
        title: qsTr("Select image folder")
        onAccepted: {
            var path = selectedFolder.toString().replace("file:///", "")
            if(root.toolController){
                root.toolController.folder = path
            }
            folderField.text = path
            root.refreshScan()
        }
    }
}
