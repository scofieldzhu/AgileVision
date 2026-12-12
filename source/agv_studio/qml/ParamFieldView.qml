import QtQuick
import AgvUiKit 1.0
import QtQuick.Controls
import QtQuick.Dialogs

// 参数编辑器：按 schema 的 editor 枚举切换控件，属性值统一写回 Tool。
Column {
    id: root
    property var field: ({})
    readonly property int editor: field.editor === undefined ? 2 : field.editor
    readonly property bool hasLabel: editor !== 3
    signal valueEdited(string key, var value)
    signal templateChangeRequested()

    width: parent ? parent.width : 280
    spacing: 7

    function fieldValue() {
        return field.value === undefined ? "" : field.value
    }

    // 后缀多选（editor 7）候选扩展名
    readonly property var extOptions: [".png", ".jpg", ".jpeg", ".bmp", ".tif", ".tiff", ".webp", ".gif", ".ppm", ".pgm"]

    function formatParts() {
        var text = String(root.fieldValue())
        var parts = text.split(";")
        var out = []
        for(var i = 0; i < parts.length; ++i){
            var part = parts[i].trim()
            if(part.length > 0){
                out.push(part)
            }
        }
        return out
    }
    function extChecked(ext) {
        return root.formatParts().indexOf("*" + ext) >= 0
    }
    function toggleExt(ext, on) {
        var parts = root.formatParts()
        var token = "*" + ext
        var idx = parts.indexOf(token)
        if(on && idx < 0){
            parts.push(token)
        }else if(!on && idx >= 0){
            parts.splice(idx, 1)
        }
        root.valueEdited(root.field.key, parts.join(";"))
    }

    Text {
        visible: root.hasLabel
        width: parent.width
        text: root.field.label !== undefined ? qsTr(root.field.label) : ""
        color: Theme.fgMuted
        font.family: Theme.fontUi
        font.pixelSize: Theme.fsXs
        font.weight: Font.DemiBold
    }

    // 0 · 数值滑块
    Item {
        width: parent.width
        height: 32
        visible: root.editor === 0

        StyledSlider {
            id: rangeSlider
            width: parent.width - 62
            height: 32
            minimum: root.field.min !== undefined ? root.field.min : 0
            maximum: root.field.max !== undefined ? root.field.max : 1
            step: root.field.step !== undefined ? root.field.step : 1
            decimals: root.field.decimals !== undefined ? root.field.decimals : 0
            value: root.fieldValue() === "" ? 0 : root.fieldValue()
            onValueEdited: function(v) { root.valueEdited(root.field.key, v) }
        }

        Rectangle {
            width: 56
            height: 32
            anchors.right: parent.right
            radius: Theme.rSm
            color: Theme.bgSubtle
            border.width: 2
            border.color: Theme.strokeBase
            Text {
                anchors.centerIn: parent
                text: Number(rangeSlider.value).toFixed(root.field.decimals !== undefined ? root.field.decimals : 0)
                      + (root.field.unit !== undefined && root.field.unit.length > 0 ? " " + root.field.unit : "")
                color: Theme.brandInk
                font.family: Theme.fontMono
                font.pixelSize: Theme.fsSm
                font.weight: Font.Bold
            }
        }
    }

    // 1 · 下拉选择
    StyledCombo {
        width: parent.width
        visible: root.editor === 1
        options: root.field.options !== undefined ? root.field.options : []
        value: root.fieldValue()
        onSelected: function(v) { root.valueEdited(root.field.key, v) }
    }

    // 2 · 文本
    StyledField {
        width: parent.width
        visible: root.editor === 2
        text: root.fieldValue()
        onTextEdited: function(v) { root.valueEdited(root.field.key, v) }
    }

    // 5 · 模板文件
    Row {
        width: parent.width
        height: 32
        spacing: 9
        visible: root.editor === 5

        ThumbCanvas {
            width: 44
            height: 32
            anchors.verticalCenter: parent.verticalCenter
        }
        Text {
            width: parent.width - 44 - 9 - 64 - 18
            anchors.verticalCenter: parent.verticalCenter
            text: root.fieldValue()
            color: Theme.fgBase
            font.family: Theme.fontMono
            font.pixelSize: Theme.fsXs
            elide: Text.ElideMiddle
        }
        AppButton {
            text: qsTr("Replace")
            anchors.verticalCenter: parent.verticalCenter
            implicitWidth: 56
            implicitHeight: 28
            onClicked: root.templateChangeRequested()
        }
    }

    // 3 · 开关
    Item {
        width: parent.width
        height: 28
        visible: root.editor === 3

        StyledSwitch {
            id: toggle
            anchors.verticalCenter: parent.verticalCenter
            checked: root.fieldValue() === true
            onToggled: function(v) { root.valueEdited(root.field.key, v) }
        }
        Text {
            anchors.left: toggle.right
            anchors.leftMargin: 10
            anchors.verticalCenter: parent.verticalCenter
            text: root.field.label !== undefined ? qsTr(root.field.label) : ""
            color: Theme.fgBase
            font.family: Theme.fontUi
            font.pixelSize: Theme.fsSm
        }
    }

    // 4 · XYWH 四格
    Row {
        width: parent.width
        height: 34
        spacing: 6
        visible: root.editor === 4

        Repeater {
            model: 4
            Item {
                width: (root.width - 18) / 4
                height: 34
                Text {
                    x: 7
                    y: 10
                    z: 2
                    text: ["X", "Y", "W", "H"][index]
                    color: Theme.fgFaint
                    font.family: Theme.fontMono
                    font.pixelSize: 9
                    font.weight: Font.Bold
                }
                StyledField {
                    anchors.fill: parent
                    leftPadding: 18
                    horizontalAlignment: TextInput.AlignRight
                    text: {
                        var v = root.field.valueX !== undefined
                            ? [root.field.valueX, root.field.valueY, root.field.valueW, root.field.valueH][index]
                            : ""
                        return v === undefined || v === null ? "" : String(v)
                    }
                    onTextEdited: function(t) {
                        var suffix = ["x", "y", "w", "h"][index]
                        root.valueEdited(root.field.key + "." + suffix, parseInt(t, 10) || 0)
                    }
                }
            }
        }
    }

    // 6 · 文件夹选择
    Row {
        width: parent.width
        height: 34
        spacing: 8
        visible: root.editor === 6

        StyledField {
            width: parent.width - 80
            height: 34
            text: root.fieldValue()
            onTextEdited: function(v) { root.valueEdited(root.field.key, v) }
        }
        AppButton {
            implicitWidth: 72
            implicitHeight: 30
            text: qsTr("Browse")
            onClicked: folderDialog.open()
        }
    }

    // 7 · 后缀多选
    Flow {
        width: parent.width
        spacing: 4
        visible: root.editor === 7
        Repeater {
            model: root.extOptions
            CheckBox {
                id: extBox
                text: modelData
                checked: root.extChecked(modelData)
                onToggled: root.toggleExt(modelData, checked)
                contentItem: Text {
                    text: extBox.text
                    color: Theme.fgBase
                    font.family: Theme.fontMono
                    font.pixelSize: Theme.fsXs
                    leftPadding: extBox.indicator ? extBox.indicator.width + extBox.spacing : 0
                    verticalAlignment: Text.AlignVCenter
                }
            }
        }
    }

    FolderDialog {
        id: folderDialog
        onAccepted: {
            var path = selectedFolder.toString()
            if(path.indexOf("file:///") === 0){
                path = path.substring(8)
            }
            root.valueEdited(root.field.key, decodeURIComponent(path))
        }
    }
}
