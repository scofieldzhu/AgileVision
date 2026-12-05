import QtQuick
import QtQuick.Controls

// 工具属性：由 Tool::propertyMetadata 对应的 schema 动态生成 基本/高级/通信 三页。
PanelFrame {
    id: panel
    title: studio.selectedTool.valid ? studio.selectedTool.name + " · 参数" : "工具参数"
    sideText: studio.selectedTool.valid ? studio.selectedTool.sub : ""
    expandedChevron: "chevron-right"
    collapsedChevron: "chevron-left"
    readonly property var tabs: ["基本", "高级", "通信"]

    Column {
        anchors.top: parent.top
        width: parent.width
        spacing: 0

        Rectangle {
            width: parent.width
            height: 40
            color: Theme.bgSubtle
            Row {
                x: 8
                Repeater {
                    model: panel.tabs
                    Item {
                        width: tabText.implicitWidth + 24
                        height: 40
                        Text {
                            id: tabText
                            anchors.centerIn: parent
                            text: modelData
                            color: index === studio.paramTab ? Theme.brandInk : Theme.fgMuted
                            font.family: Theme.fontUi
                            font.pixelSize: Theme.fsSm
                            font.weight: index === studio.paramTab ? Font.Bold : Font.Medium
                        }
                        Rectangle {
                            visible: index === studio.paramTab
                            anchors.bottom: parent.bottom
                            anchors.horizontalCenter: parent.horizontalCenter
                            width: parent.width - 20
                            height: 3
                            radius: 2
                            color: Theme.brand
                        }
                        MouseArea {
                            anchors.fill: parent
                            cursorShape: Qt.PointingHandCursor
                            onClicked: studio.setParamTab(index)
                        }
                    }
                }
            }
            Rectangle {
                anchors.bottom: parent.bottom
                width: parent.width
                height: 2
                color: Theme.strokeBase
            }
        }
    }

    Flickable {
        id: body
        anchors.top: parent.top
        anchors.topMargin: 42
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        contentWidth: width
        contentHeight: bodyColumn.height + 36
        clip: true
        boundsBehavior: Flickable.StopAtBounds

        Column {
            id: bodyColumn
            x: 18
            y: 18
            width: body.width - 36
            spacing: 17

            Repeater {
                model: studio.paramFields
                delegate: ParamFieldView {
                    width: bodyColumn.width
                    field: modelData
                    onValueEdited: function(key, value) { studio.setParamValue(key, value) }
                    onTemplateChangeRequested: studio.notify("模板图像需重新采集或从方案库选择")
                }
            }

            Rectangle {
                visible: studio.paramFields.length === 0
                width: parent.width
                height: 120
                color: "transparent"
                Text {
                    anchors.centerIn: parent
                    width: parent.width - 20
                    horizontalAlignment: Text.AlignHCenter
                    text: studio.selectedTool.valid ? "该分类暂无参数" : "未选中工具\n点击画布中的节点查看参数"
                    color: Theme.fgMuted
                    font.family: Theme.fontUi
                    font.pixelSize: Theme.fsSm
                    lineHeight: 1.6
                }
            }

            Item {
                width: parent.width
                height: 1
                Rectangle {
                    width: parent.width
                    height: 2
                    y: 16
                    color: Theme.strokeBase
                }
            }

            Row {
                width: parent.width
                spacing: 8
                visible: studio.selectedTool.valid
                AppButton {
                    text: "应用到流程"
                    variant: "primary"
                    width: (bodyColumn.width - 8) / 2
                    onClicked: studio.applyParams()
                }
                AppButton {
                    text: "重置"
                    width: (bodyColumn.width - 8) / 2
                    onClicked: studio.resetParams()
                }
            }
        }
    }
}
