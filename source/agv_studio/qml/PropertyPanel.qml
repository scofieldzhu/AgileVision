import QtQuick
import AgvUiKit 1.0
import QtQuick.Controls

// 工具/流程/方案属性：按当前选择在三种表单间切换。
PanelFrame {
    id: panel
    readonly property bool schemeMode: studio.currentFlow < 0
    readonly property bool toolMode: !schemeMode && studio.selectedTool.valid
    readonly property bool flowMode: !schemeMode && !toolMode
    readonly property bool imageTool: toolMode && ["capture", "locate", "measure", "defect", "ocr"].indexOf(studio.selectedTool.type) >= 0
    readonly property var commonTabs: [qsTr("Basic"), qsTr("Advanced"), qsTr("Communication")]
    readonly property var tabs: imageTool ? commonTabs.concat(qsTr("Image")) : commonTabs
    property alias imageTab: imageTabItem
    property alias imageHost: imageTabHost
    readonly property bool pluginMode: studio.pluginPanelAvailable
    signal imageFullscreenRequested()
    signal imageExitRequested()

    title: schemeMode ? qsTr("Scheme · Properties") : (toolMode ? qsTr(studio.selectedTool.name) + qsTr(" · Parameters") : qsTr("Process · Properties"))
    sideText: schemeMode ? "SCHEME" : (toolMode ? studio.selectedTool.sub : studio.flowMeta.id)
    collapsedTitle: qsTr("Tool Properties")
    expandedChevron: "chevron-right"
    collapsedChevron: "chevron-left"
    // QML 面板自带标题栏，此时隐藏宿主标题避免重复。
    showHeader: !(panel.pluginMode && studio.pluginPanelHasOwnHeader)

    Item {
        id: tabsBar
        anchors.top: parent.top
        width: parent.width
        height: (panel.toolMode && !panel.pluginMode) ? 40 : 0
        visible: panel.toolMode && !panel.pluginMode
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
        objectName: "pluginHost"
        visible: !panel.collapsed
        anchors.top: tabsBar.bottom
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: outputsBar.top

        Flickable {
            id: toolBody
            anchors.fill: parent
            visible: panel.toolMode && studio.paramTab < 3 && !panel.pluginMode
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
                        onTemplateChangeRequested: studio.notify(qsTr("Template image needs recapture or selection from scheme library"))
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
                        text: qsTr("No parameters in this category")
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
                        text: qsTr("Apply to Process")
                        variant: "primary"
                        width: (bodyColumn.width - 8) / 2
                        onClicked: studio.applyParams()
                    }
                    AppButton {
                        text: qsTr("Reset")
                        width: (bodyColumn.width - 8) / 2
                        onClicked: studio.resetParams()
                    }
                }
            }
        }

        Item {
            id: imageTabHost
            anchors.fill: parent
            visible: panel.toolMode && studio.paramTab === 3 && !panel.pluginMode

            ToolImageTab {
                id: imageTabItem
                anchors.fill: parent
                visible: panel.toolMode && studio.paramTab === 3 && !panel.pluginMode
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

    // 运行时输出：只读展示引擎执行后写入引脚的数据（单步/循环执行后刷新）。
    Rectangle {
        id: outputsBar
        readonly property var outputs: studio.selectedOutputs
        readonly property bool shown: panel.toolMode && !panel.collapsed && outputs.length > 0
        visible: shown
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        height: shown ? Math.min(30 + outputs.length * 20, 170) : 0
        color: Theme.bgSubtle
        clip: true

        Rectangle {
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.top: parent.top
            height: 1
            color: Theme.strokeBase
        }

        Column {
            anchors.fill: parent
            anchors.margins: 8
            spacing: 0

            Item {
                width: parent.width
                height: 22
                Text {
                    anchors.left: parent.left
                    anchors.verticalCenter: parent.verticalCenter
                    text: qsTr("RUNTIME OUTPUTS")
                    color: Theme.fgMuted
                    font.family: Theme.fontMono
                    font.pixelSize: 9
                    font.letterSpacing: 0.6
                }
                Text {
                    anchors.right: parent.right
                    anchors.verticalCenter: parent.verticalCenter
                    text: studio.runMode === "Looping" ? qsTr("LIVE") : qsTr("LAST RUN")
                    color: Theme.brandInk
                    font.family: Theme.fontMono
                    font.pixelSize: 9
                    font.letterSpacing: 0.6
                }
            }

            Repeater {
                model: outputsBar.outputs
                delegate: Item {
                    width: parent.width
                    height: 20
                    Text {
                        anchors.left: parent.left
                        anchors.right: valueText.left
                        anchors.rightMargin: 8
                        anchors.verticalCenter: parent.verticalCenter
                        text: modelData.name
                        color: Theme.fgMuted
                        font.family: Theme.fontUi
                        font.pixelSize: Theme.fs2xs
                        elide: Text.ElideRight
                    }
                    Text {
                        id: valueText
                        anchors.right: parent.right
                        anchors.verticalCenter: parent.verticalCenter
                        width: Math.min(parent.width * 0.55, 190)
                        text: {
                            var value = studio.outputValues[studio.selectedTool.id + "|" + modelData.key]
                            return (value === undefined || value === null || value === "") ? "—" : String(value)
                        }
                        color: Theme.fgStrong
                        font.family: Theme.fontMono
                        font.pixelSize: Theme.fs2xs
                        font.weight: Font.DemiBold
                        horizontalAlignment: Text.AlignRight
                        elide: Text.ElideMiddle
                    }
                }
            }
        }
    }
}
