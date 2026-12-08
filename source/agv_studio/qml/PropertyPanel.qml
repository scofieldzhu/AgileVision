import QtQuick
import QtQuick.Controls

// 工具/流程/方案属性：按当前选择在三种表单间切换。
PanelFrame {
    id: panel
    readonly property bool schemeMode: studio.currentFlow < 0
    readonly property bool toolMode: !schemeMode && studio.selectedTool.valid
    readonly property bool flowMode: !schemeMode && !toolMode
    readonly property bool imageTool: toolMode && ["capture", "locate", "measure", "defect", "ocr"].indexOf(studio.selectedTool.type) >= 0
    readonly property var tabs: imageTool ? ["基本", "高级", "通信", "图像"] : ["基本", "高级", "通信"]
    property alias imageTab: imageTabItem
    property alias imageHost: imageTabHost
    signal imageFullscreenRequested()
    signal imageExitRequested()

    title: schemeMode ? "方案 · 属性" : (toolMode ? studio.selectedTool.name + " · 参数" : "流程 · 属性")
    sideText: schemeMode ? "SCHEME" : (toolMode ? studio.selectedTool.sub : studio.flowMeta.id)
    collapsedTitle: "工具属性"
    expandedChevron: "chevron-right"
    collapsedChevron: "chevron-left"

    Item {
        id: tabsBar
        anchors.top: parent.top
        width: parent.width
        height: panel.toolMode ? 40 : 0
        visible: panel.toolMode
        clip: true

        Rectangle {
            anchors.fill: parent
            color: Theme.bgSubtle
        }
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

    Item {
        id: bodyArea
        anchors.top: tabsBar.bottom
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom

        Flickable {
            id: toolBody
            anchors.fill: parent
            visible: panel.toolMode && studio.paramTab < 3
            contentWidth: width
            contentHeight: bodyColumn.height + 36
            clip: true
            boundsBehavior: Flickable.StopAtBounds
            ScrollBar.vertical: ThinScrollBar {}

            Column {
                id: bodyColumn
                x: 18
                y: 18
                width: toolBody.width - 36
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
                        text: "该分类暂无参数"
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

        Item {
            id: imageTabHost
            anchors.fill: parent
            visible: panel.toolMode && studio.paramTab === 3

            ToolImageTab {
                id: imageTabItem
                anchors.fill: parent
                visible: panel.toolMode && studio.paramTab === 3
                onFullscreenRequested: panel.imageFullscreenRequested()
                onExitFullscreenRequested: panel.imageExitRequested()
            }
        }

        SchemeProps {
            anchors.fill: parent
            visible: panel.schemeMode
        }

        FlowProps {
            anchors.fill: parent
            visible: panel.flowMode
        }
    }
}
