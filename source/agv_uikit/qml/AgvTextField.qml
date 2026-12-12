import QtQuick

// 共享单行输入：2px 描边 + 聚焦青色焦点环；mono 控制等宽字体。
Rectangle {
    id: field
    property alias text: input.text
    property string placeholder: ""
    property bool mono: true
    property int pixelSize: Theme.fsSm
    property bool readOnly: false
    property int horizontalAlignment: TextInput.AlignLeft
    property int leftPadding: 10
    property alias inputItem: input
    signal textEdited(string value)
    signal editingFinished()
    signal accepted()

    height: 34
    radius: Theme.rMd
    color: Theme.bgInput
    border.width: 2
    border.color: input.activeFocus ? Theme.brand : Theme.strokeBase
    Behavior on border.color { ColorAnimation { duration: Theme.tFast } }

    TextInput {
        id: input
        anchors.fill: parent
        anchors.leftMargin: field.leftPadding
        anchors.rightMargin: 10
        verticalAlignment: TextInput.AlignVCenter
        color: Theme.fgStrong
        selectionColor: Theme.brand
        selectedTextColor: Theme.fgOnPrimary
        font.family: field.mono ? Theme.fontMono : Theme.fontUi
        font.pixelSize: field.pixelSize
        horizontalAlignment: field.horizontalAlignment
        readOnly: field.readOnly
        clip: true
        onTextEdited: field.textEdited(text)
        onEditingFinished: field.editingFinished()
        onAccepted: field.accepted()
    }

    Text {
        anchors.fill: parent
        anchors.leftMargin: field.leftPadding
        anchors.rightMargin: 10
        verticalAlignment: Text.AlignVCenter
        visible: input.text.length === 0 && !input.activeFocus
        text: field.placeholder
        color: Theme.fgFaint
        font.family: Theme.fontUi
        font.pixelSize: field.pixelSize
        elide: Text.ElideRight
    }
}
